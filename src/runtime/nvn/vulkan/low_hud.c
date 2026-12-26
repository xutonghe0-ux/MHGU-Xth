#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include "low_hud.h"
#include "../../camera_jitter.h"
#include "../../kernel.h"
bool g_low_hud_on;

static uint32_t rw, rh, ow, oh;  // render size, output size
// ================================================================== stand-ins (the output-size images)
typedef struct {
    NvnTexture fake;   // an NvnTexture of its own: exec.c and textures.c use it as any other render target
    uint32_t fmt, w, h;  // what it stands in for: NVN format, size
} Stand;
static Stand st_h, st_p, st_d;  // the full-screen image H, the window texture P, the depth target

static TexBackend *stand_image(NvnTexture *of, uint32_t w, uint32_t h, bool storage) {
    TexBackend *src = of->backend;
    bool depth = src->aspect & (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT);
    VkImageUsageFlags usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                              (depth ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT) |
                              (storage ? VK_IMAGE_USAGE_STORAGE_BIT : 0);
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .flags = depth ? 0 : VK_IMAGE_CREATE_MUTABLE_FORMAT_BIT,
                            .imageType = VK_IMAGE_TYPE_2D, .format = src->format, .extent = {w, h, 1}, .mipLevels = 1,
                            .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
                            .usage = usage, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    TexBackend *b = calloc(1, sizeof *b);
    if (vmaCreateImage(g_vk.vma, &ci, &ai, &b->image, &b->mem, NULL) != VK_SUCCESS) {
        LOG("[low_hud] could not create a %ux%u image (format %d)\n", w, h, src->format);
        free(b);
        return NULL;
    }
    b->format = src->format;
    b->base_type = VK_IMAGE_VIEW_TYPE_2D;
    b->width = w, b->height = h, b->depth = b->layers = b->levels = b->samples = 1;
    b->aspect = src->aspect;
    b->gpu_owned = true;
    VkCommandBuffer cb = vk_upload_cmd();
    vk_image_init_layout(cb, b->image, b->aspect);
    VkImageSubresourceRange rg = {b->aspect, 0, 1, 0, 1};
    if (depth) {
        VkClearDepthStencilValue far = {1.0f, 0};
        vkCmdClearDepthStencilImage(cb, b->image, VK_IMAGE_LAYOUT_GENERAL, &far, 1, &rg);
    } else {
        VkClearColorValue zero = {{0, 0, 0, 0}};
        vkCmdClearColorImage(cb, b->image, VK_IMAGE_LAYOUT_GENERAL, &zero, 1, &rg);
    }
    vk_full_barrier(cb);
    return b;
}

// The stand-in of `of` at w x h (made, or remade when `of` is another kind of texture than before).
static NvnTexture *stand(Stand *s, NvnTexture *of, uint32_t w, uint32_t h, bool storage) {
    if (!of->backend) return NULL;
    if (s->fake.backend && s->fmt == of->format && s->w == of->width && s->h == of->height) return &s->fake;
    if (s->fake.backend) {
        TexBackend *old = s->fake.backend;
        vk_views_forget(old);
        vk_defer_image(old->image, old->mem);
        free(old);
        s->fake.backend = NULL;
    }
    TexBackend *b = stand_image(of, w, h, storage);
    if (!b) return NULL;
    s->fake = *of;
    s->fake.width = w, s->fake.height = h, s->fake.depth = 1, s->fake.levels = 1;
    s->fake.addr = 0;  // (no guest memory: never uploaded)
    s->fake.pool = NULL;
    s->fake.backend = b;
    snprintf(s->fake.label, sizeof s->fake.label, "low_hud stand-in");
    s->fmt = of->format, s->w = of->width, s->h = of->height;
    LOG("[low_hud] %ux%u stand-in for the %ux%u %s (format %d)\n", w, h, of->width, of->height,
        s == &st_h ? "full-screen image" : s == &st_p ? "window texture" : "depth target", b->format);
    return &s->fake;
}

static NvnTexture *g_h;                        // the full-screen image (learnt at the presents)
static NvnTexture *last_target, *last_src;     // the frame's last draw: its target, the first texture it sampled
static bool frame_open, redirect;
static uint32_t h_draws;                       // draws into H so far (post passes)
static struct { NvnTexture *t; uint32_t n; } depths[4];
// (menus, see the top) the frame's first 2D draw into H was seen, with menu_2d_scene depth-writing draws into D before
// it; menu_models: depth-writing draws into H with the main camera since, menu_cams: with a menu camera since;
// menu_models_late / menu_cams_late: the last frame's, when the HUD waits for them
static bool menu_2d;
static uint32_t menu_2d_scene, menu_models, menu_models_late, menu_cams, menu_cams_late;
static bool is_rt(NvnTexture *t) { return t && t->backend && ((TexBackend *)t->backend)->gpu_owned; }

