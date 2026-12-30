#pragma once
#include <stdint.h>

#define PALICO_SKILL_LIST 0x94a2a4u
// Native 1280 x 720 coordinates, after the menu viewport transform.
enum PalicoSkillPane { SKILL_OUTSIDE, SKILL_LIST, SKILL_INFO };
static inline enum PalicoSkillPane palico_skill_pane(float x, float y) {
    if (y >= 52 && y < 356 && x >= 28 && x < 404) return SKILL_LIST;
    if (y >= 52 && y < 494 && x >= 466 && x < 850) return SKILL_INFO;
    return SKILL_OUTSIDE;
}

static inline const char *palico_skill_key(enum PalicoSkillPane pane, int dir) {
    if (!dir) return 0;
    if (pane == SKILL_LIST) return dir < 0 ? "LEFT" : "RIGHT";
    if (pane == SKILL_INFO) return dir < 0 ? "L" : "R";
    return 0;
}

enum PalicoPagingPane { PALICO_PAGING_NONE, PALICO_PAGING_LIST, PALICO_PAGING_DETAILS, PALICO_PAGING_SUBPAGE };
static inline enum PalicoPagingPane palico_paging_pane711(float x,float y){
    if(x>=20 && x<410 && y>=49 && y<357)return PALICO_PAGING_LIST;
    if(x<460 || x>=852 || y<49 || y>=495)return PALICO_PAGING_NONE;
    return y<198?PALICO_PAGING_DETAILS:PALICO_PAGING_SUBPAGE;
}
static inline const char *palico_paging_key711(enum PalicoPagingPane pane,int direction){
    if(!direction)return 0;
    switch(pane){
    case PALICO_PAGING_LIST:return direction<0?"LEFT":"RIGHT";
    case PALICO_PAGING_DETAILS:return direction<0?"L":"R";
    case PALICO_PAGING_SUBPAGE:return direction<0?"STICK_LEFT":"STICK_RIGHT";
    default:return 0;
    }
}

// Shared layouts used by Palico equip, register, rename, delete and apply-set screens.
static inline int palico_role527(uint32_t lr){
    switch(lr){
    case 0x9567c0:case 0x94f750:case 0x950eac:case 0x951c70:case 0x951ddc:case 0x95231c:return 1;
    case 0x94aad0:case 0x94b460:case 0x94c054:case 0x94c11c:case 0x94c51c:case 0x9510e8:return 2;
    case 0x956784:case 0x9571d4:case 0x94ab18:case 0x94b6a4:case 0x94c08c:case 0x94c154:case 0x94c554:case 0x951040:return 3;
    default:return 0;
    }
}
static inline bool palico_palette527(uint32_t lr){
    return lr==0x94cd50 || lr==0x94def8 || lr==0x94e13c || lr==0x950914 || lr==0x950a9c;
}
static inline int palico_panel527(int role,float x,float y){
    if(role==1)return x>=28 && x<372 && y>=52 && y<390;
    if(role==2)return x>=872 && x<1252 && y>=52 && y<505;
    if(role==3)return x>=466 && x<850 && y>=52 && y<264;
    return 0;
}
static inline int palico_cell527(int role,int cells,int cols,float x,float y){
    if(role==1 && cols==1 && x>=28 && x<372 && y>=100 && y<388){
        int row=(int)((y-100)/36);return row<cells?row:-1;
    }
    if(role==2 && cols==10 && x>=880 && x<1240 && y>=100 && y<460){
        int cell=(int)((y-100)/36)*10+(int)((x-880)/36);return cell<cells?cell:-1;
    }
    return -1;
}
static inline int palico_arrow527(int role,float x,float y){
    if(role==1 && y>=52 && y<96){if(x>=224 && x<266)return -1;if(x>=328 && x<372)return 1;}
    if(role==2 && y>=52 && y<96){if(x>=1104 && x<1148)return -1;if(x>=1208 && x<1252)return 1;}
    if(role==3 && y>=220 && y<264){if(x>=574 && x<634)return -1;if(x>=704 && x<764)return 1;}
    return 0;
}
static inline void palico_keys527(unsigned type,uint32_t *back,uint32_t *on){
    static const uint32_t keys[][2]={{0,0},{0x10,0x40},{0x80,0x20},{0x80,0x20},
        {0x100,0x200},{0x100,0x200},{0x80000,0x20000},{0x80000,0x20000},{0x80080,0x20020},
        {0x100,0x200},{0x100,0x200},{0x10,0x40}};
    if(type<sizeof(keys)/sizeof(keys[0])){*back=keys[type][0];*on=keys[type][1];}
}
