/* CE Libraries v15.0 load at most GRAPHX 10419 + FILEIOC 2306 + KEYPADC
 * 84 bytes into user RAM. The report validates these sizes against clibs.8xg.
 * LibLoad itself executes from archive and uses the LCD cursor MMIO scratch. */
CDZ_SHARED_CODE_MAX = 12809;
CDZ_SAVE_RAM_MAX = 4096;
/* Reserve room above the application for VAT entries and OS working data.
 * Existing unrelated RAM variables consume this room too; keep them archived. */
CDZ_OS_RAM_RESERVE = 8192;
ASSERT(BSSHEAP_LOW == 0xD052C6, "CE scratch region base changed")
ASSERT(BSSHEAP_HIGH - BSSHEAP_LOW <= 49152, "CE BSS/heap arena exceeds 48 KiB")
ASSERT(STACK_HIGH + 1 - BSSHEAP_HIGH >= 8192, "CE private stack is too small")
ASSERT(STACK_HIGH + 1 <= 0xD13FD8, "CE private stack overlaps reserved OS memory")
ASSERT(LOAD_ADDR == 0xD1A87F, "CE program load address changed")
ASSERT(___data_high + CDZ_SHARED_CODE_MAX + CDZ_SAVE_RAM_MAX + CDZ_OS_RAM_RESERVE <= 0xD3FFFF,
       "CE decompressed program plus libraries/save/OS reserve exceeds user RAM")
