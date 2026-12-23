#include <sys/types.h>
#include <unistd.h>
#include <signal.h>

/* blocked, ignored or caught by a handler that returns: it ends here */
_Noreturn void
abort(void)
{
	sigset_t s;

	sigemptyset(&s);
	sigaddset(&s, SIGABRT);
	sigprocmask(SIG_UNBLOCK, &s, NULL);
	raise(SIGABRT);
	signal(SIGABRT, SIG_DFL);
	raise(SIGABRT);
	_exit(127);
}
