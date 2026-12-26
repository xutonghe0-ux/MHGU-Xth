// Camera and optional HUD capture interface.
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint64_t seq;              // capture number (1, 2, ...): one per call of the main camera's projection
    uint64_t present;          // g_present_count when it was captured
    float view[16], proj[16];  // the game's matrices, row-vector (clip = world * view * proj); proj without the jitter
    float jitter[2];           // the jitter put into this capture's projection: picture shift in render pixels, x right,
                               // y down (0, 0: none)
    float gpu8, gpu9;          // the projection's m[8], m[9] as written (jitter in): found again in the GPU's data
    float near, far, fovy;     // clip planes (world units), vertical field of view (radians)
    uint32_t cam;              // the camera object (guest address)
} CamRecord;

// Aiming/event-camera hooks. Optional legacy HUD capture queries return no data.
void camjit_init(void);
bool camjit_latest(CamRecord *out);
bool camjit_get(uint64_t seq,CamRecord *out);
int camjit_menu_cameras(float (*m05)[2],int max);
void camjit_menu_viewport(int i,float w,float h);
