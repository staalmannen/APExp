#!/bin/sh
# region-xcheck.sh -- xshim's X regions against a grid of pixels, on the host.
# 60000 random unions, intersections, differences and xors, also into one of
# their own operands, with the box, the mask, XRectInRegion and XEqualRegion of
# each.  They were bounding boxes, so an image with holes had black ones.
d=$(cd "$(dirname "$0")" && pwd)
t=$(mktemp -d) || exit 1
trap 'rm -rf "$t"' EXIT
cat >$t/u.h <<'E1'
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <string.h>
#define nil NULL
typedef unsigned char uchar;
static void *mallocz(size_t n,int z){return calloc(1,n);}
E1
: >$t/libc.h
cat >$t/xshim_types.h <<'E1'
typedef struct _XRegion *Region; typedef int Bool; typedef struct {short x,y;} XPoint; typedef struct {short x,y;unsigned short width,height;} XRectangle;
enum{RectangleOut,RectangleIn,RectanglePart,EvenOddRule=0,WindingRule};
int XDestroyRegion(Region);int XCopyRegion(Region,Region);int XSubtractRegion(Region,Region,Region);
E1
cat >$t/t.c <<'E1'
#include "xs_region.c"
#include <assert.h>
enum{N=40};typedef char G[N][N];
static int bad;
static void cmp(Region r,G g,char*w){int x0=N,y0=N,x1=0,y1=0;for(int y=0;y<N;y++)for(int x=0;x<N;x++){if(!!XPointInRegion(r,x,y)!=!!g[y][x]){if(!bad++)printf("%s differs at %d,%d\n",w,x,y);return;}if(g[y][x]){if(x<x0)x0=x;if(y<y0)y0=y;if(x>=x1)x1=x+1;if(y>=y1)y1=y+1;}}
 XRectangle b;XClipBox(r,&b);if(x1==0){if(!XEmptyRegion(r))bad++,puts("empty");}else if(b.x!=x0||b.y!=y0||b.x+b.width!=x1||b.y+b.height!=y1)if(!bad++)printf("%s box\n",w);
 int l;uchar*m=xs_region_bits(r,&l);if(m){for(int y=0;y<b.height;y++)for(int x=0;x<b.width;x++)if(!!(m[y*l+x/8]&(0x80>>(x&7)))!=!!g[b.y+y][b.x+x])bad++;free(m);}}
static void rnd(Region*r,G g){*r=XCreateRegion();memset(g,0,sizeof(G));for(int k=rand()%9;k>0;k--){XRectangle q={rand()%30,rand()%30,rand()%10,rand()%10};XUnionRectWithRegion(&q,*r,*r);for(int y=q.y;y<q.y+q.height;y++)for(int x=q.x;x<q.x+q.width;x++)g[y][x]=1;}}
int main(void){for(int t=0;t<60000;t++){Region a,b,d=XCreateRegion();G ga,gb,o;rnd(&a,ga);rnd(&b,gb);cmp(a,ga,"rects");int op=t%4,al=rand()%3;Region dst=al==0?d:al==1?a:b;
 int eq=!memcmp(ga,gb,sizeof ga);if(XEqualRegion(a,b)!=eq)bad++;Region c=XCreateRegion();XCopyRegion(a,c);if(!XEqualRegion(a,c))bad++;XDestroyRegion(c);
 {int x=rand()%30,y=rand()%30,w=1+rand()%9,h=1+rand()%9,in=0;for(int i=y;i<y+h;i++)for(int j=x;j<x+w;j++)in+=ga[i][j];int e=in==0?0:in==w*h?1:2;if(XRectInRegion(a,x,y,w,h)!=e)if(!bad++)puts("rectin");}
 for(int i=0;i<N*N;i++){int p=((char*)ga)[i],q=((char*)gb)[i];((char*)o)[i]=op==0?p|q:op==1?p&q:op==2?p&!q:p^q;}
 (op==0?XUnionRegion:op==1?XIntersectRegion:op==2?XSubtractRegion:XXorRegion)(a,b,dst);cmp(dst,o,op==0?"union":op==1?"intersect":op==2?"subtract":"xor");
 XDestroyRegion(a);XDestroyRegion(b);XDestroyRegion(d);}
 XPoint p[5]={{20,2},{30,35},{3,14},{37,14},{10,35}};for(int w=0;w<2;w++){Region r=XPolygonRegion(p,5,w);printf("star rule %d: centre %d arm %d out %d\n",w,XPointInRegion(r,20,20),XPointInRegion(r,20,8),XPointInRegion(r,3,3));XDestroyRegion(r);}
 printf("bad %d\n",bad);return bad;}
E1
gcc -g -fsanitize=address,undefined -w -I$t -I$d/../../src/ape/lib/xshim $t/t.c -o $t/t -lm && $t/t
