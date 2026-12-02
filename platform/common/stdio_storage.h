#ifndef CDZ_STDIO_STORAGE_H
#define CDZ_STDIO_STORAGE_H
#include <stdio.h>
#include <stdbool.h>
#include "cdz/game.h"
static size_t cdz_file_read(void *ctx, void *data, size_t n) { return fread(data, 1, n, (FILE *)ctx); }
static size_t cdz_file_write(void *ctx, const void *data, size_t n) { return fwrite(data, 1, n, (FILE *)ctx); }
static int cdz_file_seek(void *ctx, uint32_t off) { return fseek((FILE *)ctx, (long)off, SEEK_SET); }
static inline bool cdz_file_asset(void *ctx, uint32_t off, void *data, uint16_t n)
{ return cdz_file_seek(ctx, off) == 0 && cdz_file_read(ctx, data, n) == n; }
static bool cdz_file_exists(const char *path)
{ FILE *f = fopen(path, "rb"); if (!f) return false; fclose(f); return true; }
static CdzResult cdz_file_load(CdzGame *g, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return CDZ_ERR_IO;
    CdzResult r = cdz_load(g, cdz_file_read, cdz_file_seek, f);
    fclose(f);
    return r;
}
static CdzResult cdz_file_load_backup(CdzGame *g, const char *path, const char *backup)
{
    CdzResult r = cdz_file_load(g, path);
    return r == CDZ_OK ? r : cdz_file_load(g, backup);
}
/* Some calculator filesystems cannot rename over an existing destination.
 * Rotate only after closing the replacement, and retain a recoverable backup
 * if power is lost between the two renames. Loading tries both generations. */
static CdzResult cdz_file_save(const CdzGame *g, const char *path, const char *temp, const char *backup)
{
    FILE *f = fopen(temp, "wb");
    if (!f) return CDZ_ERR_IO;
    CdzResult r = cdz_save(g, cdz_file_write, f);
    if (fflush(f) != 0) r = CDZ_ERR_IO;
    if (fclose(f) != 0) r = CDZ_ERR_IO;
    if (r == CDZ_OK && cdz_file_exists(path)) {
        remove(backup);
        if (rename(path, backup) != 0) r = CDZ_ERR_IO;
    }
    if (r == CDZ_OK && rename(temp, path) != 0) {
        rename(backup, path);
        r = CDZ_ERR_IO;
    }
    if (r != CDZ_OK) remove(temp);
    return r;
}
#endif
