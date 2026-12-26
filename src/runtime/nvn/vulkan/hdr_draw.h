#pragma once
#include "shaders.h"
#include "vk.h"

// A draw as the game recorded it, before its render pass begins (exec.c draw()).
typedef struct {
    NvnTexture *color0, *depth;  // its render targets (colour target 0, depth / stencil)
    NvnTexture *tex[16];         // the textures its fragment stage samples
    int ntex;
    uint32_t count;              // vertices (or indices)
    bool depth_write;            // it writes depth
    const uint64_t *vubuf;       // its vertex stage's uniform buffers: (guest address, size) pairs
    int nvubuf;
    float vp_w, vp_h;            // its viewport's size (the game's pixels: the render size's)
} HdrDraw;
