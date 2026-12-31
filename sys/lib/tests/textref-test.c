#include <stdio.h>
/* reading a function's own bytes through its name: 7l and jl had taken the
 * name for a place in the data */
static int f(int a){ return a*3+1; }
static int (*volatile fp)(int) = f;
int main(void){ int bad=0, i; const unsigned char *volatile q=(const unsigned char*)fp;
 if(*(const unsigned int*)(size_t)f != *(const unsigned int*)q) bad++;
 if(*(const unsigned char*)(size_t)f != q[0]) bad++;
 if(((const unsigned char*)(size_t)f)[2] != q[2]) bad++;
 i = f(3); if(i != 10) bad++;
 printf("%s  a function's bytes through its name\n%d failure(s)\n", bad?"FAIL":"PASS", bad); return bad; }
