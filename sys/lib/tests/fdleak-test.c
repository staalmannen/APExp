/*
 * fdleak-test: calls that open a file for themselves leave no descriptor.
 *
 *	pcc -o fdleak-test fdleak-test.c && ./fdleak-test
 *	gcc -w -o fdleak-test fdleak-test.c && ./fdleak-test
 *
 * getpwuid() kept /adm/users open and gettimeofday() /dev/bintime, on the
 * first free number, which is 3: `exec 3<file' in a shell then closed the one
 * or the other, and `echo >&4' found something there. Each call is made twice
 * and the lowest free descriptor compared.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <pwd.h>
#include <grp.h>
#include <dirent.h>
#include <netdb.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/times.h>
#include <sys/socket.h>
#include <sys/utsname.h>
#include <sys/wait.h>
#include <netinet/in.h>

int nfail;
char buf[1024];

int
used(void)
{
	int i, n;

	for(i = n = 0; i < 60; i++)
		if(fcntl(i, F_GETFD) >= 0)
			n++;
	return n;
}

int
lowest(void)
{
	int fd = open("/dev/null", O_RDONLY);

	close(fd);
	return fd;
}

void	f_getpwuid(void) { getpwuid(getuid()); }
void	f_getpwnam(void) { getpwnam("nobody-of-that-name"); }
void	f_getpwent(void) { setpwent(); getpwent(); endpwent(); }
void	f_getgrgid(void) { getgrgid(getgid()); getgrnam("no-such-group"); }
void	f_getgrent(void) { setgrent(); getgrent(); endgrent(); }
void	f_getlogin(void) { getlogin(); }
void	f_gettime(void) { struct timeval t; struct timespec s; gettimeofday(&t, 0); time(0); clock_gettime(CLOCK_REALTIME, &s); clock_gettime(CLOCK_MONOTONIC, &s); }
void	f_times(void) { struct tms t; times(&t); clock(); }
void	f_tz(void) { time_t t = 86400*200; setenv("TZ", "Europe/Stockholm", 1); tzset(); localtime(&t); mktime(localtime(&t)); unsetenv("TZ"); tzset(); localtime(&t); }
void	f_host(void) { struct utsname u; gethostname(buf, sizeof buf); uname(&u); }
void	f_access(void) { access("/tmp", W_OK); access("/tmp", X_OK|R_OK); access("/bin/ls", X_OK); access("/nonexistent", F_OK); }
void	f_stat(void) { struct stat s; stat("/tmp", &s); lstat("/dev/null", &s); fstat(0, &s); }
void	f_dir(void) { DIR *d = opendir("/tmp"); if(d){ readdir(d); closedir(d); } opendir("/nonexistent"); }
void	f_cwd(void) { getcwd(buf, sizeof buf); free(realpath("/tmp", 0)); chdir("."); }
void	f_tty(void) { isatty(0); ttyname(0); ctermid(buf); }
void	f_ids(void) { getpid(); getppid(); getpgrp(); getuid(); geteuid(); getgroups(0, 0); umask(umask(022)); nice(0); }
void	f_conf(void) { sysconf(_SC_OPEN_MAX); sysconf(_SC_PAGESIZE); sysconf(_SC_NPROCESSORS_ONLN); pathconf("/tmp", _PC_NAME_MAX); }
void	f_addr(void) { struct addrinfo *a = 0; if(getaddrinfo("127.0.0.1", "80", 0, &a) == 0) freeaddrinfo(a); gethostbyname("127.0.0.1"); getservbyname("http", "tcp"); }
void	f_sock(void) { int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons(1); a.sin_addr.s_addr = htonl(0x7f000001); connect(s, (struct sockaddr*)&a, sizeof a); close(s); }
void	f_listen(void) { int s = socket(AF_INET, SOCK_STREAM, 0); struct sockaddr_in a; memset(&a, 0, sizeof a); a.sin_family = AF_INET; bind(s, (struct sockaddr*)&a, sizeof a); listen(s, 1); close(s); }
void	f_popen(void) { FILE *f = popen("echo hello", "r"); if(f){ fgets(buf, sizeof buf, f); pclose(f); } system("true"); }
void	f_tmp(void) { char t[] = "/tmp/fdleak.XXXXXX"; int fd = mkstemp(t); FILE *f; close(fd); unlink(t); f = tmpfile(); if(f) fclose(f); }
void	f_files(void) { FILE *f; int fd; fd = creat("/tmp/fdleak.a", 0644); close(fd); link("/tmp/fdleak.a", "/tmp/fdleak.b"); unlink("/tmp/fdleak.b"); chmod("/tmp/fdleak.a", 0600); truncate("/tmp/fdleak.a", 3); rename("/tmp/fdleak.a", "/tmp/fdleak.c"); f = fopen("/tmp/fdleak.c", "r+"); f = freopen("/tmp/fdleak.c", "r", f); fclose(f); unlink("/tmp/fdleak.c"); mkdir("/tmp/fdleak.d", 0755); rmdir("/tmp/fdleak.d"); }
void	f_sleep(void) { fd_set r; struct timeval t = { 0, 1000 }; usleep(1000); select(0, 0, 0, 0, &t); }
void	f_select(void) { int p[2]; fd_set r; struct timeval t = { 0, 1000 }; pipe(p); FD_ZERO(&r); FD_SET(p[0], &r); select(p[0]+1, &r, 0, 0, &t); write(p[1], "x", 1); FD_ZERO(&r); FD_SET(p[0], &r); select(p[0]+1, &r, 0, 0, 0); close(p[0]); close(p[1]); }
void	f_fork(void) { int s; if(fork() == 0) _exit(0); wait(&s); }

struct { char *name; void (*f)(void); } tab[] = {
	{ "getpwuid", f_getpwuid }, { "getpwnam", f_getpwnam }, { "getpwent", f_getpwent },
	{ "getgrgid", f_getgrgid }, { "getgrent", f_getgrent }, { "getlogin", f_getlogin },
	{ "gettimeofday", f_gettime }, { "times", f_times }, { "localtime", f_tz },
	{ "gethostname", f_host }, { "access", f_access }, { "stat", f_stat },
	{ "opendir", f_dir }, { "getcwd", f_cwd }, { "isatty", f_tty }, { "getuid", f_ids },
	{ "sysconf", f_conf }, { "getaddrinfo", f_addr }, { "a refused connect", f_sock },
	{ "listen", f_listen }, { "popen", f_popen }, { "mkstemp", f_tmp },
	{ "rename and others", f_files }, { "usleep", f_sleep }, { "select", f_select },
	{ "fork", f_fork },
};

int
main(void)
{
	int i, n, l, n2, l2;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for(i = 0; i < sizeof tab/sizeof tab[0]; i++){
		n = used();
		l = lowest();
		tab[i].f();
		tab[i].f();
		n2 = used();
		l2 = lowest();
		printf("%s %s", n == n2 && l == l2? "PASS": "FAIL", tab[i].name);
		if(n != n2 || l != l2){
			nfail++;
			printf(": %d open, now %d; first free %d, now %d", n, n2, l, l2);
		}
		printf("\n");
	}
	printf("%d failures\n", nfail);
	return nfail;
}
