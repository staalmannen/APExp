/*
 * longname-test.c -- stat, fstat, readdir and rename with file names of
 * every length up to 200
 *
 * fstat() failed, with errno 0, for an open file whose name has 47
 * characters or more: the second try, after the kernel has said how large
 * the entry is, was two bytes short. GNU tar said "Cannot stat: ".
 * stat() had it right. Exits with the number of failures; 0 on gcc.
 */
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int nfail;

static void
report(char *what, int first, int bad)
{
	if(bad == 0)
		printf("PASS: %s\n", what);
	else{
		printf("FAIL: %s: %d lengths, from %d\n", what, bad, first);
		nfail++;
	}
}

int
main(void)
{
	char dir[64], name[256], to[300];
	int bad[6], first[6], n, i, fd;
	struct stat st, sf;
	struct dirent *e;
	DIR *d;
	static char *what[] = {"create", "stat", "fstat", "stat and fstat agree",
		"readdir", "rename and unlink"};

	memset(bad, 0, sizeof bad);
	memset(first, 0, sizeof first);
	sprintf(dir, "/tmp/longname.%d", (int)getpid());
	if(mkdir(dir, 0777) < 0 || chdir(dir) < 0){
		perror(dir);
		return 99;
	}
#define BAD(k) (bad[k]++ == 0 ? (first[k] = n) : 0)
	for(n = 1; n <= 200; n++){
		memset(name, 'x', n);
		name[n] = 0;
		fd = open(name, O_CREAT|O_RDWR, 0666);
		if(fd < 0 || write(fd, name, n) != n){
			BAD(0);
			continue;
		}
		if(stat(name, &st) < 0 || st.st_size != n)
			BAD(1);
		if(fstat(fd, &sf) < 0 || sf.st_size != n)
			BAD(2);
		else if(sf.st_ino != st.st_ino || sf.st_mode != st.st_mode)
			BAD(3);
		close(fd);
	}
	i = 0;
	d = opendir(".");
	while(d != NULL && (e = readdir(d)) != NULL)
		if(e->d_name[0] == 'x')
			i++;
	if(d != NULL)
		closedir(d);
	if(i != 200)
		n = i, BAD(4);
	for(n = 1; n <= 200; n++){
		memset(name, 'x', n);
		name[n] = 0;
		strcpy(to, name);
		to[0] = 'y';
		if(rename(name, to) < 0 || unlink(to) < 0)
			BAD(5);
	}
	for(i = 0; i < 6; i++)
		report(what[i], first[i], bad[i]);
	chdir("/");
	rmdir(dir);
	printf("longname-test: %d failure(s)\n", nfail);
	return nfail;
}
