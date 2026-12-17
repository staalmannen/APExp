/*
 * Copyright (C) 2022-2026 alx@fastestcode.org
 * This software is distributed under the terms of the X/MIT license.
 * See the included COPYING file for further information.
 */

#include <X11/Intrinsic.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>
#include <unistd.h>
#include "main.h"
#include "const.h"
#include "exec.h"
#include "debug.h"

/*
 * APExp: NO_VFORK replaces vfork() with fork() plus a close-on-exec error
 * pipe.  The spawners below read the child's errno out of a volatile local,
 * which works only because vfork's child shares the parent's memory; after
 * a plain fork() that store lands in the child's own copy and a failed exec
 * would be reported as success.  POSIX.1-2008 removed vfork and Plan 9 has
 * none.  The pipe gives the same answer at the same moment: the write end
 * closes on a successful exec, so the parent's read returns 0, and a failed
 * exec writes the errno before _exit.  Without NO_VFORK this is upstream.
 */
#ifdef NO_VFORK
#include <fcntl.h>

static pid_t spawn_fork(int *fd)
{
	int p[2];
	pid_t pid;

	*fd = -1;
	if(pipe(p) == -1) return -1;
	if(fcntl(p[1], F_SETFD, FD_CLOEXEC) == -1) {
		close(p[0]);
		close(p[1]);
		return -1;
	}
	pid = fork();
	if(pid == 0) {
		close(p[0]);
		*fd = p[1];
	} else {
		close(p[1]);
		if(pid == -1)
			close(p[0]);
		else
			*fd = p[0];
	}
	return pid;
}

/* in the child, after a failed exec */
static void spawn_report(int fd, int errval)
{
	if(errval) write(fd, &errval, sizeof errval);
}

/* in the parent: blocks until the child has exec'd or reported */
static void spawn_collect(int fd, volatile int *errval)
{
	int e;
	ssize_t n;

	do n = read(fd, &e, sizeof e); while(n == -1 && errno == EINTR);
	if(n == sizeof e) *errval = e;
	close(fd);
}
#else
#define spawn_fork(fd) vfork()
#define spawn_report(fd, errval)
#define spawn_collect(fd, errval)
#endif

static inline int is_space(char c);
static char* get_var_value(const struct env_var_rec*, const char*);

/*
 * Expands environment variables found in 'in' and returns the expanded string
 * in 'out', which is allocated from the heap and must be freed by the caller.
 *
 * The vars array may contain variable definitions for words starting
 * with the % character, and must be terminated with a NULLed out record.
 * Any % prefixed words not found in vars will be looked up in X resources
 * APP_CLASS.ENV_RES_NAME. Any $ prefixed words will be expanded using getenv().
 *
 * Returns zero on success, errno otherwise.
 */
