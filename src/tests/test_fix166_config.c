// Persistence and live-value regression for the optional Relink features.
#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
volatile uint64_t g_present_count;
int main(int argc, char **argv) {
    assert(argc == 2);
    _putenv_s("MHGU_CONFIG",argv[1]);
    config_load();
    Config c = config_editable();
    char error[512], name[256];
    c.aniso = 8;
    c.share_deviant = 0;
    c.backups_on = 1;
    c.save_backups = 7;
    c.ldn_friend_requests = 0;
    c.ldn_friend_online_notices = 1;
    c.ldn_friend_hub_notices = 1;
    c.second_display = 1;
    strcpy(c.bottom_panels, "map@0,0 itembar@2,0");
    strcpy(c.audio_device, "Regression audio device");
    assert(config_save(&c, error, sizeof error));
    assert(config_live_aniso() == 8);
    assert(!config_live_share_deviant());
    assert(config_live_save_backups() == 7);
    assert(!config_live_friend_requests());
    assert(config_live_friend_online_notices() && config_live_friend_hub_notices());
    config_audio_device(name, sizeof name);
    assert(!strcmp(name, c.audio_device));
    config_load();
    Config d = config_editable();
    assert(d.aniso == 8 && !d.share_deviant && d.save_backups == 7);
    assert(d.second_display && !strcmp(d.bottom_panels, c.bottom_panels));
    assert(!strcmp(d.audio_device, c.audio_device));
    assert(!d.ldn_friend_requests && d.ldn_friend_online_notices && d.ldn_friend_hub_notices);
    d.backups_on = 0;
    assert(config_save(&d, error, sizeof error));
    assert(config_live_save_backups() == 0);
    config_second_display_request();
    assert(config_second_display_take_request());
    assert(!config_second_display_take_request());
    remove(argv[1]);
    puts("PASS: fix166 configuration roundtrip and live settings");
    return 0;
}
