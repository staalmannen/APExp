/*
 * pANS stdio -- puts
 */
#include "iolib.h"
int puts(const char *s){
	return fputs(s, stdout) == EOF || putchar('\n') == EOF ? EOF : 0;
}
