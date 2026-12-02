#include <stddef.h>
/* The Hollyhock OS exports memcpy/memset, but not memcmp. */
int memcmp(const void *left, const void *right, size_t n)
{
    const unsigned char *a = left, *b = right;
    while (n--) { if (*a != *b) return (int)*a - (int)*b; ++a; ++b; }
    return 0;
}
