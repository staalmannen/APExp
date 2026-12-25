#include <stdio.h>
#include <grp.h>
#include <stdlib.h>
#include <string.h>

/*
 * /adm/users, as getgrnam() has it: number:name:leader:members, where every
 * user is a group too. This read /etc/group, which Plan 9 does not have.
 */

#define	MAXGRP	100

static char GROUP[] = "/adm/users";
static FILE *grf = NULL;
static char line[BUFSIZ+1];
static struct group group;
static char *gr_mem[MAXGRP+1];

void
setgrent(void)
{
	if( !grf )
		grf = fopen( GROUP, "r" );
	else
		rewind( grf );
}

void
endgrent(void)
{
	if( grf ){
		fclose( grf );
		grf = NULL;
	}
}

static char *
grskip(char *p, int c)
{
	while( *p && *p != c ) ++p;
	if( *p ) *p++ = 0;
	return( p );
}

struct group *
getgrent(void)
{
	char *p, **q;

	if( !grf && !(grf = fopen( GROUP, "r" )) )
		return(NULL);
	do{
		if( !(p = fgets( line, BUFSIZ, grf )) )
			return(NULL);
	}while( *p == '\n' || *p == '#' );
	grskip(p,'\n');
	group.gr_gid = atoi(p);
	group.gr_name = p = grskip(p,':');
	group.gr_passwd = "";
	p = grskip(p,':');	/* leader */
	p = grskip(p,':');
	grskip(p,':');
	group.gr_mem = gr_mem;
	q = gr_mem;
	while( *p && q < &gr_mem[MAXGRP] ){
		*q++ = p;
		p = grskip(p,',');
	}
	*q = NULL;
	return( &group );
}