int expand_env_vars(const char *in, struct env_var_rec *vars, char **out)
{
	char *src;
	char *buf;
	char **parts;
	size_t nparts = 0;
	char *s, *p;
	int res = 0;
	
	src = strdup(in);
	if(!src) return ENOMEM;

	s = p = src;
	
	/* count parts and allocate temporary storage */
	while(*p) {
		if((*p == '$' && p[1] != '$') ||
			(*p == '%' && p[1] != '%')) nparts++;
		p++;
	}
	
	if(!nparts) {
		*out = src;
		return 0;
	}
	
	parts = calloc((nparts + 1) * 2, sizeof(char*));
	if(!parts) {
		free(src);
		return ENOMEM;
	}
	
	/* reset for parsing */
	nparts = 0;
	s = p = src;
	
	while(*p) {
		if(*p == '$' || *p == '%') {
			char vc = *p;
			
			/* double special char stands for literal */
			if(p[1] == vc) {
				memmove(p, p + 1, strlen(p));
				p++;
				continue;
			}
			
			/* starting point of the next part */
			parts[nparts++] = s;
			
			/* explicit scope ${...} */
			if(p[1] == '{') {
				p[0] = '\0';
				p += 2;
				s = p;
				
				while(*p && *p != '}') p++;

				if(*p == '\0') {
					res = EINVAL;
					break;
				}
				
				if(!(p - s)) break;
				
				buf = malloc((p - s) + 1);
				if(!buf) {
					res = errno;
					break;
				}
				memcpy(buf, s, p - s);
				buf[p - s] = '\0';
				
				s--;
				memmove(s, p + 1, strlen(p));
				
				p = s;
			} else { 
				/* implicit scope $...
				 * (eventually terminated by a space, dot, quote, or slash) */
				p[0] = '\0';
				p++;
				s = p;
				
				while(*p && *p != ' ' && *p != '\"' && *p != '\'' &&
					*p != '\t' && *p != '.' && *p != '\\' && *p != '/') p++;
				
				if(!(p - s)) {
					res = EINVAL;
					break;
				}
				
				buf = malloc((p - s) + 1);
				if(!buf) {
					res = errno;
					break;
				}
				memcpy(buf, s, p - s);
				buf[p - s] = '\0';

				memmove(s , p, strlen(p) + 1);
				
				p = s;
			}
			
			if(vc == '$') {
				parts[nparts++] = getenv(buf);
			} else { /* was % */
				parts[nparts++] = get_var_value(vars, buf);
			}
			free(buf);
		}
		p++;
	}
	
	if(!res) {
		size_t i, len = 1;
		
		/* add trailing part (if string didn't end with a variable) */
		if(p != s) parts[nparts++] = s;
		p = src;

		for(i = 0; i < nparts; i++) {
			if(parts[i] && *parts[i]) len += strlen(parts[i]);
		}
		
		/* compose parts into a single string */
		buf = malloc(len);
		if(buf) {
			buf[0] = '\0';

			for(i = 0; i < nparts; i++) {
				if(parts[i] && *parts[i]) strcat(buf, parts[i]);
			}
			*out = buf;
		} else {
			res = ENOMEM;
		}
	}
	
	free(parts);
	free(src);
	return res;
}

static char* get_var_value(const struct env_var_rec *v, const char *name)
{
	XrmDatabase rdb = XtDatabase(app_inst.display);
	char *sz_name;
	char *type;
	XrmValue value = { 0, NULL };
	size_t len;
	
	/* try context dependent variables first... */
	while(v && v->name) {
		if(!strcmp(v->name, name)) return v->value;
		v++;
	}
	
	/* ...then user variables in X resources */
	len = strlen(APP_CLASS) + strlen(ENV_RES_NAME) + strlen(name) + 3;
	sz_name = malloc(len);
	snprintf(sz_name, len, "%s.%s.%s", APP_CLASS, ENV_RES_NAME, name);
	if(!XrmGetResource(rdb, sz_name, sz_name, &type, &value)) {
		stderr_msg("WARNING! Undefined user variable: %s\n", name);
	}
	free(sz_name);

	return value.addr;
}

static inline int is_space(char c)
{
	char spc[] = " \t\n"; /* anything we consider a space character */
	return (strchr(spc, c)) ? 1 : 0;
}

/*
 * Splits cmd_spec into separate arguments, cmd_spec will be modified in
 * process and pointers into it placed in argv, terminated with NULL.
 * Quotation marks and escape character \ are threated similar to sh.
 * Returns zero on success, errno otherwise. Memory for the argv array is
 * allocated from heap and must be freed.
 */
