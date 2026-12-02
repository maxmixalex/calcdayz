#include "cdz/platform.h"
#include <fileioc.h>
#include <string.h>

extern void cdz_ce_refresh_assets(void);

/* Saves use two generations of 4 KiB AppVars. Only the current chunk is ever
 * in OS RAM. An archived index is written last, so interrupted saves retain
 * the previous complete generation without allocating a second game state. */
#define SAVE_CHUNK 4096u
#define SAVE_PARTS ((CDZ_SAVE_MAX + SAVE_CHUNK - 1u) / SAVE_CHUNK)
typedef struct { uint8_t handle, bank, part, failed; uint16_t used; uint32_t size; } SaveWriter;
typedef struct { const uint8_t *part[SAVE_PARTS]; uint32_t size, pos; } SaveReader;
static void save_name(char name[9], uint8_t bank, unsigned part)
{
    memcpy(name, "CDZSA00", 8);
    name[4] = (char)('A' + bank);
    name[5] = (char)('0' + part / 10u);
    name[6] = (char)('0' + part % 10u);
}
static void index_name(char name[9], uint8_t bank)
{ memcpy(name, "CDZSAIDX", 9); name[4] = (char)('A' + bank); }
static uint32_t read_u32(const uint8_t *p)
{ return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static void write_u32(uint8_t *p, uint32_t v)
{ for (unsigned i = 0; i < 4; ++i) { p[i] = (uint8_t)v; v >>= 8; } }
static bool read_index(uint8_t bank, uint32_t *seq, uint32_t *size)
{
    char name[9]; uint8_t bytes[12]; index_name(name, bank);
    uint8_t h = ti_Open(name, "r");
    bool ok = h && ti_GetSize(h) == sizeof bytes && ti_Read(bytes, 1, sizeof bytes, h) == sizeof bytes;
    if (h) ti_Close(h);
    if (!ok || memcmp(bytes, "CDZS", 4)) return false;
    *seq = read_u32(bytes + 4); *size = read_u32(bytes + 8);
    return *size > 16 && *size <= CDZ_SAVE_MAX;
}
static bool finish_chunk(SaveWriter *s)
{
    if (!s->handle) return true;
    bool ok = ti_SetArchiveStatus(true, s->handle) != 0;
    ti_Close(s->handle); s->handle = 0;
    if (!ok) s->failed = 1;
    return ok;
}
static size_t save_write(void *ctx, const void *data, size_t n)
{
    SaveWriter *s = ctx; const uint8_t *p = data; size_t done = 0;
    if (s->failed) return 0;
    while (done < n) {
        if (!s->handle) {
            char name[9];
            if (s->part >= SAVE_PARTS) { s->failed = 1; break; }
            save_name(name, s->bank, s->part++);
            s->handle = ti_Open(name, "w"); s->used = 0;
            if (!s->handle) { s->failed = 1; break; }
        }
        size_t count = SAVE_CHUNK - s->used;
        if (count > n - done) count = n - done;
        size_t written = ti_Write(p + done, 1, count, s->handle);
        done += written; s->size += written; s->used += written;
        if (written != count) { s->failed = 1; break; }
        if (s->used == SAVE_CHUNK && !finish_chunk(s)) break;
    }
    return done;
}
static size_t save_read(void *ctx, void *data, size_t n)
{
    SaveReader *s = ctx; uint8_t *p = data; size_t done = 0;
    if (s->pos > s->size) return 0;
    if (n > s->size - s->pos) n = (size_t)(s->size - s->pos);
    while (done < n) {
        unsigned part = (unsigned)(s->pos / SAVE_CHUNK), off = (unsigned)(s->pos % SAVE_CHUNK);
        size_t count = SAVE_CHUNK - off;
        if (count > n - done) count = n - done;
        memcpy(p + done, s->part[part] + off, count);
        done += count; s->pos += count;
    }
    return done;
}
static int save_seek(void *ctx, uint32_t offset)
{ SaveReader *s = ctx; if (offset > s->size) return -1; s->pos = offset; return 0; }
static CdzResult load_bank(CdzGame *g, uint8_t bank, uint32_t size)
{
    SaveReader s; s.size = size; s.pos = 0;
    unsigned count = (unsigned)((size + SAVE_CHUNK - 1u) / SAVE_CHUNK);
    for (unsigned i = 0; i < count; ++i) {
        char name[9]; save_name(name, bank, i);
        uint8_t h = ti_Open(name, "r");
        uint16_t expected = i + 1u < count ? SAVE_CHUNK : (uint16_t)(size - i * SAVE_CHUNK);
        if (!h) return CDZ_ERR_IO;
        if (ti_GetSize(h) != expected) { ti_Close(h); return CDZ_ERR_FORMAT; }
        s.part[i] = ti_GetDataPtr(h); ti_Close(h);
    }
    return cdz_load(g, save_read, save_seek, &s);
}
bool cdz_platform_has_save(void)
{
    uint32_t seq, size;
    return read_index(0, &seq, &size) || read_index(1, &seq, &size);
}
CdzResult cdz_platform_load(CdzGame *g)
{
    uint32_t seq[2] = {0,0}, size[2] = {0,0};
    bool valid[2] = {read_index(0, &seq[0], &size[0]), read_index(1, &seq[1], &size[1])};
    uint8_t first = valid[1] && (!valid[0] || (int32_t)(seq[1] - seq[0]) > 0);
    CdzResult r = valid[first] ? load_bank(g, first, size[first]) : CDZ_ERR_IO;
    if (r != CDZ_OK && valid[first ^ 1u]) r = load_bank(g, first ^ 1u, size[first ^ 1u]);
    return r;
}
CdzResult cdz_platform_save(const CdzGame *g)
{
    uint32_t seq[2] = {0,0}, size[2];
    bool valid[2] = {read_index(0, &seq[0], &size[0]), read_index(1, &seq[1], &size[1])};
    uint8_t current = valid[1] && (!valid[0] || (int32_t)(seq[1] - seq[0]) > 0);
    uint8_t target = current ^ 1u;
    char name[9]; index_name(name, target); ti_Delete(name);
    SaveWriter s = {0,target,0,0,0,0};
    CdzResult r = cdz_save(g, save_write, &s);
    if (!finish_chunk(&s) || s.failed) r = CDZ_ERR_IO;
    if (r == CDZ_OK) {
        uint8_t bytes[12]; memcpy(bytes, "CDZS", 4);
        write_u32(bytes + 4, seq[current] + 1u); write_u32(bytes + 8, s.size);
        uint8_t h = ti_Open(name, "w");
        if (!h) r = CDZ_ERR_IO;
        else {
            if (ti_Write(bytes, 1, sizeof bytes, h) != sizeof bytes || !ti_SetArchiveStatus(true, h)) r = CDZ_ERR_IO;
            ti_Close(h);
        }
        if (r != CDZ_OK) ti_Delete(name);
    }
    cdz_ce_refresh_assets();
    return r;
}
