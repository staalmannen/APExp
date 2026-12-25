#include <u.h>
#include <libc.h>
#include <xshim_types.h>
#include "xs_region.h"

/*
 * The X region functions.  A region is a list of rectangles, which may
 * overlap, and the box around them.  A shape of its own is built from many
 * small ones in reading order (Tk's images with holes: one for each run of
 * pixels), so putting one in is cheap: it is joined to the last one where it
 * continues that, and looked for only among the last few.
 *
 * What draws with a region asks xs_region_bits() for a mask when a box is not
 * enough (xs_maskdraw in draw.c).
 */

enum { Look = 32 };

typedef struct Box Box;
struct Box {
	int x0, y0, x1, y1;
};

struct _XRegion {
	Box b;			/* around them all */
	Box *r;
	int n, max;
};

static int
hit(Box *a, Box *b)
{
	return a->x0 < b->x1 && b->x0 < a->x1 && a->y0 < b->y1 && b->y0 < a->y1;
}

static int
within(Box *a, Box *b)		/* a in b */
{
	return a->x0 >= b->x0 && a->x1 <= b->x1 && a->y0 >= b->y0 && a->y1 <= b->y1;
}

static void
add(Region g, int x0, int y0, int x1, int y1)
{
	Box b, *l, *t;
	int i;

	if(x0 >= x1 || y0 >= y1)
		return;
	b.x0 = x0;
	b.y0 = y0;
	b.x1 = x1;
	b.y1 = y1;
	for(i = g->n-1; i >= 0 && i >= g->n-Look; i--){
		l = &g->r[i];
		if(within(&b, l))
			return;
		if(l->x0 == x0 && l->x1 == x1 && l->y1 == y0){
			l->y1 = y1;
			goto Bounds;
		}
	}
	if(g->n > 0){
		l = &g->r[g->n-1];
		if(l->y0 == y0 && l->y1 == y1 && l->x1 == x0){
			l->x1 = x1;
			goto Bounds;
		}
	}
	if(g->n >= g->max){
		i = g->max ? 2*g->max : 4;
		if((t = realloc(g->r, i*sizeof *t)) == nil)
			return;
		g->r = t;
		g->max = i;
	}
	g->r[g->n++] = b;
Bounds:
	if(g->n == 1 && g->b.x0 >= g->b.x1)
		g->b = b;
	if(x0 < g->b.x0) g->b.x0 = x0;
	if(y0 < g->b.y0) g->b.y0 = y0;
	if(x1 > g->b.x1) g->b.x1 = x1;
	if(y1 > g->b.y1) g->b.y1 = y1;
}

static void
clear(Region g)
{
	g->n = 0;
	g->b.x0 = g->b.y0 = g->b.x1 = g->b.y1 = 0;
}

/* dst becomes tmp, which may have been made from it */
static void
take(Region dst, Region tmp)
{
	struct _XRegion o;

	o = *dst;
	*dst = *tmp;
	*tmp = o;
	XDestroyRegion(tmp);
}

Region
XCreateRegion(void)
{
	return mallocz(sizeof(struct _XRegion), 1);
}

int
XDestroyRegion(Region g)
{
	if(g != nil){
		free(g->r);
		free(g);
	}
	return 1;
}

int
XCopyRegion(Region src, Region dst)
{
	int i;

	if(src == nil || dst == nil || src == dst)
		return 0;
	clear(dst);
	for(i = 0; i < src->n; i++)
		add(dst, src->r[i].x0, src->r[i].y0, src->r[i].x1, src->r[i].y1);
	return 1;
}

int
XClipBox(Region g, XRectangle *r)
{
	r->x = r->y = 0;
	r->width = r->height = 0;
	if(g != nil && g->n > 0){
		r->x = g->b.x0;
		r->y = g->b.y0;
		r->width = g->b.x1 - g->b.x0;
		r->height = g->b.y1 - g->b.y0;
	}
	return 1;
}

int
XEmptyRegion(Region g)
{
	return g == nil || g->n == 0;
}

int
XUnionRectWithRegion(XRectangle *r, Region src, Region dst)
{
	if(r == nil || src == nil || dst == nil)
		return 0;
	XCopyRegion(src, dst);
	add(dst, r->x, r->y, r->x + r->width, r->y + r->height);
	return 1;
}

int
XUnionRegion(Region a, Region b, Region dst)
{
	Region t;
	int i;

	if(a == nil || b == nil || dst == nil)
		return 0;
	if(dst == b){
		t = a;
		a = b;
		b = t;
	}
	XCopyRegion(a, dst);
	if(b != dst)
		for(i = 0; i < b->n; i++)
			add(dst, b->r[i].x0, b->r[i].y0, b->r[i].x1, b->r[i].y1);
	return 1;
}

int
XIntersectRegion(Region a, Region b, Region dst)
{
	Region t;
	Box *p, *q;
	int i, j;

	if(a == nil || b == nil || dst == nil || (t = XCreateRegion()) == nil)
		return 0;
	if(hit(&a->b, &b->b))
		for(i = 0; i < a->n; i++)
			for(j = 0; j < b->n; j++){
				p = &a->r[i];
				q = &b->r[j];
				if(hit(p, q))
					add(t, p->x0 > q->x0 ? p->x0 : q->x0,
						p->y0 > q->y0 ? p->y0 : q->y0,
						p->x1 < q->x1 ? p->x1 : q->x1,
						p->y1 < q->y1 ? p->y1 : q->y1);
			}
	take(dst, t);
	return 1;
}