int split_arguments(char *cmd_spec, char ***argv_ret, size_t *argc_ret)
{
	char *p, *t;
	char pc = 0;
	int done = 0;
	char **argv = NULL;
	size_t argv_size = 0;
	unsigned int argc = 0;
	
	p = cmd_spec;
	t = NULL;

	while(!done){
		if(!t){
			/* save the starting point */
			while(*p && is_space(*p)) p++;
			if(*p == '\0') break;
			t = p;
		}
		
		if(*p == '\\' && pc == '\\') {
			/* remove escaped \ and reset state */
			memmove(p - 1, p, strlen(p) + 1);
			pc = 0;
			continue;
		} 
		
		if(*p == '\"' || *p == '\''){
			if(pc == '\\'){
				/* literal " or ' */
				pc = *p;
				memmove(p - 1, p, strlen(p) + 1);
				continue;
			} else {
				/* quotation marks; remove them, ignoring blanks within */
				memmove(p, p + 1, strlen(p));

				do_quotes:				
				while(*p != '\"' && *p != '\''){
					if(*p == '\0'){
						if(argv) free(argv);
						stderr_msg("ERROR! "
							"Missing closing quotation mark in: %s\n",
							cmd_spec);
						return EINVAL;
					}
					pc = *p;
					p++;
					
					if(*p == '\\' && pc == '\\') {
						memmove(p - 1, p, strlen(p) + 1);
						pc = 0;
						goto do_quotes;
					} 
				}
				/* escaped " or '  within quotes */
				if(pc == '\\') {
					memmove(p - 1, p, strlen(p) + 1);
					pc = 0;
					goto do_quotes;
				}
				/* closing */
				memmove(p, p + 1, strlen(p));
			}
		}
		/* finish token if unescaped blank or zero */
		if((is_space(*p) && pc != '\\') || *p == '\0'){
			if(*p == '\0') done = 1;
			if(argv_size < argc + 1){
				char **new_ptr;
				new_ptr = realloc(argv, (argv_size += 32) * sizeof(char*));
				if(!new_ptr){
					if(argv) free(argv);
					return ENOMEM;
				}
				argv = new_ptr;
			}
			*p = '\0';
			argv[argc] = t;
			
			dbg_printf("argv[%d]: %s\n",argc,argv[argc]);
			
			t = NULL;
			argc++;
		} else if(pc == '\\' && is_space(*p)) {
			/* escaped blank; remove the \ */
			memmove(p - 1, p, strlen(p) + 1);
			pc = 0;
			continue;
		}
		
		pc = *p;
		p++;
	}
	
	if(!argc) return EINVAL;
	
	argv[argc] = NULL;
	*argv_ret = argv;
	if(argc_ret) *argc_ret = argc;

	return 0;
}

/*
 * Splits cmd_spec into separate arguments (see split_arguments)
 * and vfork-execvs it. Returns zero on success, errno otherwise.
 */
int spawn_cs_command(const char *cmd_spec)
{
	pid_t pid;
	char *str;
	char **argv;
	volatile int errval = 0;
	int spawn_fd;
	
	
	str = strdup(cmd_spec);
	if(!str) return errno;
	
	if( (errval = split_arguments(str, &argv, NULL)) )
		return errval;
	
	pid = spawn_fork(&spawn_fd);
	if(pid == 0){
		if( (setsid() == -1) || (execvp(argv[0], argv) == -1) )
			errval = errno;
		spawn_report(spawn_fd, errval);
		_exit(0);
	}else if(pid == -1){
		errval = errno;
	}else{
		spawn_collect(spawn_fd, &errval);
	}
	
	free(str);
	free(argv);

	return errval;
}

/*
 * Runs an executable file in a separate process with arguments specified.
 * Returns zero on success, errno otherwise.
 */
int spawn_command(const char *cmd, char * const *args, size_t nargs)
{
	pid_t pid;
	volatile int errval = 0;
	int spawn_fd;
	char **argv;
	size_t i = 0;
	
	argv = malloc( sizeof(char*) * (nargs + 2) );
	if(!argv) return errno;
	
	for(i = 0; i < nargs; i++) {
		argv[i + 1] = args[i];
	}	
	argv[0] = (char*)cmd;
	argv[nargs + 1] = NULL;
	
	pid = spawn_fork(&spawn_fd);
	if(pid == 0) {
		setsid();
		
		if(execvp(cmd, argv) == (-1))
			errval = errno;
		spawn_report(spawn_fd, errval);
		_exit(0);
	} else if(pid == -1) {
		errval = errno;
	} else {
		spawn_collect(spawn_fd, &errval);
	}

	free(argv);
	return errval;
}

/*
 * Runs an executable file (must be FQN) in a separate process.
 * Returns zero on success, errno otherwise.
 */
int spawn_exe(const char *cmd)
{
	pid_t pid;
	volatile int errval = 0;
	int spawn_fd;
	
	pid = spawn_fork(&spawn_fd);
	if(pid == 0){
		setsid();
		
		if(execl(cmd, cmd, NULL) == (-1))
			errval = errno;
		spawn_report(spawn_fd, errval);
		_exit(0);
	}else if(pid == -1){
		errval = errno;
	}else{
		spawn_collect(spawn_fd, &errval);
	}
	return errval;
}
