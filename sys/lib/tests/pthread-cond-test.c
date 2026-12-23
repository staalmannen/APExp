/*
 * pthread-cond-test.c -- condition variables and barriers between
 * threads that really run.
 *
 * FROM: the first run of pthread-test on 9front under linux-abiemu,
 * which died in its section 3 with `fault read addr=0x0', in tas.
 * PTHREAD_COND_INITIALIZER is { 0 }, and only pthread_cond_init bound
 * the Rendez inside to its lock, so every condition variable that was
 * initialised statically faulted at its first use.  Two more bugs sat
 * behind that one: pthread_cond_timedwait could not answer ETIMEDOUT,
 * because its timer thread reported through the waiter's stack, which
 * threads do not share; and pthread_cond_wait gave the mutex back
 * before it was in the queue, so a signal in between was lost.  And
 * pthread_barrier_wait did not wait at all.
 *
 *   gcc -pthread -o pthread-cond-test pthread-cond-test.c
 *   pcc -o pthread-cond-test pthread-cond-test.c && ./pthread-cond-test
 *
 * Everything shared is static: on APExp a local variable of one thread
 * does not exist for the others (pthread-stack-test).
 *
 * Exit status is the number of failures; 99 is the alarm, a lost
 * wakeup.
 */
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <time.h>
#include <pthread.h>

#ifndef __linux__
extern int	_condmark(void);	/* fails to link with an older libap */
#endif

enum { NT = 4, ROUNDS = 500 };

static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t c = PTHREAD_COND_INITIALIZER;
static pthread_cond_t c2;
static pthread_barrier_t bar;
static int ready, turn, woken, inphase[NT], early, serials;
static int fails;
static const char *doing = "start";

static void
ok(const char *what, long got, long want)
{
	printf("%s  %s: got %ld, want %ld\n",
		got == want ? "PASS" : "FAIL", what, got, want);
	if(got != want)
		fails++;
}

static void
onalarm(int sig)
{
	(void)sig;
	printf("FAIL  TIMED OUT in: %s\n", doing);
	fflush(stdout);
	_exit(99);
}

static long long
nowms(void)
{
	struct timespec ts;

	clock_gettime(CLOCK_REALTIME, &ts);
	return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static struct timespec
in(int ms)
{
	struct timespec ts;

	clock_gettime(CLOCK_REALTIME, &ts);
	ts.tv_nsec += (ms % 1000) * 1000000L;
	ts.tv_sec += ms / 1000 + ts.tv_nsec / 1000000000L;
	ts.tv_nsec %= 1000000000L;
	return ts;
}

static void *
setter(void *a)
{
	usleep(100000);
	pthread_mutex_lock(&m);
	ready = 1;
	pthread_cond_signal(a);
	pthread_mutex_unlock(&m);
	return NULL;
}

/* two threads hand a turn to each other; one lost wakeup stops both */
static void *
ponger(void *a)
{
	int i;

	(void)a;
	for(i = 0; i < ROUNDS; i++){
		pthread_mutex_lock(&m);
		while(turn != 1)
			pthread_cond_wait(&c, &m);
		turn = 0;
		pthread_cond_signal(&c2);
		pthread_mutex_unlock(&m);
	}
	return NULL;
}

static void *
sleeper(void *a)
{
	(void)a;
	pthread_mutex_lock(&m);
	while(!ready)
		pthread_cond_wait(&c, &m);
	woken++;
	pthread_mutex_unlock(&m);
	return NULL;
}

static void *
phases(void *a)
{
	int me = (int)(size_t)a, i, j;

	for(i = 1; i <= 50; i++){
		inphase[me] = i;
		if(pthread_barrier_wait(&bar) == PTHREAD_BARRIER_SERIAL_THREAD){
			pthread_mutex_lock(&m);
			serials++;
			pthread_mutex_unlock(&m);
		}
		/* everybody has got as far as this phase */
		for(j = 0; j < NT; j++)
			if(inphase[j] < i){
				pthread_mutex_lock(&m);
				early++;
				pthread_mutex_unlock(&m);
			}
	}
	return NULL;
}

int
main(void)
{
	pthread_t t[NT];
	struct timespec ts;
	long long t0, dt;
	int i, r;

	setvbuf(stdout, NULL, _IOLBF, 0);
	signal(SIGALRM, onalarm);
#ifndef __linux__
	printf("_condmark = %d\n", _condmark());
#endif

	printf("--- 1. a static condition variable nobody signals ---\n");
	doing = "timedwait, no signal";
	alarm(10);
	pthread_mutex_lock(&m);
	ts = in(300);
	t0 = nowms();
	r = pthread_cond_timedwait(&c, &m, &ts);
	dt = nowms() - t0;
	ok("ETIMEDOUT", r, ETIMEDOUT);
	ok("after 300ms (250 to 3000)", dt >= 250 && dt < 3000, 1);
	ok("the mutex is held again", pthread_mutex_unlock(&m), 0);
	ts = in(-1000);
	pthread_mutex_lock(&m);
	ok("a time in the past is ETIMEDOUT",
		pthread_cond_timedwait(&c, &m, &ts), ETIMEDOUT);
	pthread_mutex_unlock(&m);

	printf("--- 2. a signal before the time is up ---\n");
	doing = "timedwait with a signal";
	pthread_create(&t[0], NULL, setter, &c);
	pthread_mutex_lock(&m);
	ts = in(5000);
	t0 = nowms();
	r = 0;
	while(!ready && r == 0)
		r = pthread_cond_timedwait(&c, &m, &ts);
	dt = nowms() - t0;
	pthread_mutex_unlock(&m);
	ok("timedwait returns 0", r, 0);
	ok("long before the 5s", dt < 3000, 1);
	pthread_join(t[0], NULL);

	printf("--- 3. %d hand-overs, none lost ---\n", 2 * ROUNDS);
	doing = "ping-pong: a wakeup was lost";
	alarm(40);
	pthread_cond_init(&c2, NULL);
	pthread_create(&t[0], NULL, ponger, NULL);
	for(i = 0; i < ROUNDS; i++){
		pthread_mutex_lock(&m);
		turn = 1;
		pthread_cond_signal(&c);
		while(turn != 0)
			pthread_cond_wait(&c2, &m);
		pthread_mutex_unlock(&m);
	}
	pthread_join(t[0], NULL);
	ok("rounds", i, ROUNDS);

	printf("--- 4. broadcast wakes all ---\n");
	doing = "broadcast";
	alarm(10);
	ready = 0;
	for(i = 0; i < NT; i++)
		pthread_create(&t[i], NULL, sleeper, NULL);
	usleep(200000);
	pthread_mutex_lock(&m);
	ok("nobody ran early", woken, 0);
	ready = 1;
	pthread_cond_broadcast(&c);
	pthread_mutex_unlock(&m);
	for(i = 0; i < NT; i++)
		pthread_join(t[i], NULL);
	ok("woken", woken, NT);

	printf("--- 5. a barrier holds everybody back ---\n");
	doing = "barrier";
	alarm(30);
	ok("a barrier for 0 threads is EINVAL",
		pthread_barrier_init(&bar, NULL, 0), EINVAL);
	pthread_barrier_init(&bar, NULL, NT);
	for(i = 0; i < NT; i++)
		pthread_create(&t[i], NULL, phases, (void*)(size_t)i);
	for(i = 0; i < NT; i++)
		pthread_join(t[i], NULL);
	ok("went through early", early, 0);
	ok("one serial thread per phase", serials, 50);
	alarm(0);

	printf("%d failure(s)\n", fails);
	return fails;
}
