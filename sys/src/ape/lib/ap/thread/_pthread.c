#include <pthread.h>
#include <string.h>
#include <signal.h>
#include "lib.h"

static Lock privlock;
static pthread_t mainthread;
static Thread privileges[PTHREAD_THREADS_MAX];

Thread *
_pthreadalloc(void)
{
	Thread *p, *ep;

	ep = privileges+nelem(privileges);
	lock(&privlock);
	for(p = privileges; p < ep; p++){
		if(!p->inuse){
			memset(p, 0, sizeof(*p));
			p->inuse = 1;
			unlock(&privlock);
			return p;
		}
	}
	unlock(&privlock);
	return NULL;
}

void
_pthreadsetpid(Thread *priv, pthread_t pid)
{
	lock(&privlock);
	priv->pid = pid;
	unlock(&privlock);
}

Thread *
_pthreadnew(pthread_t pid)
{
	Thread *p, *ep, *freep = NULL;

	ep = privileges+nelem(privileges);
	lock(&privlock);
	for(p = privileges; p < ep; p++){
		if(p->inuse && p->pid == pid){
			unlock(&privlock);
			return p;
		}
		if(freep == NULL && !p->inuse)
			freep = p;
	}
	if(freep == NULL){
		unlock(&privlock);
		return NULL;
	}
	memset(freep, 0, sizeof(*freep));
	freep->inuse = 1;
	freep->pid = pid;
	unlock(&privlock);
	return freep;
}

Thread *
_pthreadget(pthread_t pid)
{
	Thread *p, *ep;

	ep = privileges+nelem(privileges);
	lock(&privlock);
	for(p = privileges; p < ep; p++)
		if(p->inuse && p->pid == pid){
			unlock(&privlock);
			return p;
		}
	unlock(&privlock);
	return NULL;
}

/* is there a thread that has not exited yet, apart from the main one? */
int
_pthreadlive(void)
{
	Thread *p, *ep;
	pthread_t t;

	ep = privileges+nelem(privileges);
	for(p = privileges; p < ep; p++){
		t = p->pid;
		if(p->inuse && p->created && !p->exited && kill(t, 0) == 0)
			return 1;
	}
	return 0;
}

void
_pthreadfree(Thread *priv)
{
	lock(&privlock);
	priv->inuse = 0;
	unlock(&privlock);
}

/* see exit/_exit.c; no locks, we could have interrupted who holds them */
static void
endthreads(int forked)
{
	Thread *p, *ep;
	pthread_t self;

	ep = privileges+nelem(privileges);
	_endthreads = 0;
	if(forked){
		for(p = privileges; p < ep; p++)
			if(p->created)
				p->inuse = 0;
		return;
	}
	self = getpid();
	for(p = privileges; p < ep; p++)
		if(p->inuse && p->created && !p->exited && p->pid > 0 && p->pid != self)
			kill(p->pid, SIGTERM);
	if(mainthread != self)
		kill(mainthread, SIGTERM);
}

/* no lock either: the note handler asks */
static Thread*
threadself(void)
{
	Thread *p, *ep;
	pthread_t self;

	self = getpid();
	if(self == mainthread)
		return NULL;
	ep = privileges+nelem(privileges);
	for(p = privileges; p < ep; p++)
		if(p->pid == self && p->inuse && p->created)
			return p;
	return NULL;
}

/* the process is going to have threads */
void
_threadsinit(void)
{
	if(_endthreads == 0 && !_finishing){
		mainthread = getpid();
		_endthreads = endthreads;
		_threadself = threadself;
	}
}
