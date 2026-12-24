#include <u.h>
#include <libc.h>
#include "cpp.h"

Includelist	includelist[NINCLUDE];

char	*objname;

Once	incblocked[NONCE];
int	nblocked = 0;

static int
oncecmp(Once *a, Once *b)
{
	if(a->qid.path == b->qid.path)
	if(a->qid.type == b->qid.type)
	if(a->dev == b->dev)
	if(a->type == b->type)
		return 0;
	return 1;
}

char	*depfile, *deptarget;
int	depphony, depuser;

static char	**dep;
static int	ndep, adep;

void
adddep(char *f)
{
	int i, n;

	while (f[0]=='.' && f[1]=='/' && f[2]!='/')
		f += 2;
	if (depuser && ndep>0) {
		if (strncmp(f, "/sys/include/", 13) == 0)
			return;
		/* /amd64/include/ */
		if (f[0]=='/')
		for (i=0; i<NINCLUDE; i++) {
			if (includelist[i].file==NULL || strstr(includelist[i].file, "/include")==NULL)
				continue;
			n = strlen(includelist[i].file);
			if (includelist[i].file[0]=='/' && strchr(includelist[i].file+1, '/')!=NULL
			&& strncmp(strchr(includelist[i].file+1, '/'), "/include", 8)==0
			&& strncmp(f, includelist[i].file, n)==0 && f[n]=='/')
				return;
		}
	}
	for (i=0; i<ndep; i++)
		if (strcmp(dep[i], f)==0)
			return;
	if (ndep >= adep) {
		adep += 256;
		dep = realloc(dep, adep*sizeof(dep[0]));
		if (dep==NULL)
			error(FATAL, "Out of memory from realloc");
	}
	dep[ndep++] = strdup(f);
}

/* as make reads it */
static void
putname(int fd, char *s)
{
	char buf[2*256+2], *p;

	for (p=buf; *s && p<buf+sizeof buf-2; s++) {
		if (*s==' ' || *s=='#')
			*p++ = '\\';
		else if (*s=='$')
			*p++ = '$';
		*p++ = *s;
	}
	write(fd, buf, p-buf);
}

void
writedeps(void)
{
	int fd, i;

	fd = strcmp(depfile, "-")==0 ? 1 : create(depfile, 1, 0666);
	if (fd<0) {
		error(ERROR, "Can't create %s", depfile);
		return;
	}
	write(fd, deptarget, strlen(deptarget));
	write(fd, ":", 1);
	for (i=0; i<ndep; i++) {
		if (i>0)
			write(fd, " \\\n", 3);
		write(fd, " ", 1);
		putname(fd, dep[i]);
	}
	write(fd, "\n", 1);
	if (depphony)
		for (i=1; i<ndep; i++) {
			putname(fd, dep[i]);
			write(fd, ":\n", 2);
		}
	if (fd!=1)
		close(fd);
}

static int
curpos(int next)
{
	if (next)
		return cursource->pos;
	return NINCLUDE;
}

void
doinclude(Tokenrow *trp, int next)
{
	char fname[256], iname[256], *p;
	Includelist *ip;
	Source *s;
	int angled, len, fd, i, pos;
	Dir *d;
	Once n;

	trp->tp += 1;
	if (trp->tp>=trp->lp)
		goto syntax;
	if (trp->tp->type!=STRING && trp->tp->type!=LT) {
		len = trp->tp - trp->bp;
		expandrow(trp, "<include>");
		trp->tp = trp->bp+len;
	}
	if (trp->tp->type==STRING) {
		len = trp->tp->len-2;
		if (len > sizeof(fname) - 1)
			len = sizeof(fname) - 1;
		strncpy(fname, (char*)trp->tp->t+1, len);
		angled = 0;
	} else if (trp->tp->type==LT) {
		len = 0;
		trp->tp++;
		while (trp->tp->type!=GT) {
			if (trp->tp>trp->lp || len+trp->tp->len+2 >= sizeof(fname))
				goto syntax;
			strncpy(fname+len, (char*)trp->tp->t, trp->tp->len);
			len += trp->tp->len;
			trp->tp++;
		}
		angled = 1;
	} else
		goto syntax;
	trp->tp += 2;
	if (trp->tp < trp->lp || len==0)
		goto syntax;
	fname[len] = '\0';
	pos = NINCLUDE;
	if (fname[0]=='/') {
		fd = open(fname, 0);
		strcpy(iname, fname);
	} else {
		fd = -1;
		if (!angled) {
			strcpy(iname, cursource->filename);
			p = strrchr(iname, '/');
			if (p != NULL) {
				*p = '\0';
				strcat(iname, "/");
				strcat(iname, fname);
				fd = open(iname, 0);
			}
		}
		for (i=curpos(next)-1; fd<0 && i>=0; i--) {
			ip = &includelist[i];
			if (ip->file==NULL || ip->deleted || (angled && ip->always==0))
				continue;
			if (strlen(fname)+strlen(ip->file)+2 > sizeof(iname))
				continue;
			strcpy(iname, ip->file);
			strcat(iname, "/");
			strcat(iname, fname);
			if((fd = open(iname, 0)) >= 0){
					pos = i;
					break;
			}
		}
		if (fd<0 && angled && !next) {
			strcpy(iname, cursource->filename);
			p = strrchr(iname, '/');
			if(p != NULL) {
				*p = '\0';
				strcat(iname, "/");
				strcat(iname, fname);
				fd = open(iname, 0);
				pos = NINCLUDE-1;
			}
		}
	}
	if ( Mflag>1 || !angled&&Mflag==1 ) {
		write(1,objname,strlen(objname));
		write(1,iname,strlen(iname));
		write(1,"\n",1);
	}
	if (fd >= 0) {
		if (depfile)
			adddep(iname);
		d = dirfstat(fd);
		if (d == nil)
			error(FATAL, "Out of memory from dirfstat");
		n.qid = d->qid;
		n.type = d->type;
		n.dev = d->dev;
		free(d);
		for (i=0; i<nblocked; i++)
			if (oncecmp(incblocked+i, &n) == 0) {
				close(fd);
				return;
			}
		if (++incdepth > NINCDEPTH)
			error(FATAL, "#include too deeply nested");
		s = setsource((char*)newstring((uchar*)iname, strlen(iname), 0), fd, NULL);
		s->pos = pos;
		genline();
	} else {
		trp->tp = trp->bp+2;
		error(FATAL, "Could not find include file %r", trp);
	}
	return;
syntax:
	error(ERROR, "Syntax error in #include");
	return;
}

