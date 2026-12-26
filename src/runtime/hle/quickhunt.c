// Town-presence timestamp used by touch layouts and item HUD transitions.
#include "../hle.h"
#define FN_TOWN_IDLE 0x8bd0fcu
volatile uint64_t g_town_ns;
static void town_idle(Cpu*c){
    g_town_ns=plat_now_ns();
    fnhook_call_original(c,FN_TOWN_IDLE);
}
void quickhunt_init(void){
    fnhook_set(FN_TOWN_IDLE,hle_register("touch:town_idle",town_idle));
}