static bool presented_texture(NvnTexture *t) { return t && t->backend && ((TexBackend *)t->backend)->presented; }
static NvnTexture *scene_depth(uint32_t *draws) {
    int best = -1;
    for (int i = 0; i < 4; i++) if (depths[i].t && (best < 0 || depths[i].n > depths[best].n)) best = i;
    *draws = best >= 0 ? depths[best].n : 0;
    return best >= 0 ? depths[best].t : NULL;
}

// The camera capture of this frame (see the top).
static bool main_camera_draw(const HdrDraw *d) {
    CamRecord latest;
    if (!camjit_latest(&latest)) return false;
    uint32_t k8[8], k9[8];
    int nk = 0;
    for (uint64_t s = latest.seq; s > 0 && s + 8 > latest.seq && nk < 8; s--) {
        CamRecord c;
        if (camjit_get(s, &c)) memcpy(&k8[nk], &c.gpu8, 4), memcpy(&k9[nk++], &c.gpu9, 4);
    }
    for (int u = 0; u < d->nvubuf; u++) {
        uint64_t a = d->vubuf[2 * u], n = d->vubuf[2 * u + 1];
        if (!a || n < 32 || a >= GUEST_SPACE || n > GUEST_SPACE - a) continue;
        if (n > 0x4000) n = 0x4000;
        const uint32_t *w = G2H((uint32_t)a);
        uint64_t nw = n / 4;
        for (uint64_t i = 0; i < nw; i++)
            for (int k = 0; k < nk; k++)
                if (w[i] == k8[k] && ((i + 1 < nw && w[i + 1] == k9[k]) || (i + 4 < nw && w[i + 4] == k9[k]))) return true;
    }
    return false;
}

// A draw with a menu camera (camjit_menu_cameras): its vertex uniform buffers hold that camera's projection (m[0], and
// m[5] five words on, in either layout); its viewport goes to the camera's jitter. false: none.
static bool menu_camera_draw(const HdrDraw *d) {
    float m05[4][2];
    int n = camjit_menu_cameras(m05, 4);
    uint32_t k0[4], k5[4];
    int idx[4], nk = 0;
    for (int i = 0; i < n; i++)
        if (m05[i][0] != 0) memcpy(&k0[nk], &m05[i][0], 4), memcpy(&k5[nk], &m05[i][1], 4), idx[nk++] = i;
    if (!nk || d->vp_w <= 0 || d->vp_h <= 0) return false;
    for (int u = 0; u < d->nvubuf; u++) {
        uint64_t a = d->vubuf[2 * u], sz = d->vubuf[2 * u + 1];
        if (!a || sz < 32 || a >= GUEST_SPACE || sz > GUEST_SPACE - a) continue;
        if (sz > 0x4000) sz = 0x4000;
        const uint32_t *w = G2H((uint32_t)a);
        uint64_t nw = sz / 4;
        for (uint64_t i = 0; i + 5 < nw; i++)
            for (int k = 0; k < nk; k++)
                if (w[i] == k0[k] && w[i + 5] == k5[k]) {
                    camjit_menu_viewport(idx[k], d->vp_w, d->vp_h);
                    return true;
                }
    }
    return false;
}

static void frame_begin(void) {
    frame_open = true;
    menu_models_late = menu_2d && menu_2d_scene < 16 ? menu_models : 0;
    menu_cams_late = menu_cams;
    menu_2d = false, menu_2d_scene = menu_models = menu_cams = 0;
    h_draws = 0;
    memset(depths, 0, sizeof depths);
}
static void scale_to_stand(NvnTexture *h, NvnTexture *hs) {
    TexBackend *s = vk_tex(h, true), *d = hs->backend;
    VkCommandBuffer cb = vk_cmd();
    vk_full_barrier(cb);
    VkImageBlit r = {.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .srcOffsets = {{0, 0, 0}, {(int32_t)s->width, (int32_t)s->height, 1}},
                     .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .dstOffsets = {{0, 0, 0}, {(int32_t)d->width, (int32_t)d->height, 1}}};
    vkCmdBlitImage(cb, s->image, VK_IMAGE_LAYOUT_GENERAL, d->image, VK_IMAGE_LAYOUT_GENERAL, 1, &r, VK_FILTER_LINEAR);
    vk_full_barrier(cb);
}
static void hud_start(const char *why) {
    vk_end_pass();
    NvnTexture *hs = stand(&st_h, g_h, ow, oh, false);
    if (!hs) return;
    redirect = true;
    scale_to_stand(g_h, hs);
    if (st_d.fake.backend) {  // the HUD's depth target starts empty (the game clears its own when it needs one)
        TexBackend *b = st_d.fake.backend;
        VkClearDepthStencilValue far = {1.0f, 0};
        VkImageSubresourceRange rg = {b->aspect, 0, 1, 0, 1};
        vkCmdClearDepthStencilImage(vk_cmd(), b->image, VK_IMAGE_LAYOUT_GENERAL, &far, 1, &rg);
        vk_full_barrier(vk_cmd());
    }
}