int
dohasinclude(Tokenrow *trp)
{
	char fname[256], iname[256], *p;
	Includelist *ip;
	int angled, len, fd, i;
	Token *tp = trp->tp;

	/* find '(' */
	tp++;
	while(tp < trp->lp && tp->type == WS) tp++;
	if(tp >= trp->lp || tp->type != LP) return 0;
	tp++;
	while(tp < trp->lp && tp->type == WS) tp++;
	if(tp >= trp->lp) return 0;

	if (tp->type==STRING) {
		len = tp->len-2;
		if (len > sizeof(fname) - 1)
			len = sizeof(fname) - 1;
		strncpy(fname, (char*)tp->t+1, len);
		angled = 0;
	} else if (tp->type==LT) {
		len = 0;
		tp++;
		while (tp->type!=GT) {
			if (tp>=trp->lp || len+tp->len+2 >= sizeof(fname))
				return 0;
			strncpy(fname+len, (char*)tp->t, tp->len);
			len += tp->len;
			tp++;
		}
		angled = 1;
	} else
		return 0;

	/* find ')' */
	tp++;
	while(tp < trp->lp && tp->type == WS) tp++;
	if(tp >= trp->lp || tp->type != RP) return 0;

	/* Update caller's tp to point at ')' so it can be replaced */
	trp->tp = tp;

	fname[len] = '\0';
	if (fname[0]=='/') {
		fd = open(fname, 0);
	} else {
		fd = -1;
		if (!angled) {
			strcpy(iname, cursource->filename);
			p = strrchr(iname, '/');
			if (p != NULL) {
				*p = '\0';
				strcat(iname, "/");
				strcat(iname, fname);
				fd = open(iname, 0);
			}
		}
		for (i=NINCLUDE-1; fd<0 && i>=0; i--) {
			ip = &includelist[i];
			if (ip->file==NULL || ip->deleted || (angled && ip->always==0))
				continue;
			if (strlen(fname)+strlen(ip->file)+2 > sizeof(iname))
				continue;
			strcpy(iname, ip->file);
			strcat(iname, "/");
			strcat(iname, fname);
			if((fd = open(iname, 0)) >= 0)
				break;
		}
	}
	if(fd >= 0) {
		close(fd);
		return 1;
	}
	return 0;
}

/*
 * Generate a line directive for cursource
 */
void
genline(void)
{
	static Token ta = { UNCLASS, NULL, 0, 0 };
	static Tokenrow tr = { &ta, &ta, &ta+1, 1 };
	uchar *p;

	if(nolineinfo)
		return;

	ta.t = p = (uchar*)outp;
	strcpy((char*)p, "#line ");
	p += sizeof("#line ")-1;
	p = (uchar*)outnum((char*)p, cursource->line);
	*p++ = ' '; *p++ = '"';
	if (cursource->filename[0]!='/' && wd[0]) {
		strcpy((char*)p, wd);
		p += strlen(wd);
		*p++ = '/';
	}
	strcpy((char*)p, cursource->filename);
	p += strlen((char*)p);
	*p++ = '"'; *p++ = '\n';
	ta.len = (char*)p-outp;
	outp = (char*)p;
	tr.tp = tr.bp;
	puttokens(&tr);
}

void
setobjname(char *f)
{
	int n = strlen(f);
	objname = (char*)domalloc(n+5);
	strcpy(objname,f);
	if(objname[n-2]=='.'){
		strcpy(objname+n-1,"$O: ");
	}else{
		strcpy(objname+n,"$O: ");
	}
}
