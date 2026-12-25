#include <ftw.h>

/* nftw() passes one argument more, which fn does not look at */
int
ftw(const char *path, int (*fn)(const char *, const struct stat *, int), int depth)
{
	return nftw(path, (int (*)(const char *, const struct stat *, int, struct FTW *))fn, depth, FTW_PHYS);
}