int
XSubtractRegion(Region a, Region b, Region dst)
{
	Region t, u;
	Box p, q;
	int i, j;

	if(a == nil || b == nil || dst == nil || (t = XCreateRegion()) == nil)
		return 0;
	XCopyRegion(a, t);
	for(j = 0; j < b->n && t->n > 0; j++){
		q = b->r[j];
		if(!hit(&t->b, &q))
			continue;
		if((u = XCreateRegion()) == nil)
			break;
		for(i = 0; i < t->n; i++){
			p = t->r[i];
			if(!hit(&p, &q)){
				add(u, p.x0, p.y0, p.x1, p.y1);
				continue;
			}
			add(u, p.x0, p.y0, p.x1, q.y0);
			if(p.y0 < q.y0) p.y0 = q.y0;
			add(u, p.x0, q.y1, p.x1, p.y1);
			if(p.y1 > q.y1) p.y1 = q.y1;
			add(u, p.x0, p.y0, q.x0, p.y1);
			add(u, q.x1, p.y0, p.x1, p.y1);
		}
		take(t, u);
	}
	take(dst, t);
	return 1;
}

int
XXorRegion(Region a, Region b, Region dst)
{
	Region t, u;
	int ok;

	t = XCreateRegion();
	u = XCreateRegion();
	ok = t != nil && u != nil && XSubtractRegion(a, b, t) && XSubtractRegion(b, a, u)
		&& XUnionRegion(t, u, dst);
	XDestroyRegion(t);
	XDestroyRegion(u);
	return ok;
}

Bool
XEqualRegion(Region a, Region b)
{
	Region t;
	int same;

	if(XEmptyRegion(a) || XEmptyRegion(b))
		return XEmptyRegion(a) && XEmptyRegion(b);
	if((t = XCreateRegion()) == nil)
		return 0;
	XXorRegion(a, b, t);
	same = t->n == 0;
	XDestroyRegion(t);
	return same;
}

int
XOffsetRegion(Region g, int dx, int dy)
{
	int i;
	Box *b;

	if(g == nil || g->n == 0)
		return 1;
	for(i = -1; i < g->n; i++){
		b = i < 0 ? &g->b : &g->r[i];
		b->x0 += dx;
		b->x1 += dx;
		b->y0 += dy;
		b->y1 += dy;
	}
	return 1;
}

Bool
XPointInRegion(Region g, int x, int y)
{
	int i;
	Box *b;

	if(g != nil)
		for(i = 0; i < g->n; i++){
			b = &g->r[i];
			if(x >= b->x0 && x < b->x1 && y >= b->y0 && y < b->y1)
				return 1;
		}
	return 0;
}

int
XRectInRegion(Region g, int x, int y, unsigned int w, unsigned int h)
{
	Region t;
	Box b;
	int i, r;

	b.x0 = x;
	b.y0 = y;
	b.x1 = x + (int)w;
	b.y1 = y + (int)h;
	if(g == nil || !hit(&b, &g->b))
		return RectangleOut;
	for(i = 0; i < g->n; i++)
		if(hit(&b, &g->r[i]))
			break;
	if(i == g->n)
		return RectangleOut;
	if((t = XCreateRegion()) == nil)
		return RectanglePart;
	add(t, b.x0, b.y0, b.x1, b.y1);
	XSubtractRegion(t, g, t);
	r = t->n == 0 ? RectangleIn : RectanglePart;
	XDestroyRegion(t);
	return r;
}

/* the pixels whose centres are inside */
Region
XPolygonRegion(XPoint *p, int n, int rule)
{
	Region g;
	double *x, v;
	int *d, i, j, k, m, y, y0, y1, w, a, b;

	if((g = XCreateRegion()) == nil || p == nil || n < 3)
		return g;
	x = malloc(n*sizeof *x);
	d = malloc(n*sizeof *d);
	if(x == nil || d == nil){
		free(x);
		free(d);
		return g;
	}
	y0 = y1 = p[0].y;
	for(i = 1; i < n; i++){
		if(p[i].y < y0) y0 = p[i].y;
		if(p[i].y > y1) y1 = p[i].y;
	}
	for(y = y0; y < y1; y++){
		m = 0;
		for(i = 0; i < n; i++){
			j = (i + 1) % n;
			if((p[i].y <= y) == (p[j].y <= y))
				continue;
			v = p[i].x + (y + 0.5 - p[i].y)*(p[j].x - p[i].x)/(p[j].y - p[i].y);
			for(k = m++; k > 0 && x[k-1] > v; k--){
				x[k] = x[k-1];
				d[k] = d[k-1];
			}
			x[k] = v;
			d[k] = p[i].y <= y ? 1 : -1;
		}
		w = 0;
		for(k = 0; k+1 < m; k++){
			w += d[k];
			if(rule == WindingRule ? w == 0 : k & 1)
				continue;
			a = floor(x[k] + 0.5);
			b = floor(x[k+1] + 0.5);
			add(g, a, y, b, y+1);
		}
	}
	free(x);
	free(d);
	return g;
}

/*
 * nil if g is a plain box.  Otherwise a bit for every pixel of its box, the
 * first in the high bit, with *bpl bytes a row.
 */
uchar*
xs_region_bits(Region g, int *bpl)
{
	uchar *bits, *l;
	Box *b;
	int i, x, y;

	if(g == nil || g->n < 2)
		return nil;
	*bpl = (g->b.x1 - g->b.x0 + 7)/8;
	if((bits = mallocz(*bpl*(g->b.y1 - g->b.y0), 1)) == nil)
		return nil;
	for(i = 0; i < g->n; i++){
		b = &g->r[i];
		for(y = b->y0; y < b->y1; y++){
			l = bits + (y - g->b.y0)**bpl;
			for(x = b->x0 - g->b.x0; x < b->x1 - g->b.x0; x++)
				l[x>>3] |= 0x80 >> (x&7);
		}
	}
	return bits;
}
