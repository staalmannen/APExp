#include <wordexp.h>
#include <unistd.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/wait.h>
#include <signal.h>
#include <errno.h>
#include <fcntl.h>

/* musl's: the shell does the work, and prints the words with a 0 after each */

extern void	_shexec(const char*);

static void
reap(pid_t pid)
{
	int status;

	while(waitpid(pid, &status, 0) < 0 && errno == EINTR)
		;
}

static char *
getword(FILE *f)
{
	char *s;
	size_t n;

	s = 0;
	n = 0;
	if(getdelim(&s, &n, 0, f) < 0){
		free(s);
		return 0;
	}
	return s;
}

/* what WRDE_NOCMD forbids, and what must be quoted */
static int
check(const char *s, int nocmd)
{
	int sq, dq, np, sub;

	sq = dq = np = sub = 0;	/* after a $( ) only the shell knows */
	for(; *s; s++)
		switch(*s){
		case '\\':
			if(!sq && !*++s)
				return WRDE_SYNTAX;
			break;
		case '\'':
			if(!dq)
				sq ^= 1;
			break;
		case '"':
			if(!sq)
				dq ^= 1;
			break;
		case '(':
			if(np)
				np++;
			else if(!(sq|dq|sub))
				return WRDE_BADCHAR;
			break;
		case ')':
			if(np)
				np--;
			else if(!(sq|dq|sub))
				return WRDE_BADCHAR;
			break;
		case '\n':
		case '|':
		case '&':
		case ';':
		case '<':
		case '>':
		case '{':
		case '}':
			if(!(sq|dq|np|sub))
				return WRDE_BADCHAR;
			break;
		case '$':
			if(sq)
				break;
			if(s[1] == '{'){
				/* a name with braces: skip those */
				while(*s && *s != '}'){
					if(*s == '`' || *s == '$' && s[1] == '(' && s[2] != '(')
						if(nocmd)
							return WRDE_CMDSUB;
					s++;
				}
				if(!*s)
					return WRDE_SYNTAX;
				break;
			}
			if(s[1] != '(')
				break;
			if(s[2] == '('){
				s += 2;
				np += 2;
				break;
			}
			if(nocmd)
				return WRDE_CMDSUB;
			s++;
			np++;
			sub = 1;
			break;
		case '`':
			if(sq)
				break;
			if(nocmd)
				return WRDE_CMDSUB;
			while(*++s && *s != '`')
				if(*s == '\\' && !*++s)
					return WRDE_SYNTAX;
			if(!*s)
				return WRDE_SYNTAX;
			break;
		}
	return !sub && (sq|dq|np)? WRDE_SYNTAX: 0;
}

/* the variable that is not there, under WRDE_UNDEF, is an error of the shell */
static char *
command(const char *s, int flags)
{
	static char pre[] = "set --;printf '%s\\0' x ";
	char *c;
	int n;

	n = strlen(s) + sizeof pre + 40;
	c = malloc(n);
	if(c != 0)
		snprintf(c, n, "%s%s%s", flags&WRDE_UNDEF? "set -u;": "", pre, s);
	return c;
}

static int
expand(const char *s, wordexp_t *we, int flags)
{
	size_t i, l, wc;
	char *w, *cmd, **wv, **tmp;
	int err, p[2], null, status;
	pid_t pid;
	FILE *f;

	wc = 0;
	wv = 0;
	if(flags & WRDE_REUSE)
		wordfree(we);
	if((err = check(s, flags & WRDE_NOCMD)) != 0)
		return err;
	if(flags & WRDE_APPEND){
		wc = we->we_wordc;
		wv = we->we_wordv;
	}
	i = wc;
	if(flags & WRDE_DOOFFS)
		i += we->we_offs;
	else
		we->we_offs = 0;

	if((cmd = command(s, flags)) == 0)
		goto nospace;
	if(pipe(p) < 0){
		free(cmd);
		goto nospace;
	}
	pid = fork();
	if(pid < 0){
		close(p[0]);
		close(p[1]);
		free(cmd);
		goto nospace;
	}
	if(pid == 0){
		close(p[0]);
		if(p[1] != 1){
			dup2(p[1], 1);
			close(p[1]);
		}
		if(!(flags & WRDE_SHOWERR)){
			null = open("/dev/null", O_WRONLY);
			if(null >= 0 && null != 2){
				dup2(null, 2);
				close(null);
			}
		}
		_shexec(cmd);
		_exit(127);
	}
	close(p[1]);
	free(cmd);
	f = fdopen(p[0], "r");
	if(f == 0){
		close(p[0]);
		kill(pid, SIGKILL);
		reap(pid);
		goto nospace;
	}

	l = wv? i+1: 0;
	w = getword(f);			/* the x: did it get that far? */
	if(w == 0){
		fclose(f);
		status = 0;
		while(waitpid(pid, &status, 0) < 0 && errno == EINTR)
			;
		if(flags & WRDE_UNDEF && WIFEXITED(status) && WEXITSTATUS(status) != 2)
			return WRDE_BADVAL;
		return WRDE_SYNTAX;
	}
	free(w);
	while((w = getword(f)) != 0){
		if(i+1 >= l){
			l += l/2+10;
			if(l < i+2)
				l = i+2;
			tmp = realloc(wv, l*sizeof(char*));
			if(tmp == 0){
				free(w);
				err = WRDE_NOSPACE;
				break;
			}
			wv = tmp;
		}
		wv[i++] = w;
		wv[i] = 0;
	}
	fclose(f);
	reap(pid);

	if(wv == 0)
		wv = calloc(i+1, sizeof(char*));
	if(wv == 0)
		goto nospace;
	we->we_wordv = wv;
	we->we_wordc = i;
	if(flags & WRDE_DOOFFS){
		for(i = we->we_offs; i > 0; i--)
			wv[i-1] = 0;
		we->we_wordc -= we->we_offs;
	}
	return err;

nospace:
	if(!(flags & WRDE_APPEND)){
		we->we_wordc = 0;
		we->we_wordv = 0;
	}
	return WRDE_NOSPACE;
}

int
wordexp(const char *s, wordexp_t *we, int flags)
{
	return expand(s, we, flags);
}

void
wordfree(wordexp_t *we)
{
	size_t i;

	if(we->we_wordv == 0)
		return;
	for(i = 0; i < we->we_wordc; i++)
		free(we->we_wordv[we->we_offs+i]);
	free(we->we_wordv);
	we->we_wordv = 0;
	we->we_wordc = 0;
}