void vk_low_hud_draw(const HdrDraw *d) {
    if (!frame_open) frame_begin();
    last_target = d->color0;
    last_src = d->ntex ? d->tex[0] : NULL;
    if (d->depth && d->depth_write && d->depth->width == rw && d->depth->height == rh) {
        int i = 0;
        while (i < 4 && depths[i].t && depths[i].t != d->depth) i++;
        if (i < 4) depths[i].t = d->depth, depths[i].n++;
    }
    if (menu_2d && d->color0 == g_h && d->depth && d->depth_write && d->depth->width == rw && d->depth->height == rh) {
        if (main_camera_draw(d)) menu_models++;  // (menus, see the top)
        else if (menu_camera_draw(d)) menu_cams++;
    }
    if (redirect || !g_h || !d->color0) return;
    if (d->color0 == g_h) {
        bool post = d->count <= 6;
        bool reads_rt = false;
        for (int i = 0; i < d->ntex; i++) reads_rt |= d->tex[i] != g_h && is_rt(d->tex[i]);
        if (post && reads_rt) { h_draws++; return; }
        if (!menu_2d) menu_2d = true, scene_depth(&menu_2d_scene);
        bool late = menu_models_late || menu_cams_late;  // (menus: their models first)
        if (late && (menu_models < menu_models_late || menu_cams < menu_cams_late || d->depth_write)) return;
        hud_start(late ? "after the menu's 3D models" : "first HUD draw");
        return;
    }
    if (presented_texture(d->color0)) {
        bool reads_h = false;
        for (int i = 0; i < d->ntex; i++) reads_h |= d->tex[i] == g_h;
        if (reads_h) hud_start("final draw (no HUD)");
    }
}

NvnTexture *vk_low_hud_map(NvnTexture *t, bool depth) {
    if (!redirect || !t) return t;
    if (t == g_h) return &st_h.fake;
    if (depth) {
        if (t->backend && t->width == rw && t->height == rh) {
            NvnTexture *s = stand(&st_d, t, ow, oh, false);
            return s ? s : t;
        }
        return t;
    }
    if (presented_texture(t) && t->width == rw && t->height == rh) {
        NvnTexture *s = stand(&st_p, t, ow, oh, false);
        return s ? s : t;
    }
    return t;
}

bool vk_low_hud_input(NvnTexture *t) { return g_low_hud_on && t == g_h; }

NvnTexture *vk_low_hud_present(NvnTexture *t) {
    NvnTexture *show = t;
    if (redirect) {
        if (t == g_h) show = &st_h.fake;
        else if (st_p.fake.backend && presented_texture(t) && t->width == rw && t->height == rh) show = &st_p.fake;
    }
    // learn H: what the frame's last draw (the one into the presented texture) sampled
    if (last_target == t && last_src && last_src != t && last_src->width == rw && last_src->height == rh && last_src->backend &&
        !(((TexBackend *)last_src->backend)->aspect & VK_IMAGE_ASPECT_DEPTH_BIT)) {
        if (g_h != last_src) LOG("[low_hud] full-screen image: %p %ux%u (nvn format %#x)\n", (void *)last_src, last_src->width,
                                 last_src->height, last_src->format);
        g_h = last_src;
    }
    frame_open = false;
    redirect = false;
    last_target = last_src = NULL;
    return show;
}

void vk_low_hud_init(void) {
    if (!g_low_end_output[0] || !g_config.low_end) return;
    rw = g_render_size[0], rh = g_render_size[1], ow = g_low_end_output[0], oh = g_low_end_output[1];
        g_low_hud_on = true;
        LOG("[lowend] the 3D picture at %ux%u, scaled to %ux%u under the HUD\n", rw, rh, ow, oh);
}
