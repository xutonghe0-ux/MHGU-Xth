#pragma once
#include "hdr_draw.h"
extern bool g_low_hud_on;
void vk_low_hud_init(void);
void vk_low_hud_draw(const HdrDraw *);
NvnTexture *vk_low_hud_map(NvnTexture *, bool);
bool vk_low_hud_input(NvnTexture *);
NvnTexture *vk_low_hud_present(NvnTexture *);
