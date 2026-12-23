/* select-race-test: a writer that sends and leaves at every moment around a select() */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <errno.h>
#include <sys/time.h>
#include <sys/select.h>
#include <sys/wait.h>
static int round_;
static void onalarm(int s){ (void)s; printf("FAIL  hangs in round %d\n", round_); fflush(stdout); _exit(99); }
int main(int argc, char **argv)
{
	int n = argc > 1 ? atoi(argv[1]) : 400, i, j, p[2], st, bad = 0, r;
	volatile int k; char b[8]; pid_t pid; fd_set f; struct timeval tv, t0, t1;
	long worst = 0, d;
	signal(SIGALRM, onalarm);
	for(i = 0; i < n; i++){
		round_ = i; alarm(20);
		pipe(p);
		if((pid = fork()) == 0){
			signal(SIGALRM, SIG_DFL);
			close(p[0]);
			for(k = 0; k < (i%40)*3000; k++) ;
			if(i & 1) write(p[1], "x", 1);
			_exit(0);
		}
		close(p[1]);
		for(k = 0; k < (i/40%8)*8000; k++) ;
		for(j = (i&1) ? 2 : 1; j > 0; j--){
			FD_ZERO(&f); FD_SET(p[0], &f);
			tv.tv_sec = 5; tv.tv_usec = 0;
			gettimeofday(&t0, 0);
			r = select(p[0]+1, &f, 0, 0, i%4 < 2 ? &tv : NULL);
			gettimeofday(&t1, 0);
			d = (t1.tv_sec-t0.tv_sec)*1000 + (t1.tv_usec-t0.tv_usec)/1000;
			if(d > worst) worst = d;
			if(r != 1 || !FD_ISSET(p[0], &f)) bad++;
			if(read(p[0], b, sizeof b) != j-1) bad++;
		}
		close(p[0]);
		waitpid(pid, &st, 0);
	}
	printf("%d rounds, longest wait %ld ms\n%d failure(s)\n", n, worst, bad);
	return bad;
}
