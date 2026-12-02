#include "../platform/common/stdio_storage.h"
#include <assert.h>
#include <string.h>

static CdzGame first, second, loaded;
int main(void)
{
    const char *path="build/tests/storage-state.sav",*temp="build/tests/storage-state.tmp",*backup="build/tests/storage-state.bak";
    remove(path);remove(temp);remove(backup);
    cdz_init(&first,141,CDZ_NOVICE);second=first;second.player.water=321;
    assert(cdz_file_save(&first,path,temp,backup)==CDZ_OK);
    assert(cdz_file_save(&second,path,temp,backup)==CDZ_OK);
    assert(cdz_file_load_backup(&loaded,path,backup)==CDZ_OK);
    assert(cdz_state_hash(&loaded)==cdz_state_hash(&second));
    FILE *f=fopen(path,"wb");assert(f);assert(fwrite("truncated",1,9,f)==9);assert(!fclose(f));
    assert(cdz_file_load_backup(&loaded,path,backup)==CDZ_OK);
    assert(cdz_state_hash(&loaded)==cdz_state_hash(&first));
    /* A power loss after rotating the primary leaves only the backup. */
    assert(!remove(path));
    assert(cdz_file_load_backup(&loaded,path,backup)==CDZ_OK);
    assert(cdz_file_save(&second,path,temp,backup)==CDZ_OK);
    assert(cdz_file_exists(backup));
    assert(cdz_file_load_backup(&loaded,path,backup)==CDZ_OK);
    assert(cdz_state_hash(&loaded)==cdz_state_hash(&second));
    remove(path);remove(temp);remove(backup);
    puts("stdio storage: closed replacement, corrupt-primary fallback, backup-only recovery PASS");return 0;
}
