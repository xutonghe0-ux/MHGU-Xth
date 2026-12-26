#include "config.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
volatile uint64_t g_present_count;
int main(void){
 const char *p="auto-run-save.ini";_putenv_s("MHGU_CONFIG",p);remove(p);
 char error[256];g_config=config_defaults();config_load();
 for(int backend=0;backend<2;backend++)for(int on=0;on<2;on++) {
  Config c=config_editable();c.network_backend=backend;c.touch_auto_r=on;
  assert(config_save(&c,error,sizeof error));assert(config_live_touch_auto_r()==on);
  g_config=config_defaults();config_load();c=config_editable();
  assert(c.touch_auto_r==on&&c.network_backend==backend);
 }
 FILE *f=fopen(p,"wb");assert(f);fputs("[Network]\nBackend = 2\n[Touch]\nAutoR = On\n",f);fclose(f);
 g_config=config_defaults();config_load();Config c=config_editable();assert(c.network_backend==0&&c.touch_auto_r==1);
 assert(config_save(&c,error,sizeof error));remove(p);
 puts("PASS: real config_save/config_load: AutoR On/Off persists on both backends; old native selection migrates and saves.");return 0;
}
