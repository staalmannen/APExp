#include <wchar.h>
#include <inttypes.h>

intmax_t
wcstoimax(const wchar_t *s, wchar_t **end, int base)
{
	return wcstoll(s, end, base);
}

uintmax_t
wcstoumax(const wchar_t *s, wchar_t **end, int base)
{
	return wcstoull(s, end, base);
}
