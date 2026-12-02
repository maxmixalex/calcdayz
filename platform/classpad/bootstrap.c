/* A small Hollyhock-2 loader. The separate code image uses the same work area
 * as the community CPDoom port, leaving the launcher at 0x8CFE0000 intact. */
#include <stdint.h>
extern unsigned char code_start[], code_end[];
extern void cdz_entry(void);
static const char code_name[] __attribute__((section(".bootstrap.data"))) = "\\\\fls0\\calcdayz.code";
__attribute__((section(".bootstrap.text")))
void cdz_bootstrap(void)
{
    int (*os_open)(const char *, int) = (int (*)(const char *, int))0x80057854;
    int (*os_read)(int, void *, int) = (int (*)(int, void *, int))0x800578A2;
    int (*os_close)(int) = (int (*)(int))0x80057912;
    int f = os_open(code_name, 1);
    if (f < 0) return;
    int n = (int)(code_end - code_start);
    int read_size = os_read(f, code_start, n);
    os_close(f);
    if (read_size == n) cdz_entry();
}
