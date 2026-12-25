#include <stdio.h>
#include <pwd.h>
#include <stdlib.h>
#include <string.h>

/*
 * /adm/users, as getpwnam() has it: number:name:leader:members. This read
 * /etc/passwd, which Plan 9 does not have. A user has a negative number only if
 * it is no more than a group, such as adm; it is left in, as getpwnam() finds it.
 */

static char PASSWD[]	= "/adm/users";
static FILE *pwf = NULL;
static char line[BUFSIZ+2];
static char dirbuf[BUFSIZ+8];
static struct passwd passwd;

void
setpwent(void)
{
	if( pwf == NULL )
		pwf = fopen( PASSWD, "r" );
	else
		rewind( pwf );
}

void
endpwent(void)
{
	if( pwf != NULL ){
		fclose( pwf );
		pwf = NULL;
	}
}

struct passwd *
getpwent(void)
{
	char *p;

	if (pwf == NULL) {
		if( (pwf = fopen( PASSWD, "r" )) == NULL )
			return(0);
	}
	do{
		if( fgets(line, BUFSIZ, pwf) == NULL )
			return(0);
		line[strcspn(line, "\r\n")] = 0;
	}while( *line == '#' || (p = strchr(line, ':')) == NULL );
	*p++ = 0;
	passwd.pw_name = p;
	p[strcspn(p, ":")] = 0;
	passwd.pw_uid = passwd.pw_gid = atoi(line);
	passwd.pw_passwd = "";
	passwd.pw_gecos = "";
	sprintf(dirbuf, "/usr/%s", passwd.pw_name);
	passwd.pw_dir = dirbuf;
	passwd.pw_shell = "/bin/rc";
	return(&passwd);
}
