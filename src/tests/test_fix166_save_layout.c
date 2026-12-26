// Run in a dedicated empty test folder. Uses synthetic saves, never player data.
#include "rt.h"
#include "save_layout.h"
#include <assert.h>
#include <string.h>
#include <sys/stat.h>
const char *g_save_dir = "migration-lab/MHGURecomp/save";
static void fake_save(const char *path, unsigned char value) {
    FILE *f = fopen(path, "wb"); assert(f);
    assert(!fseek(f, 5159100 - 1, SEEK_SET)); assert(fputc(value, f) != EOF);
    assert(!fseek(f, 0x14, SEEK_SET));
    const unsigned char mark[] = {0x74,0xee,0xb2,0x36};
    assert(fwrite(mark,1,4,f)==4); assert(!fclose(f));
}
static unsigned char last_byte(const char *path) {
    FILE *f=fopen(path,"rb");assert(f);assert(!fseek(f,-1,SEEK_END));int v=fgetc(f);fclose(f);return (unsigned char)v;
}
int main(void) {
    mkdir("migration-lab",0755); mkdir("migration-lab/MHGURecomp",0755);
    mkdir("migration-lab/MHGURecomp/save",0755); mkdir("migration-lab/MHGURecomp/save/save_0",0755);
    fake_save("migration-lab/MHGURecomp/save/save_0/system",17);
    fake_save("migration-lab/MHGURecomp/save/save_0/system_backup",18);
    save_layout_init(g_save_dir,false);
    char slot[1200];save_layout_slot("save_0",slot,sizeof slot);
    assert(!strcmp(slot,"migration-lab/Saves"));
    assert(last_byte("migration-lab/Saves/system")==17);
    assert(last_byte("migration-lab/Saves/system_backup")==18);
    assert(last_byte("migration-lab/MHGURecomp/save/save_0/system")==17);
    fake_save("migration-lab/Saves/system",19);
    save_layout_init(g_save_dir,false);
    assert(last_byte("migration-lab/Saves/system")==19);
    fake_save("migration-lab/Saves/.cloud-pending",20);
    save_layout_apply_cloud();
    assert(last_byte("migration-lab/Saves/system")==20);
    assert(last_byte("migration-lab/Saves/system.cloud-before")==19);
    save_layout_init(g_save_dir,true);
    save_layout_slot("save_0",slot,sizeof slot);
    assert(!strcmp(slot,"migration-lab/MHGURecomp/save/save_0"));
    puts("PASS: save migration preserves old saves, keeps newer saves, backs up before restore, and respects custom folders");
    return 0;
}
