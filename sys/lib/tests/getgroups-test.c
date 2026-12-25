/*
 * getgroups-test: the groups of this user, and the list of all groups.
 *
 *	pcc -o getgroups-test getgroups-test.c && ./getgroups-test
 *	gcc -w -o getgroups-test getgroups-test.c && ./getgroups-test
 *
 * getgroups always failed with EINVAL, and getgrent read /etc/group on a
 * system that has /adm/users, as getpwent did with /etc/passwd. From php's posix_getgroups test.
 */
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/types.h>
#include <grp.h>
#include <pwd.h>

int nfail;

void
check(int ok, char *s)
{
	printf("%s %s\n", ok? "PASS": "FAIL", s);
	if(!ok)
		nfail++;
}

int
main(void)
{
	static gid_t g[1000];
	struct group *e, *b;
	struct passwd *w, *v;
	char name[100];
	gid_t gid;
	int i, n, own, seen, all, same;

	n = getgroups(0, 0);
	check(n >= 0, "1 getgroups(0) counts");
	check(getgroups(1000, g) == n, "2 and gives as many");
	own = n == 0;
	for(i = 0; i < n; i++){
		printf("  group %d\n", (int)g[i]);
		if(g[i] == getgid())
			own = 1;
	}
	check(own, "3 the one of getgid() is among them");
	if(n > 1){
		errno = 0;
		check(getgroups(n-1, g) == -1 && errno == EINVAL, "4 too little room is EINVAL");
	}
	all = seen = 0;
	same = 1;
	setgrent();
	while((e = getgrent()) != NULL){
		all++;
		gid = e->gr_gid;
		strncpy(name, e->gr_name, sizeof name - 1);
		if(e->gr_mem == NULL)
			same = 0;
		if(gid == getgid())
			seen = 1;
		if((b = getgrnam(name)) == NULL || b->gr_gid != gid)
			same = 0;
	}
	endgrent();
	check(all > 0, "5 getgrent finds groups");
	check(seen, "6 ours too");
	check(same, "7 and getgrnam agrees");
	all = seen = 0;
	same = 1;
	setpwent();
	while((w = getpwent()) != NULL){
		all++;
		strncpy(name, w->pw_name, sizeof name - 1);
		gid = w->pw_uid;
		if(gid == getuid())
			seen = 1;
		if(w->pw_dir[0] != '/' || (v = getpwnam(name)) == NULL || v->pw_uid != gid)
			same = 0;
	}
	endpwent();
	check(all > 0 && seen, "8 getpwent finds users, and us");
	check(same, "9 and getpwnam agrees");
	printf("%d failures\n", nfail);
	return nfail;
}
