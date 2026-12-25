#ifndef __WAIT_H
#define __WAIT_H

#ifndef __TYPES_H
#include <sys/types.h>
#endif

#include <signal.h>	/* siginfo_t */

#pragma lib "/$M/lib/ape/libap.a"

/* flag bits for third argument of waitpid */
#define WNOHANG		0x1
#define WUNTRACED	0x2
/* and for waitid */
#define WSTOPPED	WUNTRACED
#define WEXITED		0x4
#define WCONTINUED	0x8
#define WNOWAIT		0x10

typedef enum { P_ALL, P_PID, P_PGID } idtype_t;	/* P_PGID is EINVAL */

/* macros for examining status returned */
#ifndef WIFEXITED
#define WIFEXITED(s)	(((s) & 0xFF) == 0)
#define WEXITSTATUS(s)	((s>>8)&0xFF)
#define WIFSIGNALED(s)	(((s) & 0xFF) != 0)
#define WTERMSIG(s)	((s) & 0xFF)
#define WIFSTOPPED(s)	(0)
#define WSTOPSIG(s)	(0)
#define WIFCONTINUED(s) (0)
#endif

#ifdef __cplusplus
extern "C" {
#endif

pid_t wait(int *);
pid_t waitpid(pid_t, int *, int);
int waitid(idtype_t, id_t, siginfo_t *, int);
struct rusage;
pid_t wait3(int *, int, struct rusage *);
pid_t wait4(pid_t, int *, int, struct rusage *);

#ifdef __cplusplus
}
#endif

#endif
