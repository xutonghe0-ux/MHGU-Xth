// Vulkan instance, device, swapchain and presentation (on the game window from runtime/ui.c).
//   MHGU_VK_VALIDATION=1   Khronos validation layer (MSYS2 package vulkan-validation-layers)
//   MHGU_GPU=<index>       which Vulkan device (default: the first discrete GPU)
//   MHGU_VSYNC=0|1         0: no vsync (tearing possible, lowest latency), 1: classic vsync (FIFO). Default: the
//                          settings' VSync - On: mailbox (no tearing; the game paces itself), FIFO where there is
//                          none (the R9's driver), Off: immediate. MHGU_VK_PRESENT=fifo|mailbox|immediate picks the present mode directly.
//   MHGU_SHOT_AT=<frame>[,<frame>...]   save the window image at those presented frames as shots/frame_N.png
//   MHGU_FPS=1             frames per second in the log every 2 s
//   MHGU_NO_BC=1           act as if the GPU had no BC textures, as phone GPUs (they are decoded on the CPU then)
//   MHGU_VK11=1            take the path for Vulkan 1.1 devices on any device (no Vulkan 1.2 structures), to test it on a PC
//   MHGU_NO_LOADING_SCREEN=1   no loading indicator before the game's first frame (a black window, as before)
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <errno.h>
#include <time.h>

#include "../../engine_module.h"
#include "../../overlay.h"
#include "../../platform.h"
#include "low_hud.h"
#ifdef MHGU_DUAL_SCREEN
#include "bottom_hud.h"
#include "second_display.h"
#endif
#include "hdr.h"
#include "vk.h"
#include "present_queue648.h"
#include "../../touch.h"
void vk_wait_site(int site);  // (exec.c: the next GPU wait's site, for MHGU_VK_STATS)

VkG g_vk;

static struct {uint64_t since,frames,acquire,queue,lsfg,worker;} latency647;

static VkQueue present_vk_queue648;
static XthPresentQueue648 present_jobs648;
static VkResult present_call648(void *context,const XthPresentJob648 *job) {
    (void)context;
    VkPresentInfoKHR info={.sType=VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,.waitSemaphoreCount=1,.pWaitSemaphores=&job->wait,
        .swapchainCount=1,.pSwapchains=&job->swapchain,.pImageIndices=&job->image};
#ifdef VK_GOOGLE_display_timing
    VkPresentTimeGOOGLE time={.presentID=job->present_id,.desiredPresentTime=job->desired_ns};
    VkPresentTimesInfoGOOGLE times={.sType=VK_STRUCTURE_TYPE_PRESENT_TIMES_INFO_GOOGLE,.swapchainCount=1,.pTimes=&time};
    if(job->timed)info.pNext=&times;
#endif
    return vkQueuePresentKHR(present_vk_queue648,&info);
}
// Only the renderer thread consumes counters or changes swapchain state.
static VkResult present_collect648(int drain) {
    XthPresentResult648 r=xth_present_take648(&present_jobs648,drain);
    latency647.worker+=r.worker_ns;
    for(uint64_t i=0;i<r.real;i++)vk_count_interpolation_present(false);
    for(uint64_t i=0;i<r.generated;i++)vk_count_interpolation_present(true);
    if(r.error)LOG("[Xth] present worker result %d\n",r.error);
    return r.error;
}

static char cache_root642[240] = "cache";
const char *vk_cache_path642(const char *leaf) {
    static _Thread_local char paths[8][512];
    static _Thread_local unsigned next;
    char *out = paths[(next++) & 7];
    snprintf(out, 512, "%s/%s", cache_root642, leaf);
    return out;
}
static void cache_branch642(void) {
    char uuid[VK_UUID_SIZE * 2 + 1];
    for (unsigned i = 0; i < VK_UUID_SIZE; i++) snprintf(uuid + i * 2, 3, "%02x", g_vk.props.pipelineCacheUUID[i]);
    snprintf(cache_root642, sizeof cache_root642, "cache/gpu-%08x-%08x-%08x-%s",
        g_vk.props.vendorID, g_vk.props.deviceID, g_vk.props.driverVersion, uuid);
    mkdir("cache", 0755); mkdir(cache_root642, 0755);
    mkdir(vk_cache_path642("spirv"), 0755);
    LOG("[Xth] GPU cache branch %s\n", cache_root642);
}

static VkDebugUtilsMessengerEXT messenger;
// Windows: the swapchain says it never wants exclusive full screen (VK_EXT_full_screen_exclusive). Otherwise NVIDIA's
// driver takes a borderless window covering the screen into exclusive mode, and alt-tab or F11 then blacks out the
// monitor until its "Vulkan/OpenGL present method" is set to "Prefer layered on DXGI Swapchain" (issue #100).
// VkSurfaceFullScreenExclusiveInfoEXT and its enum live in vulkan_win32.h, which needs windows.h: the same layout here.
typedef struct {
    VkStructureType sType;
    void *pNext;
    int32_t fullScreenExclusive;  // VkFullScreenExclusiveEXT
} FullScreenExclusiveInfo;
enum { FULL_SCREEN_EXCLUSIVE_DISALLOWED = 2 };  // VK_FULL_SCREEN_EXCLUSIVE_DISALLOWED_EXT
static bool surface_caps2, no_exclusive;  // VK_KHR_get_surface_capabilities2 (instance), VK_EXT_full_screen_exclusive
// HDR ([HDR] HDR, hdr.c): VK_EXT_swapchain_colorspace (instance; without it no surface lists HDR formats) and
// VK_EXT_hdr_metadata (device; the display is told the peak brightness)
static bool colorspace_ext;
static PFN_vkSetHdrMetadataEXT set_hdr_metadata;
#ifdef VK_GOOGLE_display_timing
static PFN_vkGetRefreshCycleDurationGOOGLE get_refresh_cycle_duration;
static PFN_vkGetPastPresentationTimingGOOGLE get_past_presentation_timing;
#endif

static pthread_mutex_t g_vk_mutex = PTHREAD_MUTEX_INITIALIZER;
static volatile bool g_vk_owner;  // who holds it: exit() may run inside a submission, from the guest's own code
static volatile bool exiting;     // exit() has begun: the driver's own teardown may be one step away
static pthread_t vk_exit_thread;  // the thread running exit(): it may still enter here (the atexit handler drains)

bool vk_exiting(void) { return exiting; }

void vk_lock(void) {
    pthread_mutex_lock(&g_vk_mutex);
    if (exiting && pthread_self() != vk_exit_thread) {  // a late guest thread: park it away from the driver
        pthread_mutex_unlock(&g_vk_mutex);
        for (;;) sleep(3600);  // (not pause(): mingw-w64 has no pause, sleep is in both unistd.h)
    }
    if (g_vk_owner != pthread_self()) g_vk_owner = pthread_self();  // (re-entry by the holder: leave it recorded)
}

void vk_unlock(void) { pthread_mutex_unlock(&g_vk_mutex); }

// ================================================================== instance / device
static VKAPI_ATTR VkBool32 VKAPI_CALL debug_cb(VkDebugUtilsMessageSeverityFlagBitsEXT sev, VkDebugUtilsMessageTypeFlagsEXT type,
                                               const VkDebugUtilsMessengerCallbackDataEXT *d, void *user) {
    (void)type, (void)user;
    static int n;
    if (sev >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT && n++ < 500) LOG("[vk] %s\n", d->pMessage);
    return VK_FALSE;
}

// Overwolf's implicit Vulkan layers hook vkCreateDevice and crash the process on startup, so switch them off for
// this process (the loader reads these when the instance is created). MHGU_KEEP_VK_OVERLAYS=1 leaves them alone.
static void disable_overwolf_layers(void) {
    if (getenv("MHGU_KEEP_VK_OVERLAYS")) return;
    static const char *const vars[] = {"DISABLE_VULKAN_OW_OVERLAY_LAYER", "DISABLE_VULKAN_OW_OBS_CAPTURE"};
    for (size_t i = 0; i < sizeof vars / sizeof *vars; i++)
        if (!getenv(vars[i])) SDL_setenv_unsafe(vars[i], "1", 0);
}

static uint32_t instance_api;  // the Vulkan version asked of the instance
extern bool maxwell_no_int64;   // (nvn/maxwell/translate.c)

static uint32_t msaa_floor(uint32_t s);
#ifdef __ANDROID__
PFN_vkGetInstanceProcAddr gpu_driver_loader(void);  // (platform/android_gpu.c)
#include <android/native_window.h>
bool gpu_driver_surface(SDL_Window *win, void *target, VkInstance inst, VkSurfaceKHR *out);
void gpu_driver_good(void);
void gpu_driver_check(void);  // (the device made: the player's driver is the one running, or it is given up)
#define make_surface(target) gpu_driver_surface(ui_window(), target, g_vk.inst, &g_vk.surface)
#else
#define make_surface(target) SDL_Vulkan_CreateSurface(ui_window(), g_vk.inst, NULL, &g_vk.surface)
#endif

static void create_instance(void) {
#ifdef __ANDROID__
    PFN_vkGetInstanceProcAddr loader = gpu_driver_loader();
    if (!loader) FATAL("no vkGetInstanceProcAddr: is there a Vulkan driver?\n");
    volkInitializeCustom(loader);
#endif
    disable_overwolf_layers();
    Uint32 n_sdl = 0;
    const char *const *sdl_ext = SDL_Vulkan_GetInstanceExtensions(&n_sdl);
    if (!sdl_ext) FATAL("SDL_Vulkan_GetInstanceExtensions: %s (is the window a Vulkan window?)\n", SDL_GetError());
    const char *ext[24];
    uint32_t n_ext = 0;
    for (Uint32 i = 0; i < n_sdl && n_ext < 13; i++) ext[n_ext++] = sdl_ext[i];
    uint32_t ni = 0;  // VK_EXT_full_screen_exclusive (create_device) needs this one
    vkEnumerateInstanceExtensionProperties(NULL, &ni, NULL);
    VkExtensionProperties *ip = calloc(ni ? ni : 1, sizeof *ip);
    vkEnumerateInstanceExtensionProperties(NULL, &ni, ip);
    for (uint32_t i = 0; i < ni; i++) {
        if (!strcmp(ip[i].extensionName, VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME)) surface_caps2 = true;
        else if (!strcmp(ip[i].extensionName, VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME)) colorspace_ext = true;
    }
    free(ip);
    if (surface_caps2) ext[n_ext++] = VK_KHR_GET_SURFACE_CAPABILITIES_2_EXTENSION_NAME;
    if (colorspace_ext) ext[n_ext++] = VK_EXT_SWAPCHAIN_COLOR_SPACE_EXTENSION_NAME;  // (HDR window images)
    bool validate = getenv("MHGU_VK_VALIDATION") != NULL;
    if (validate) ext[n_ext++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
    const char *layers[] = {"VK_LAYER_KHRONOS_validation"};
    // MHGU_VK11=1: work as Vulkan 1.1 on a newer driver (tests what a 1.1 driver gets)
    uint32_t loader_api = VK_API_VERSION_1_0;
    PFN_vkEnumerateInstanceVersion enumerate_version =
        (PFN_vkEnumerateInstanceVersion)vkGetInstanceProcAddr(VK_NULL_HANDLE, "vkEnumerateInstanceVersion");
    if (enumerate_version && enumerate_version(&loader_api) != VK_SUCCESS)
        loader_api = VK_API_VERSION_1_0;
    instance_api = getenv("MHGU_VK11") ? VK_API_VERSION_1_1 :
                   loader_api >= VK_API_VERSION_1_3 ? VK_API_VERSION_1_3 :
                   loader_api >= VK_API_VERSION_1_2 ? VK_API_VERSION_1_2 : VK_API_VERSION_1_1;
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "MHGURecomp",
                             .pEngineName = "MHGURecomp", .apiVersion = instance_api};
    VkInstanceCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app,
                               .enabledExtensionCount = n_ext, .ppEnabledExtensionNames = ext,
                               .enabledLayerCount = validate ? 1 : 0, .ppEnabledLayerNames = layers};
    VkResult r = vkCreateInstance(&ci, NULL, &g_vk.inst);
    if (r != VK_SUCCESS && validate) {
        LOG("[vk] validation layer unavailable (%d); continuing without\n", r);
        ci.enabledLayerCount = 0;
        ci.enabledExtensionCount--;
        validate = false;
        r = vkCreateInstance(&ci, NULL, &g_vk.inst);
    }
    if (r == VK_ERROR_INCOMPATIBLE_DRIVER && instance_api == VK_API_VERSION_1_3) {
        LOG("[vk] Vulkan 1.3 instance rejected; retrying 1.2\n");
        app.apiVersion = instance_api = VK_API_VERSION_1_2;
        r = vkCreateInstance(&ci, NULL, &g_vk.inst);
    }
    if (r != VK_SUCCESS) {
        rt_blame(EXIT_CANT_START);
        FATAL("vkCreateInstance: %d (is a Vulkan 1.1 driver installed?)\n", r);
    }
#ifdef __ANDROID__
    volkLoadInstance(g_vk.inst);  // (through the instance, as the library's own exports go; the device's are not bypassed)
#endif
    if (validate) {
        PFN_vkCreateDebugUtilsMessengerEXT f =
            (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(g_vk.inst, "vkCreateDebugUtilsMessengerEXT");
        VkDebugUtilsMessengerCreateInfoEXT mi = {
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
            .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
            .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT,
            .pfnUserCallback = debug_cb};
        if (f) f(g_vk.inst, &mi, NULL, &messenger);
    }
}

static bool has_ext(VkExtensionProperties *e, uint32_t n, const char *name) {
    for (uint32_t i = 0; i < n; i++) if (!strcmp(e[i].extensionName, name)) return true;
    return false;
}

// Discrete GPU first (MHGU_GPU=<index> picks one); needs Vulkan 1.1 and a queue that can draw, compute and present.
// A Vulkan 1.1 driver (older phones) has no timeline semaphores (exec.c: fences), gets SPIR-V 1.3 (shaders.c) and no LowEnd.
static void pick_device(void) {
    uint32_t n = 0;
    vkEnumeratePhysicalDevices(g_vk.inst, &n, NULL);
    if (!n) {
        rt_blame(EXIT_CANT_START);
        FATAL("no Vulkan device\n");
    }
    VkPhysicalDevice *pd = calloc(n, sizeof *pd);
    vkEnumeratePhysicalDevices(g_vk.inst, &n, pd);
    int want = getenv("MHGU_GPU") ? atoi(getenv("MHGU_GPU")) : -1, best = -1, best_score = -1;
    for (uint32_t i = 0; i < n; i++) {
        VkPhysicalDeviceProperties p;
        vkGetPhysicalDeviceProperties(pd[i], &p);
        LOG("[vk] gpu %u: %s (api %u.%u.%u)\n", i, p.deviceName, VK_API_VERSION_MAJOR(p.apiVersion),
            VK_API_VERSION_MINOR(p.apiVersion), VK_API_VERSION_PATCH(p.apiVersion));
        if (p.apiVersion < VK_API_VERSION_1_1) continue;
        int score = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 : p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1;
        if (p.apiVersion >= VK_API_VERSION_1_2) score += 10;
        if ((int)i == want) score = 100;
        if (score > best_score) { best_score = score; best = (int)i; }
    }
    if (best < 0) {
        rt_blame(EXIT_CANT_START);
        FATAL("no Vulkan 1.1 device\n");
    }
    g_vk.phys = pd[best];
    free(pd);
    vkGetPhysicalDeviceProperties(g_vk.phys, &g_vk.props);
    uint32_t api = g_vk.props.apiVersion < instance_api ? g_vk.props.apiVersion : instance_api;
    g_vk.api12 = api >= VK_API_VERSION_1_2;
    LOG("[vk] effective Vulkan %u.%u (instance %u.%u, device %u.%u)\n",
        VK_API_VERSION_MAJOR(api), VK_API_VERSION_MINOR(api),
        VK_API_VERSION_MAJOR(instance_api), VK_API_VERSION_MINOR(instance_api),
        VK_API_VERSION_MAJOR(g_vk.props.apiVersion), VK_API_VERSION_MINOR(g_vk.props.apiVersion));
    uint32_t nq = 0;
    vkGetPhysicalDeviceQueueFamilyProperties(g_vk.phys, &nq, NULL);
    VkQueueFamilyProperties *qp = calloc(nq, sizeof *qp);
    vkGetPhysicalDeviceQueueFamilyProperties(g_vk.phys, &nq, qp);
    g_vk.qfam = UINT32_MAX;
    for (uint32_t i = 0; i < nq; i++) {
        VkBool32 present = VK_FALSE;
        vkGetPhysicalDeviceSurfaceSupportKHR(g_vk.phys, i, g_vk.surface, &present);
        if ((qp[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && (qp[i].queueFlags & VK_QUEUE_COMPUTE_BIT) && present) { g_vk.qfam = i; break; }
    }
    free(qp);
    if (g_vk.qfam == UINT32_MAX) FATAL("no graphics+present queue\n");
    cache_branch642();
    LOG("[vk] using %s, driver %#x\n", g_vk.props.deviceName, g_vk.props.driverVersion);
}

static void create_device(void) {
    uint32_t ne = 0;
    vkEnumerateDeviceExtensionProperties(g_vk.phys, NULL, &ne, NULL);
    VkExtensionProperties *ep = calloc(ne, sizeof *ep);
    vkEnumerateDeviceExtensionProperties(g_vk.phys, NULL, &ne, ep);
    const char *ext[24];
    uint32_t n_ext = 0;
    ext[n_ext++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    bool mirror_ext = !g_vk.api12 && has_ext(ep, ne, VK_KHR_SAMPLER_MIRROR_CLAMP_TO_EDGE_EXTENSION_NAME);  // (in 1.2: a feature)
    if (mirror_ext) ext[n_ext++] = VK_KHR_SAMPLER_MIRROR_CLAMP_TO_EDGE_EXTENSION_NAME;
    g_vk.custom_border = has_ext(ep, ne, VK_EXT_CUSTOM_BORDER_COLOR_EXTENSION_NAME);
    if (g_vk.custom_border) ext[n_ext++] = VK_EXT_CUSTOM_BORDER_COLOR_EXTENSION_NAME;
    g_vk.divisor = has_ext(ep, ne, VK_EXT_VERTEX_ATTRIBUTE_DIVISOR_EXTENSION_NAME);
    if (g_vk.divisor) ext[n_ext++] = VK_EXT_VERTEX_ATTRIBUTE_DIVISOR_EXTENSION_NAME;
    g_vk.stencil_export = has_ext(ep, ne, VK_EXT_SHADER_STENCIL_EXPORT_EXTENSION_NAME);  // (MSAA stencil resolve)
    if (g_vk.stencil_export) ext[n_ext++] = VK_EXT_SHADER_STENCIL_EXPORT_EXTENSION_NAME;
    no_exclusive = surface_caps2 && has_ext(ep, ne, "VK_EXT_full_screen_exclusive") && !getenv("MHGU_VK_EXCLUSIVE");
    if (no_exclusive) ext[n_ext++] = "VK_EXT_full_screen_exclusive";
    // (only where DEPTH24_STENCIL8 is made as D32S8: textures.c; MHGU_VK_NO_BIAS_CONTROL=1 leaves it off)
#ifdef VK_EXT_depth_bias_control
    bool bias_ctl = vk_depth24_stencil8() == VK_FORMAT_D32_SFLOAT_S8_UINT &&
                    has_ext(ep, ne, VK_EXT_DEPTH_BIAS_CONTROL_EXTENSION_NAME) && !getenv("MHGU_VK_NO_BIAS_CONTROL");
    if (bias_ctl) {
        VkPhysicalDeviceDepthBiasControlFeaturesEXT bc = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_BIAS_CONTROL_FEATURES_EXT};
        VkPhysicalDeviceFeatures2 q = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &bc};
        vkGetPhysicalDeviceFeatures2(g_vk.phys, &q);
        bias_ctl = bc.depthBiasControl && bc.leastRepresentableValueForceUnormRepresentation;
    }
    if (bias_ctl) ext[n_ext++] = VK_EXT_DEPTH_BIAS_CONTROL_EXTENSION_NAME;
#endif
    bool hdr_meta = has_ext(ep, ne, VK_EXT_HDR_METADATA_EXTENSION_NAME);  // (HDR: hdr.c)
    if (hdr_meta) ext[n_ext++] = VK_EXT_HDR_METADATA_EXTENSION_NAME;
    bool display_timing = has_ext(ep, ne, VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME);
    if (display_timing) ext[n_ext++] = VK_GOOGLE_DISPLAY_TIMING_EXTENSION_NAME;
    bool robust_ext=has_ext(ep,ne,VK_EXT_ROBUSTNESS_2_EXTENSION_NAME);
    VkPhysicalDeviceRobustness2FeaturesEXT robust_have={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT};
    if(robust_ext) {
        VkPhysicalDeviceFeatures2 rq={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&robust_have};
        vkGetPhysicalDeviceFeatures2(g_vk.phys,&rq);
    }
    if(robust_ext && robust_have.nullDescriptor) ext[n_ext++]=VK_EXT_ROBUSTNESS_2_EXTENSION_NAME;
    free(ep);
    // optional features: whatever the GPU has of what the backend can use
    VkPhysicalDeviceVertexAttributeDivisorFeaturesEXT div_have = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES_EXT};
    VkPhysicalDeviceCustomBorderColorFeaturesEXT cbc_have = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT,
                                                             .pNext = g_vk.divisor ? &div_have : NULL};
    void *ext_have = g_vk.custom_border ? (void *)&cbc_have : g_vk.divisor ? (void *)&div_have : NULL;
    VkPhysicalDeviceVulkan12Features f12_have = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, .pNext = ext_have};
    VkPhysicalDeviceVulkan11Features f11_have = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES, .pNext = &f12_have};
    // (these two structures belong to Vulkan 1.2: a 1.1 driver gets neither, here or below)
    VkPhysicalDeviceFeatures2 have = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
                                      .pNext = g_vk.api12 ? (void *)&f11_have : ext_have};
    vkGetPhysicalDeviceFeatures2(g_vk.phys, &have);
    g_vk.shader_fp16 = g_vk.api12 && f12_have.shaderFloat16;
    g_vk.has_timeline = g_vk.api12 && f12_have.timelineSemaphore;
    g_vk.mirror_clamp = g_vk.api12 ? f12_have.samplerMirrorClampToEdge : mirror_ext;
#ifdef __ANDROID__
    if (g_vk.api12) {
        VkPhysicalDeviceDriverProperties driver = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES
        };
        VkPhysicalDeviceProperties2 properties = {
            .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
            .pNext = &driver
        };
        vkGetPhysicalDeviceProperties2(g_vk.phys, &properties);
        g_vk.no_poll = driver.driverID == VK_DRIVER_ID_MESA_TURNIP;
    }
#endif
    if (getenv("MHGU_VK_NO_POLL")) g_vk.no_poll = atoi(getenv("MHGU_VK_NO_POLL")) != 0;
    // RADV (Mesa's AMD driver: the Steam Deck): the draws of a depth-only pass (shadow cascades, depth pre-pass) overlap
    // where the polygon offset changes between them, and a shadow cascade at a time came out wrong: terrain and its
    // decals flickering black (Deserted Island area 6, exec.c draw). MHGU_VK_BIAS_SYNC=1 / 0 turns it on / off anywhere.
    if (g_vk.api12) {
        VkPhysicalDeviceDriverProperties drv = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES};
        VkPhysicalDeviceProperties2 drv_p2 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &drv};
        vkGetPhysicalDeviceProperties2(g_vk.phys, &drv_p2);
        g_vk.bias_sync = drv.driverID == VK_DRIVER_ID_MESA_RADV;
    }
    if (getenv("MHGU_VK_BIAS_SYNC")) g_vk.bias_sync = atoi(getenv("MHGU_VK_BIAS_SYNC")) != 0;
    if (g_vk.bias_sync) LOG("[vk] depth-only passes: a barrier where the polygon offset changes (RADV)\n");
    if (g_vk.no_poll) {
        g_vk.has_timeline = false;
        LOG("[vk] no completion checks: using the fence worker thread\n");
    }
    maxwell_no_int64 = !have.features.shaderInt64 || getenv("MHGU_VK_NO_INT64");  // (the env: tests)
    if (!g_vk.has_timeline) {
        VkPhysicalDeviceSubgroupProperties sg = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES};
        VkPhysicalDeviceProperties2 p2 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, .pNext = &sg};
        vkGetPhysicalDeviceProperties2(g_vk.phys, &p2);
        LOG("[vk] Vulkan 1.1 path: fences for the submissions, SPIR-V 1.3, mirror clamp %d, shaderInt64 %d, subgroups: size %u, "
            "stages 0x%x, operations 0x%x\n", g_vk.mirror_clamp, have.features.shaderInt64, sg.subgroupSize, sg.supportedStages,
            sg.supportedOperations);
    }
    g_vk.divisor = g_vk.divisor && div_have.vertexAttributeInstanceRateDivisor;
    g_vk.custom_border = g_vk.custom_border && cbc_have.customBorderColors && cbc_have.customBorderColorWithoutFormat;

    VkPhysicalDeviceVertexAttributeDivisorFeaturesEXT div = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VERTEX_ATTRIBUTE_DIVISOR_FEATURES_EXT, .vertexAttributeInstanceRateDivisor = VK_TRUE};
    VkPhysicalDeviceCustomBorderColorFeaturesEXT cbc = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_CUSTOM_BORDER_COLOR_FEATURES_EXT, .customBorderColors = VK_TRUE,
        .customBorderColorWithoutFormat = VK_TRUE, .pNext = g_vk.divisor ? &div : NULL};
    VkPhysicalDeviceVulkan12Features f12 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
                                            .timelineSemaphore = g_vk.has_timeline, .shaderInt8 = f12_have.shaderInt8,
                                            .shaderFloat16 = g_vk.shader_fp16,
                                            .samplerMirrorClampToEdge = f12_have.samplerMirrorClampToEdge,
                                            .uniformAndStorageBuffer8BitAccess = f12_have.uniformAndStorageBuffer8BitAccess,
                                            .storageBuffer8BitAccess = f12_have.storageBuffer8BitAccess,
                                            .scalarBlockLayout = f12_have.scalarBlockLayout,
                                            .pNext = g_vk.custom_border ? (void *)&cbc : g_vk.divisor ? (void *)&div : NULL};
    VkPhysicalDeviceVulkan11Features f11 = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES,
                                            .storageBuffer16BitAccess = f11_have.storageBuffer16BitAccess, .pNext = &f12};
    VkPhysicalDeviceFeatures2 f = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,
                                   .pNext = g_vk.api12 ? (void *)&f11 : g_vk.custom_border ? (void *)&cbc : g_vk.divisor ? (void *)&div : NULL};
    VkPhysicalDeviceFeatures *b = &f.features, *h = &have.features;
    b->independentBlend = h->independentBlend;
    b->dualSrcBlend = h->dualSrcBlend;
    b->logicOp = h->logicOp;
    b->fillModeNonSolid = h->fillModeNonSolid;
    b->samplerAnisotropy = h->samplerAnisotropy;
    g_vk.max_aniso = h->samplerAnisotropy ? fmaxf(1, g_vk.props.limits.maxSamplerAnisotropy) : 1;
    b->textureCompressionBC = g_vk.bc = h->textureCompressionBC && !(getenv("MHGU_NO_BC") && atoi(getenv("MHGU_NO_BC")));
    b->textureCompressionASTC_LDR = h->textureCompressionASTC_LDR;
    b->shaderInt64 = !maxwell_no_int64;
    b->shaderStorageImageExtendedFormats = h->shaderStorageImageExtendedFormats;
    b->shaderStorageImageWriteWithoutFormat = h->shaderStorageImageWriteWithoutFormat;
    b->depthBiasClamp = h->depthBiasClamp;
    b->depthClamp = h->depthClamp;
    g_vk.depth_clamp = h->depthClamp;
    b->largePoints = h->largePoints;
    b->wideLines = h->wideLines;
    b->imageCubeArray = h->imageCubeArray;
    b->sampleRateShading = g_vk.sample_shading = h->sampleRateShading;
    b->fragmentStoresAndAtomics = h->fragmentStoresAndAtomics;
    b->vertexPipelineStoresAndAtomics = h->vertexPipelineStoresAndAtomics;
    b->robustBufferAccess = h->robustBufferAccess;  // guest shaders index cbufs freely: keep OOB reads harmless
    b->shaderClipDistance = h->shaderClipDistance;
    b->multiViewport = h->multiViewport;
    if (maxwell_no_int64) LOG("[vk] no shaderInt64: the shaders do their 64-bit math in 32 bits\n");
#ifdef VK_EXT_depth_bias_control
    VkPhysicalDeviceDepthBiasControlFeaturesEXT bias = {
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DEPTH_BIAS_CONTROL_FEATURES_EXT, .depthBiasControl = VK_TRUE,
        .leastRepresentableValueForceUnormRepresentation = VK_TRUE, .pNext = f.pNext};
    if (bias_ctl) f.pNext = &bias;
#endif
    g_vk.lsfg_caps=g_vk.props.limits.maxComputeWorkGroupInvocations>=1024 &&
        g_vk.props.limits.maxComputeWorkGroupSize[0]>=32 && g_vk.props.limits.maxComputeWorkGroupSize[1]>=32 && g_vk.shader_fp16 && h->shaderStorageImageExtendedFormats && h->shaderStorageImageWriteWithoutFormat && robust_ext && robust_have.nullDescriptor;
    const VkFormat ls_formats[]={VK_FORMAT_R8_UNORM,VK_FORMAT_R8G8B8A8_UNORM,VK_FORMAT_R16G16B16A16_SFLOAT};
    for(unsigned i=0;i<3;i++) {
        VkFormatProperties fp;vkGetPhysicalDeviceFormatProperties(g_vk.phys,ls_formats[i],&fp);
        VkFormatFeatureFlags required=VK_FORMAT_FEATURE_STORAGE_IMAGE_BIT|VK_FORMAT_FEATURE_SAMPLED_IMAGE_FILTER_LINEAR_BIT|VK_FORMAT_FEATURE_TRANSFER_DST_BIT;
        if((fp.optimalTilingFeatures&required)!=required)g_vk.lsfg_caps=false;
    }
    LOG("[Xth] LSFG capabilities ready=%d local_invocations=%u local_size=%ux%u fp16=%d extended_formats=%d storage_write=%d null_descriptor=%d\n",
        g_vk.lsfg_caps,g_vk.props.limits.maxComputeWorkGroupInvocations,g_vk.props.limits.maxComputeWorkGroupSize[0],
        g_vk.props.limits.maxComputeWorkGroupSize[1],g_vk.shader_fp16,h->shaderStorageImageExtendedFormats,
        h->shaderStorageImageWriteWithoutFormat,robust_ext && robust_have.nullDescriptor);
    VkPhysicalDeviceRobustness2FeaturesEXT robust_enable={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT,
        .pNext=f.pNext,.nullDescriptor=robust_ext && robust_have.nullDescriptor};
    if(robust_enable.nullDescriptor) f.pNext=&robust_enable;
    uint32_t queue_families648=0;vkGetPhysicalDeviceQueueFamilyProperties(g_vk.phys,&queue_families648,NULL);
    VkQueueFamilyProperties *queue_props648=calloc(queue_families648,sizeof *queue_props648);
    uint32_t queue_count648=1;
    if(queue_props648) {
        vkGetPhysicalDeviceQueueFamilyProperties(g_vk.phys,&queue_families648,queue_props648);
        if(g_vk.qfam<queue_families648 && queue_props648[g_vk.qfam].queueCount>=2)queue_count648=2;
        free(queue_props648);
    }
    float prio[2] = {1.0f,1.0f};
    VkDeviceQueueCreateInfo qi = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = g_vk.qfam,
                                  .queueCount = queue_count648, .pQueuePriorities = prio};
    VkDeviceCreateInfo di = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .pNext = &f, .queueCreateInfoCount = 1,
                             .pQueueCreateInfos = &qi, .enabledExtensionCount = n_ext, .ppEnabledExtensionNames = ext};
    VkResult device_result648=vkCreateDevice(g_vk.phys,&di,NULL,&g_vk.dev);
    if(device_result648!=VK_SUCCESS && queue_count648==2) {
        LOG("[Xth] second queue device creation failed %d, retrying single queue\n",device_result648);
        qi.queueCount=queue_count648=1;g_vk.dev=VK_NULL_HANDLE;
        device_result648=vkCreateDevice(g_vk.phys,&di,NULL,&g_vk.dev);
    }
    VK_CHECK(device_result648);
#ifdef VK_GOOGLE_display_timing
    if (display_timing) {
        get_refresh_cycle_duration = (PFN_vkGetRefreshCycleDurationGOOGLE)
            vkGetDeviceProcAddr(g_vk.dev, "vkGetRefreshCycleDurationGOOGLE");
        get_past_presentation_timing = (PFN_vkGetPastPresentationTimingGOOGLE)
            vkGetDeviceProcAddr(g_vk.dev, "vkGetPastPresentationTimingGOOGLE");
        g_vk.display_timing = config_live_vk_display_timing() && get_refresh_cycle_duration && get_past_presentation_timing;
        if (!g_vk.display_timing) LOG("[vk] display timing extension incomplete: using normal presentation\n");
    }
#else
    (void)display_timing;
#endif
#ifdef VK_EXT_depth_bias_control
    if (bias_ctl) g_vk.set_depth_bias2 = (PFN_vkCmdSetDepthBias2EXT)vkGetDeviceProcAddr(g_vk.dev, "vkCmdSetDepthBias2EXT");
#endif
    if (hdr_meta) set_hdr_metadata = (PFN_vkSetHdrMetadataEXT)vkGetDeviceProcAddr(g_vk.dev, "vkSetHdrMetadataEXT");
    LOG("[vk] polygon offsets on the D32S8 made for D24S8: %s\n",
        vk_depth24_stencil8() != VK_FORMAT_D32_SFLOAT_S8_UINT ? "not needed (D24S8)"
        : g_vk.set_depth_bias2                               ? "in D24 steps (VK_EXT_depth_bias_control)"
                                                             : "as given (no VK_EXT_depth_bias_control)");
#ifdef __ANDROID__
    gpu_driver_check();
    {   // (Vulkan 1.2's, and only by the device: the libvulkan of an older Android doesn't know them)
        PFN_vkWaitSemaphores wait = (PFN_vkWaitSemaphores)vkGetDeviceProcAddr(g_vk.dev, "vkWaitSemaphores");
        PFN_vkGetSemaphoreCounterValue value = (PFN_vkGetSemaphoreCounterValue)vkGetDeviceProcAddr(g_vk.dev, "vkGetSemaphoreCounterValue");
        if (!wait) wait = (PFN_vkWaitSemaphores)vkGetDeviceProcAddr(g_vk.dev, "vkWaitSemaphoresKHR");
        if (!value) value = (PFN_vkGetSemaphoreCounterValue)vkGetDeviceProcAddr(g_vk.dev, "vkGetSemaphoreCounterValueKHR");
        vkWaitSemaphores = wait, vkGetSemaphoreCounterValue = value;
    }
#endif
    vkGetDeviceQueue(g_vk.dev, g_vk.qfam, 0, &g_vk.queue);
    if(queue_count648>=2) {
        vkGetDeviceQueue(g_vk.dev,g_vk.qfam,1,&present_vk_queue648);
        if(present_vk_queue648!=g_vk.queue && present_vk_queue648!=VK_NULL_HANDLE)
            xth_present_start648(&present_jobs648,present_call648,NULL,plat_now_ns);
    }
    LOG("[Xth] presentation worker ready=%d family_queues_requested=%u bounded_pending=%d separate_queue=%d\n",
        present_jobs648.started,queue_count648,XTH_PRESENT_CAP648,present_vk_queue648!=VK_NULL_HANDLE && present_vk_queue648!=g_vk.queue);
    LOG("[vk] features: divisor %d, custom border %d, BC %d, ASTC %d, exclusive full screen off %d\n", g_vk.divisor,
        g_vk.custom_border, h->textureCompressionBC, h->textureCompressionASTC_LDR, no_exclusive);

    // MSAA (settings): as many samples as asked for that colour and depth attachments both support and shaders can
    // read from depth (its resolve is a shader: exec.c vk_ms_resolve)
    const VkPhysicalDeviceLimits *lim = &g_vk.props.limits;
    VkSampleCountFlags counts = lim->framebufferColorSampleCounts & lim->framebufferDepthSampleCounts &
                                lim->framebufferStencilSampleCounts & lim->sampledImageDepthSampleCounts;
    if (g_vk.stencil_export) counts &= lim->sampledImageStencilSampleCounts;
    g_vk.msaa = 1;
    g_vk.msaa_counts = counts & (VK_SAMPLE_COUNT_2_BIT | VK_SAMPLE_COUNT_4_BIT | VK_SAMPLE_COUNT_8_BIT);
    for (uint32_t s = (uint32_t)g_config.msaa; s > 1 && g_vk.msaa == 1; s >>= 1)
        if (g_vk.msaa_counts & s) g_vk.msaa = s;
    if (g_vk.msaa != (uint32_t)g_config.msaa) LOG("[vk] MSAA %dx not supported: %ux\n", g_config.msaa, g_vk.msaa);
    g_vk.msaa = msaa_floor(g_vk.msaa);

    VmaAllocatorCreateInfo ai = {.physicalDevice = g_vk.phys, .device = g_vk.dev, .instance = g_vk.inst,
                                 .vulkanApiVersion = g_vk.api12 ? VK_API_VERSION_1_2 : VK_API_VERSION_1_1};
    // PowerVR (BXM-8-256, Dimensity 7020 to 7300): games closed after 5 to 15 minutes, out of the process's memory map
    // entries (mprotect: "out of memory" on a phone with 11 GB; pipelines failing with OUT_OF_HOST_MEMORY), while the
    // write tracking had armed only 16 runs. A driver that prefers an allocation of its own for each image gets one
    // VkDeviceMemory each from VMA, and one mapping each on such a GPU. Told it is Vulkan 1.0, VMA never asks: images
    // share its blocks, a few hundred megabytes each, as on the GPUs where the map entries stay flat
    if (strstr(g_vk.props.deviceName, "PowerVR") && !getenv("MHGU_VMA_DEDICATED")) {
        ai.vulkanApiVersion = VK_API_VERSION_1_0;
        LOG("[vk] PowerVR: images share VMA's memory blocks (no allocation of their own)\n");
    }
    VK_CHECK(vmaCreateAllocator(&ai, &g_vk.vma));

    if (g_vk.has_timeline) {
        VkSemaphoreTypeCreateInfo st = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_TYPE_CREATE_INFO,
                                        .semaphoreType = VK_SEMAPHORE_TYPE_TIMELINE, .initialValue = 0};
        VkSemaphoreCreateInfo si = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO, .pNext = &st};
        VK_CHECK(vkCreateSemaphore(g_vk.dev, &si, NULL, &g_vk.timeline));
    }
    VkCommandPoolCreateInfo pi = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                  .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT, .queueFamilyIndex = g_vk.qfam};
    VK_CHECK(vkCreateCommandPool(g_vk.dev, &pi, NULL, &g_vk.pool));

    // The branch is initialized immediately after physical-device selection.
    // pipeline cache: cache/vk_pipelines.bin (written at exit)
    size_t sz = 0;
    void *data = NULL;
    FILE *fp = fopen(vk_cache_path642("vk_pipelines.bin"), "rb");
    if (fp) {
        fseek(fp, 0, SEEK_END);
        sz = (size_t)ftell(fp);
        fseek(fp, 0, SEEK_SET);
        data = malloc(sz);
        if (fread(data, 1, sz, fp) != sz) sz = 0;
        fclose(fp);
    }
    VkPipelineCacheCreateInfo pc = {.sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO, .initialDataSize = sz, .pInitialData = data};
    if (vkCreatePipelineCache(g_vk.dev, &pc, NULL, &g_vk.pcache) != VK_SUCCESS) {
        pc.initialDataSize = 0;
        VK_CHECK(vkCreatePipelineCache(g_vk.dev, &pc, NULL, &g_vk.pcache));
    }
    free(data);
}

static void pipeline_cache_save(void) {
    vk_scene_cache_save642();
    size_t sz = 0;
    void *data = NULL;
    VkResult res = VK_INCOMPLETE;
    // (the shader workers may add pipelines between the size and the data: VK_INCOMPLETE, asked again with the new size)
    for (int tries = 0; tries < 3 && res == VK_INCOMPLETE; tries++) {
        free(data), data = NULL;
        if (vkGetPipelineCacheData(g_vk.dev, g_vk.pcache, &sz, NULL) != VK_SUCCESS || !sz) return;
        sz += 64 * 1024;  // (room for what is added meanwhile)
        if (!(data = malloc(sz))) return;
        res = vkGetPipelineCacheData(g_vk.dev, g_vk.pcache, &sz, data);
    }
    if (res == VK_SUCCESS) {
        mkdir("cache", 0755);
        FILE *f = fopen(vk_cache_path642("vk_pipelines.bin.tmp"), "wb");
        if (f) {
            bool ok = fwrite(data, 1, sz, f) == sz;
            fclose(f);
            if (ok) { remove(vk_cache_path642("vk_pipelines.bin")); rename(vk_cache_path642("vk_pipelines.bin.tmp"), vk_cache_path642("vk_pipelines.bin")); }
        }
    }
    free(data);
}

// An Adreno on a Vulkan 1.1 driver (seen: Adreno 710, 1.1.128) shows the 3D picture repeated in a grid over the screen with
// a small 3D picture and no MSAA, in a hunt; with 2x it is right (the report's own test: 894x402). Why is not known and no
// device here does it, so those drivers keep 2x below 720 lines, and nothing else changes
// [Performance] AdrenoFix Off: never (an Adreno 610 on 1.1.128 was dark and flickering with it, at 40 to 70%; and 2x costs)
static uint32_t msaa_floor(uint32_t s) { (void)s; return 1; }
bool vk_gpu_adreno(void) { return strstr(g_vk.props.deviceName, "Adreno") != NULL; }
bool vk_gpu_adreno_fix_applies(void) { return vk_gpu_adreno() && !g_vk.api12; }  // ([Performance] AdrenoFix: its menu row)

// (platform/android_perf.c, the minute's [mem] line) VMA's VkDeviceMemory blocks, its allocations and their bytes
void vk_mem_summary(char *out, size_t size) {
    out[0] = 0;
    if (!g_vk.vma) return;
    VmaTotalStatistics t;
    vmaCalculateStatistics(g_vk.vma, &t);
    snprintf(out, size, ", GPU memory %u blocks, %u allocations, %llu MB", t.total.statistics.blockCount,
             t.total.statistics.allocationCount, (unsigned long long)(t.total.statistics.blockBytes >> 20));
}

// F7 (host_input.c): MSAA off -> 2x -> 4x -> 8x (those the GPU has) -> off, from the next pass on.
void vk_cycle_msaa(void) { g_vk.msaa=1; }

// MHGU_CONTROL "msaa <n>": as many samples as the GPU allows up to n (test runs).
void vk_set_msaa(uint32_t n) { (void)n; g_vk.msaa=1; }

// ================================================================== swapchain
static int swapchain_vsync = -1;
static int configured_msaa = -1;
static bool whole_fraction_cap(void) {
    const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(ui_window()));
    float fps = config_live_fps();
    if (!mode || !(mode->refresh_rate > 0) || !(fps > 0)) return false;
    float divisor = roundf(mode->refresh_rate / fps);
    return divisor >= 2 && fabsf(mode->refresh_rate / divisor - fps) < 0.5f;
}
static VkPresentModeKHR present_mode(void) {
    swapchain_vsync = config_live_vsync();
    // MAILBOX by default: no tearing, and the game paces itself (its own 30 fps vsync waits); with FIFO the game's frames
    // also queued behind the display's, dropping to ~26 fps on the R9. FIFO where there is no mailbox.
    const char *e = getenv("MHGU_VK_PRESENT"), *v = getenv("MHGU_VSYNC");
    if (!e && v) e = atoi(v) ? "fifo" : "immediate";
    if (!e) e = !swapchain_vsync ? "immediate" : whole_fraction_cap() ? "fifo" : "mailbox";
    VkPresentModeKHR want = !strcmp(e, "fifo") ? VK_PRESENT_MODE_FIFO_KHR
                          : !strcmp(e, "immediate") ? VK_PRESENT_MODE_IMMEDIATE_KHR : VK_PRESENT_MODE_MAILBOX_KHR;
    uint32_t n = 0;
    vkGetPhysicalDeviceSurfacePresentModesKHR(g_vk.phys, g_vk.surface, &n, NULL);
    VkPresentModeKHR m[16];
    if (n > 16) n = 16;
    vkGetPhysicalDeviceSurfacePresentModesKHR(g_vk.phys, g_vk.surface, &n, m);
    for (uint32_t i = 0; i < n; i++) if (m[i] == want) return want;
    LOG("[vk] present mode %s not available: FIFO (vsync)\n", e);
    return VK_PRESENT_MODE_FIFO_KHR;
}

static VkRenderPass sc_pass;
static VkFramebuffer sc_fb[VK_SC_MAX];

// HDR ([HDR] HDR = On, hdr.c): the game and the overlay draw into the composition image (sc_pass, RGBA16F, ends in
// GENERAL) instead of the window image; hdr_pass then draws it into the HDR10 / scRGB window image (hdr.c
// vk_hdr_encode). Everything that draws "into the window" (the present, the overlay, the loading screen) is unchanged.
#define COMPOSE_FORMAT VK_FORMAT_R16G16B16A16_SFLOAT
static int swapchain_hdr = -1;  // the setting the swapchain was made for: 0 off, else HDRFormat + 1
static TexBackend compose;
static VkImageView compose_view;  // (its own: a cached view can be evicted while the framebuffer still uses it)
static VkFramebuffer compose_fb;
static VkRenderPass hdr_pass;
static VkRenderPass hdr_clear_pass;  // (hdr_pass cleared first: a frame drawn straight into the window image, frame_begin)
static VkFramebuffer hdr_fb[VK_SC_MAX];

static bool hdr_broken;  // the composition image could not be made: SDR
static int hdr_wanted(void) { return 0; }

static void compose_free(void) {
    if (compose_fb) vkDestroyFramebuffer(g_vk.dev, compose_fb, NULL);
    if (compose_view) vkDestroyImageView(g_vk.dev, compose_view, NULL);
    compose_fb = VK_NULL_HANDLE;
    compose_view = VK_NULL_HANDLE;
    if (compose.image) {
        vk_views_forget(&compose);
        vk_defer_image(compose.image, compose.mem);
    }
    memset(&compose, 0, sizeof compose);
}

static bool compose_make(VkExtent2D ext) {
    if (compose.image && compose.width == ext.width && compose.height == ext.height && compose_fb) return true;
    compose_free();
    VkImageCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D, .format = COMPOSE_FORMAT,
                            .extent = {ext.width, ext.height, 1}, .mipLevels = 1, .arrayLayers = 1,
                            .samples = VK_SAMPLE_COUNT_1_BIT, .tiling = VK_IMAGE_TILING_OPTIMAL,
                            .usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
                            .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED};
    VmaAllocationCreateInfo ai = {.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vmaCreateImage(g_vk.vma, &ci, &ai, &compose.image, &compose.mem, NULL) != VK_SUCCESS) {
        memset(&compose, 0, sizeof compose);
        return false;
    }
    compose.format = COMPOSE_FORMAT, compose.base_type = VK_IMAGE_VIEW_TYPE_2D;
    compose.width = ext.width, compose.height = ext.height;
    compose.depth = compose.layers = compose.levels = compose.samples = 1;
    compose.aspect = VK_IMAGE_ASPECT_COLOR_BIT, compose.gpu_owned = true;
    VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = compose.image,
                                .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = COMPOSE_FORMAT,
                                .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    if (vkCreateImageView(g_vk.dev, &vi, NULL, &compose_view) != VK_SUCCESS) compose_view = VK_NULL_HANDLE;
    VkFramebufferCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = sc_pass, .attachmentCount = 1,
                                  .pAttachments = &compose_view, .width = ext.width, .height = ext.height, .layers = 1};
    if (!compose_view || vkCreateFramebuffer(g_vk.dev, &fi, NULL, &compose_fb) != VK_SUCCESS) {
        compose_fb = VK_NULL_HANDLE;
        compose_free();
        return false;
    }
    return true;
}

// The window format for HDR: HDR10 (A2B10G10R10 / A2R10G10B10 + ST.2084) or scRGB (RGBA16F + extended sRGB linear),
// as HDRFormat asks and the surface offers. -1: none (SDR).
static int hdr_surface_format(const VkSurfaceFormatKHR *fmts, uint32_t nf, int want, int *out) {
    int pq = -1, lin = -1;
    for (uint32_t i = 0; i < nf; i++) {
        if (fmts[i].colorSpace == VK_COLOR_SPACE_HDR10_ST2084_EXT &&
            (fmts[i].format == VK_FORMAT_A2B10G10R10_UNORM_PACK32 || fmts[i].format == VK_FORMAT_A2R10G10B10_UNORM_PACK32) && pq < 0)
            pq = (int)i;
        if (fmts[i].colorSpace == VK_COLOR_SPACE_EXTENDED_SRGB_LINEAR_EXT && fmts[i].format == VK_FORMAT_R16G16B16A16_SFLOAT && lin < 0)
            lin = (int)i;
    }
    int fmt = want - 1;  // HDR_FORMAT_*
    if (fmt == HDR_FORMAT_SCRGB && lin >= 0) return *out = HDR_OUT_SCRGB, lin;
    if (pq >= 0) return *out = HDR_OUT_PQ, pq;
    if (lin >= 0) return *out = HDR_OUT_SCRGB, lin;
    return *out = HDR_OUT_NONE, -1;
}

static void hdr_send_metadata(bool force) {
    static float sent_peak = -1, sent_avg = -1;
    if (!set_hdr_metadata || !g_hdr_out || !g_vk.swapchain) return;
    float peak, avg;
    vk_hdr_metadata_values(&peak, &avg);
    if (!force && peak == sent_peak && avg == sent_avg) return;
    VkHdrMetadataEXT md = {.sType = VK_STRUCTURE_TYPE_HDR_METADATA_EXT,
                           .displayPrimaryRed = {0.708f, 0.292f}, .displayPrimaryGreen = {0.170f, 0.797f},
                           .displayPrimaryBlue = {0.131f, 0.046f}, .whitePoint = {0.3127f, 0.3290f},
                           .maxLuminance = peak, .minLuminance = 0.0f, .maxContentLightLevel = peak,
                           .maxFrameAverageLightLevel = avg};
    set_hdr_metadata(g_vk.dev, 1, &g_vk.swapchain, &md);
    sent_peak = peak, sent_avg = avg;
}

// Android takes the app's window away when it leaves the screen (minimised, a file picker over it) and makes a new one
// when it comes back. A surface dies with its window: everything on it says VK_ERROR_SURFACE_LOST_KHR from then on, so
// frame_begin makes a new surface (surface_ready). The window can also go while a swapchain is being made: not fatal.
#ifdef __ANDROID__
static bool surface_lost;
#define SURFACE_CHECK(x) do { VkResult sr_ = (x); \
        if (sr_ == VK_ERROR_SURFACE_LOST_KHR || sr_ == VK_ERROR_NATIVE_WINDOW_IN_USE_KHR) { surface_lost = true; return; } \
        VK_CHECK(sr_); } while (0)
#else
#define SURFACE_CHECK(x) VK_CHECK(x)
#endif

// The window's render passes, one per (format, load, final layout), kept for good: the overlay and the present
// pipeline are remade when the pass they were made for changes, which a destroyed pass's handle, reused, would hide.
// clear: cleared first (the game's picture is drawn into it), else every pixel is drawn (HDR: hdr.c).
static VkRenderPass window_pass(VkFormat fmt, bool clear, VkImageLayout final) {
    typedef struct { VkFormat fmt; bool clear; VkImageLayout final; VkRenderPass rp; } Made;
    static Made made[8];
    static int nmade;
    for (int i = 0; i < nmade; i++)
        if (made[i].fmt == fmt && made[i].clear == clear && made[i].final == final) return made[i].rp;
    VkAttachmentDescription a = {.format = fmt, .samples = VK_SAMPLE_COUNT_1_BIT,
                                 .loadOp = clear ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                                 .storeOp = VK_ATTACHMENT_STORE_OP_STORE, .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
                                 .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE, .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
                                 .finalLayout = final};
    VkAttachmentReference ref = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sp = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS, .colorAttachmentCount = 1, .pColorAttachments = &ref};
    VkSubpassDependency dep = {.srcSubpass = VK_SUBPASS_EXTERNAL, .dstSubpass = 0,
                               .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                               .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                               .srcAccessMask = VK_ACCESS_ALL_WRITES,
                               .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT};
    VkRenderPassCreateInfo ci = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, .attachmentCount = 1, .pAttachments = &a,
                                 .subpassCount = 1, .pSubpasses = &sp, .dependencyCount = 1, .pDependencies = &dep};
    VkRenderPass rp;
    VK_CHECK(vkCreateRenderPass(g_vk.dev, &ci, NULL, &rp));
    if (nmade < 8) made[nmade++] = (Made){fmt, clear, final, rp};
    return rp;
}

static void create_swapchain(void) {
    present_collect648(1);
    VkSurfaceCapabilitiesKHR caps;
    SURFACE_CHECK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(g_vk.phys, g_vk.surface, &caps));
    int w, h;
    SDL_GetWindowSizeInPixels(ui_window(), &w, &h);
    VkExtent2D ext = caps.currentExtent.width != UINT32_MAX ? caps.currentExtent : (VkExtent2D){(uint32_t)w, (uint32_t)h};
    VkSurfaceTransformFlagBitsKHR transform = caps.currentTransform;
#ifdef __ANDROID__
    // A phone held sideways: the surface reports the panel's own (portrait) size, with a 90/270 degree transform or
    // (a Galaxy S25 on Android 17) with none at all. The picture is drawn upright at the window's own size, which is
    // what the activity shows (landscape), and the compositor turns it (identity): the size is the window's, not the
    // one the surface reports (a portrait buffer in a landscape window came out squeezed, and as frame_begin compares
    // the swapchain with the window it was made again every frame).
    static int logged;
    if (!logged++)
        LOG("[vk] surface: current %ux%u, transform 0x%x (supported 0x%x), extent %ux%u..%ux%u; window %dx%d\n",
            caps.currentExtent.width, caps.currentExtent.height, caps.currentTransform, caps.supportedTransforms,
            caps.minImageExtent.width, caps.minImageExtent.height, caps.maxImageExtent.width, caps.maxImageExtent.height, w, h);
    if (w > 0 && h > 0) {
        ext.width = (uint32_t)w, ext.height = (uint32_t)h;
        if (caps.maxImageExtent.width && caps.maxImageExtent.height) {  // (within what the surface takes)
            if (ext.width > caps.maxImageExtent.width) ext.width = caps.maxImageExtent.width;
            if (ext.height > caps.maxImageExtent.height) ext.height = caps.maxImageExtent.height;
        }
        if (ext.width < caps.minImageExtent.width) ext.width = caps.minImageExtent.width;
        if (ext.height < caps.minImageExtent.height) ext.height = caps.minImageExtent.height;
    } else if (caps.currentTransform & (VK_SURFACE_TRANSFORM_ROTATE_90_BIT_KHR | VK_SURFACE_TRANSFORM_ROTATE_270_BIT_KHR)) {
        uint32_t t = ext.width;
        ext.width = ext.height, ext.height = t;
    }
    if (caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR) transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
#endif
    // (Android drivers often only offer INHERIT)
    VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(caps.supportedCompositeAlpha & alpha))
        alpha = caps.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR ? VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR
              : (VkCompositeAlphaFlagBitsKHR)(caps.supportedCompositeAlpha & -caps.supportedCompositeAlpha);
    if (!ext.width || !ext.height) return;  // minimised
    uint32_t nf = 0;
    vkGetPhysicalDeviceSurfaceFormatsKHR(g_vk.phys, g_vk.surface, &nf, NULL);
    VkSurfaceFormatKHR fmts[64];
    if (nf > 64) nf = 64;
    vkGetPhysicalDeviceSurfaceFormatsKHR(g_vk.phys, g_vk.surface, &nf, fmts);
#ifdef __ANDROID__
    if (!nf) { surface_lost = true; return; }
#endif
    // scanout shows the bytes the game wrote: a UNORM swapchain (sRGB game images are read through UNORM views)
    VkSurfaceFormatKHR sf = fmts[0];
    for (uint32_t i = 0; i < nf; i++)
        if (fmts[i].format == VK_FORMAT_B8G8R8A8_UNORM && fmts[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR) { sf = fmts[i]; break; }
    // HDR: an HDR10 / scRGB window image where the surface offers one (hdr.c draws the composition into it)
    int want_hdr = hdr_wanted(), out = HDR_OUT_NONE;
    if (want_hdr) {
        int i = hdr_surface_format(fmts, nf, want_hdr, &out);
        if (i >= 0) sf = fmts[i];
        if (want_hdr != swapchain_hdr) {
            if (out) {
                LOG("[hdr] on: %s window image (format %d, colour space %d)\n", out == HDR_OUT_PQ ? "HDR10 (PQ)" : "scRGB",
                    sf.format, sf.colorSpace);
            } else {
                LOG("[hdr] the display offers no HDR format (%s): SDR\n",
                    colorspace_ext ? "is HDR on in the system's display settings?" : "no VK_EXT_swapchain_colorspace");
                overlay_notice("HDR", "This display offers no HDR output. Turn HDR on in the system's display settings, "
                                      "then turn HDR off and on again here.");
            }
        }
    } else if (swapchain_hdr > 0) {
        LOG("[hdr] off\n");
    }
    swapchain_hdr = want_hdr;
    uint32_t count = caps.minImageCount + 1 < 3 ? 3 : caps.minImageCount + 1;
    if (caps.maxImageCount && count > caps.maxImageCount) count = caps.maxImageCount;
    if (count > VK_SC_MAX) count = VK_SC_MAX;
    if (getenv("MHGU_VK_IMAGES")) count = (uint32_t)atoi(getenv("MHGU_VK_IMAGES"));  // (tests)
    // The window image is drawn upright and the system turns it to the screen (a phone's screen is portrait at
    // heart: in landscape currentTransform is a quarter turn, which would show the upright image squashed).
    VkSurfaceTransformFlagBitsKHR xf = caps.supportedTransforms & VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR
                                           ? VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR : caps.currentTransform;
#ifdef __ANDROID__
    // (the image then has the window's shape: some drivers give currentExtent in the screen's own portrait shape)
    if (xf == VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR && (w > h) != (ext.width > ext.height))
        ext = (VkExtent2D){ext.height, ext.width};
    LOG("[vk] window %dx%d, screen turned %#x\n", w, h, caps.currentTransform);
#endif
    VkSwapchainKHR old = g_vk.swapchain;
    VkSwapchainCreateInfoKHR ci = {
        .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR, .surface = g_vk.surface, .minImageCount = count,
        .imageFormat = sf.format, .imageColorSpace = sf.colorSpace, .imageExtent = ext, .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT,
        .imageSharingMode = VK_SHARING_MODE_EXCLUSIVE, .preTransform = transform,
        .compositeAlpha = alpha, .presentMode = present_mode(), .clipped = VK_TRUE,
        .oldSwapchain = old};
    FullScreenExclusiveInfo fse = {.sType = VK_STRUCTURE_TYPE_SURFACE_FULL_SCREEN_EXCLUSIVE_INFO_EXT,
                                   .fullScreenExclusive = FULL_SCREEN_EXCLUSIVE_DISALLOWED};
    if (no_exclusive) ci.pNext = &fse;
    SURFACE_CHECK(vkCreateSwapchainKHR(g_vk.dev, &ci, NULL, &g_vk.swapchain));
    g_vk.next_present_ns = 0;
    g_vk.display_cycle_ns = 0;
#ifdef VK_GOOGLE_display_timing
    if (g_vk.display_timing) {
        VkRefreshCycleDurationGOOGLE duration = {0};
        if (get_refresh_cycle_duration(g_vk.dev, g_vk.swapchain, &duration) == VK_SUCCESS && duration.refreshDuration) {
            g_vk.display_cycle_ns = duration.refreshDuration;
            LOG("[vk] display timing enabled, refresh cycle %.3f ms\n", duration.refreshDuration / 1e6);
        } else {
            g_vk.display_timing = false;
            LOG("[vk] display timing query failed: using normal presentation\n");
        }
    }
#endif
    // Retain refresh-rate headroom checks when GOOGLE_display_timing is absent.
    if (!g_vk.display_cycle_ns) {
        const SDL_DisplayMode *mode=SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(ui_window()));
        if(mode && mode->refresh_rate>=20.0f && mode->refresh_rate<=500.0f)
            g_vk.display_cycle_ns=(uint64_t)(1e9/mode->refresh_rate);
    }
    for (uint32_t i = 0; i < g_vk.sc_count; i++) {
        vkDestroyFramebuffer(g_vk.dev, sc_fb[i], NULL);
        vkDestroyFramebuffer(g_vk.dev, hdr_fb[i], NULL);
        sc_fb[i] = hdr_fb[i] = VK_NULL_HANDLE;
        vkDestroyImageView(g_vk.dev, g_vk.sc_views[i], NULL);
        g_vk.sc_views[i] = VK_NULL_HANDLE;
    }
    g_vk.sc_count = 0;
    if (old) vkDestroySwapchainKHR(g_vk.dev, old, NULL);
    g_hdr_out = out;
    // (HDR: the game draws into the composition image, which stays in GENERAL to be sampled)
    VkFormat wfmt = out ? COMPOSE_FORMAT : sf.format;
    VkRenderPass pass = window_pass(wfmt, true, out ? VK_IMAGE_LAYOUT_GENERAL : VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    if (pass != sc_pass || !out) compose_free();  // (its framebuffer was made for the old pass)
    sc_pass = pass;
    if (out) {
        hdr_pass = window_pass(sf.format, false, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
        hdr_clear_pass = window_pass(sf.format, true, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);  // (compatible: hdr_fb serves both)
    }
    g_vk.sc_format = sf.format;
    g_vk.sc_extent = ext;
    if (out && !compose_make(ext)) {  // (no memory for it: SDR from now on, the swapchain made again)
        LOG("[hdr] could not create the %ux%u composition image: SDR\n", ext.width, ext.height);
        hdr_broken = true;
        create_swapchain();
        return;
    }
    // (all of them: a capped list leaves images the swapchain can still hand out, with no framebuffer)
    uint32_t n = 0;
    vkGetSwapchainImagesKHR(g_vk.dev, g_vk.swapchain, &n, NULL);
    if (n > VK_SC_MAX) FATAL("the window's swapchain has %u images (asked for %u): at most %d are supported\n", n, count, VK_SC_MAX);
    g_vk.sc_count = n;
    vkGetSwapchainImagesKHR(g_vk.dev, g_vk.swapchain, &g_vk.sc_count, g_vk.sc_images);
    for (uint32_t i = 0; i < g_vk.sc_count; i++) {
        VkImageViewCreateInfo vi = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO, .image = g_vk.sc_images[i],
                                    .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = sf.format,
                                    .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        VK_CHECK(vkCreateImageView(g_vk.dev, &vi, NULL, &g_vk.sc_views[i]));
        VkFramebufferCreateInfo fi = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO, .renderPass = g_hdr_out ? hdr_pass : sc_pass,
                                      .attachmentCount = 1, .pAttachments = &g_vk.sc_views[i], .width = ext.width,
                                      .height = ext.height, .layers = 1};
        VK_CHECK(vkCreateFramebuffer(g_vk.dev, &fi, NULL, g_hdr_out ? &hdr_fb[i] : &sc_fb[i]));
    }
    if (g_hdr_out) hdr_send_metadata(true);
    LOG("[vk] swapchain %ux%u, %u images (asked for %u), format %d%s\n", ext.width, ext.height, g_vk.sc_count, count, sf.format,
        g_hdr_out == HDR_OUT_PQ ? " (HDR10)" : g_hdr_out == HDR_OUT_SCRGB ? " (scRGB)" : "");
}

static void recreate_swapchain(void) {
    present_collect648(1);
    vk_wait_seq(vk_pending_seq() - 1);
    vkDeviceWaitIdle(g_vk.dev);
    create_swapchain();
}

VkRenderPass vk_window_pass(void) { return sc_pass; }

// ================================================================== frames
// Acquire semaphores rotate per frame in flight; a slot is reused once the submission that waited on it is done.
#define FRAMES 3
    static VkSemaphore acquire_sem[FRAMES], done_sem[VK_SC_MAX];
static uint64_t slot_seq[FRAMES];
static int slot;

static VkSemaphore binary_semaphore(void) {
    VkSemaphoreCreateInfo si = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VkSemaphore s;
    VK_CHECK(vkCreateSemaphore(g_vk.dev, &si, NULL, &s));
    return s;
}

#ifdef __ANDROID__
static void *surface_window;  // the window g_vk.surface was made for

static void *android_window(void) {
    return SDL_GetPointerProperty(SDL_GetWindowProperties(ui_window()), SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, NULL);
}

static void *game_window_hold(void) {
#ifdef MHGU_DUAL_SCREEN
    void *w = second_display_game_window();
    if (w) return w;
#endif
    void *s = android_window();
    if (s) ANativeWindow_acquire((ANativeWindow *)s);
    return s;
}
static void surface_destroy(void) {
    present_collect648(1);
    vk_wait_seq(vk_pending_seq() - 1);
    vkDeviceWaitIdle(g_vk.dev);
    for (uint32_t i = 0; i < g_vk.sc_count; i++) {
        vkDestroyFramebuffer(g_vk.dev, sc_fb[i], NULL);
        vkDestroyFramebuffer(g_vk.dev, hdr_fb[i], NULL);
        sc_fb[i] = hdr_fb[i] = VK_NULL_HANDLE;
        vkDestroyImageView(g_vk.dev, g_vk.sc_views[i], NULL);
        g_vk.sc_views[i] = VK_NULL_HANDLE;
    }
    g_vk.sc_count = 0;
    for (int i = 0; i < VK_SC_MAX; i++) {  // (a present that failed may have left these signalled)
        if (done_sem[i]) vkDestroySemaphore(g_vk.dev, done_sem[i], NULL);
        done_sem[i] = VK_NULL_HANDLE;
    }
    if (g_vk.swapchain) vkDestroySwapchainKHR(g_vk.dev, g_vk.swapchain, NULL);
    g_vk.swapchain = VK_NULL_HANDLE;
    vkDestroySurfaceKHR(g_vk.inst, g_vk.surface, NULL);
    g_vk.surface = VK_NULL_HANDLE;
    if(surface_window)ANativeWindow_release((ANativeWindow*)surface_window);
    surface_window = NULL;
    second_display_game_window_using(NULL);
}

// Is there a surface to draw on? Lets go of a dead one (a window can only have one surface, and the memory is better
// given back while the app is away) and makes one on the window Android has now.
static bool surface_ready(void) {
    void *win = game_window_hold();
    if (win && win == surface_window && !surface_lost) {
        ANativeWindow_release((ANativeWindow*)win);
        if (!g_vk.swapchain) create_swapchain();
        return g_vk.swapchain && !surface_lost;
    }
    if (g_vk.swapchain) LOG("[vk] the window went away: surface closed\n");
    if (g_vk.surface) surface_destroy();
    surface_lost = false;
    if (!win) return false;
    if (!make_surface(win)) {
        ANativeWindow_release((ANativeWindow*)win);
        LOG("[vk] no new surface yet: %s\n", SDL_GetError());
        g_vk.surface = VK_NULL_HANDLE;
        return false;
    }
    surface_window = win;
    second_display_game_window_using(win);
    create_swapchain();
    return g_vk.swapchain && !surface_lost;
}
#endif

typedef struct { uint32_t image; VkSemaphore acquired; bool ok, direct; } Frame;  // (direct: HDR, no composition image)
static Frame cur_frame;

// Acquire the next window image and begin its render pass (cleared to black). false: nothing to draw into.
#ifdef __ANDROID__
// The activity's window comes and goes (runtime/ui.c: 1 in the background, 2 back with a new window): nothing is
// drawn meanwhile, and on return the surface and swapchain are made again for the new window.
volatile int g_android_window_state;
static void android_window_check(void) {
    int st = __atomic_load_n(&g_android_window_state, __ATOMIC_ACQUIRE);
    if (st != 2) return;
    // Android may reuse its window pointer. Use the same ordered teardown as surface loss.
    surface_lost = true;
    if (surface_ready()) {
        int was = 2;  // (unless it went to the background again meanwhile: that stays for frame_begin)
        __atomic_compare_exchange_n(&g_android_window_state, &was, 0, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE);
        LOG("[vk] window back: surface and swapchain made again\n");
    }
}

// Android ends a backgrounded app with SIGKILL, no atexit: the pipeline cache is kept as it goes there, once (under
// vk_lock). The first frame presented in the background does it, or the game's update thread as it stops there
// (vk_background_save, runtime/hle/vi.c: [Application] PauseInBackground), whichever comes first.
static bool bg_cache_saved;
static void background_cache_save(void) {
    if (bg_cache_saved || !g_vk.dev || !g_vk.pcache) return;
    pipeline_cache_save();
    bg_cache_saved = true;
    LOG("[vk] in the background: pipeline cache saved\n");
}
void vk_background_save(void) {
    vk_lock();
    background_cache_save();
    vk_unlock();
}
#endif

// Acquire the next window image. Render commands for it start in frame_begin_pass.
static bool frame_acquire(void) {
    cur_frame.ok = cur_frame.direct = false;
    VkResult async_result648=present_collect648(0);
#ifdef __ANDROID__
    // Error presents can leave binary semaphores signalled. Surface teardown replaces them.
    if(async_result648==VK_ERROR_OUT_OF_DATE_KHR || async_result648==VK_ERROR_SURFACE_LOST_KHR)surface_lost=true;
    else VK_CHECK(async_result648);
#else
    if(async_result648==VK_ERROR_OUT_OF_DATE_KHR)recreate_swapchain();
    else VK_CHECK(async_result648);
#endif
#ifdef __ANDROID__
    if (__atomic_load_n(&g_android_window_state, __ATOMIC_ACQUIRE) == 1) {
        background_cache_save();
        return false;
    }
    bg_cache_saved = false;
    android_window_check();
    if (__atomic_load_n(&g_android_window_state, __ATOMIC_ACQUIRE)) return false;
#endif
    int w, h;
    SDL_GetWindowSizeInPixels(ui_window(), &w, &h);
    if (!w || !h || ui_window_away()) return false;  // minimised (or the window going away: ui.c)
#ifdef __ANDROID__
    if (!surface_ready()) return false;
#endif
    // All GPU mutations happen here under vk_lock(), after resolving the old
    // scene. Existing attachment caches defer old image destruction safely.
    int msaa = config_live_msaa();
    if (configured_msaa < 0) configured_msaa = g_config.msaa;
    if (msaa != configured_msaa) { vk_set_msaa((uint32_t)msaa); configured_msaa = msaa; }
    if (!g_vk.swapchain || (uint32_t)w != g_vk.sc_extent.width || (uint32_t)h != g_vk.sc_extent.height ||
        config_live_vsync() != swapchain_vsync || hdr_wanted() != swapchain_hdr) recreate_swapchain();
    if (!g_vk.swapchain) return false;
    slot = (slot + 1) % FRAMES;
    if (!acquire_sem[slot]) acquire_sem[slot] = binary_semaphore();
    vk_wait_site(5);  // (exec.c W_PRESENT)
    vk_wait_seq(slot_seq[slot]);
    // A background transition can strand an acquire on a window Android has stopped consuming.
#ifdef __ANDROID__
    const uint64_t acquire_timeout = 100000000ull;
#else
    const uint64_t acquire_timeout = UINT64_MAX;
#endif
    VkResult r = vkAcquireNextImageKHR(g_vk.dev, g_vk.swapchain, acquire_timeout, acquire_sem[slot], VK_NULL_HANDLE, &cur_frame.image);
    if (r == VK_ERROR_OUT_OF_DATE_KHR) {
        recreate_swapchain();
#ifdef __ANDROID__
        if (surface_lost || __atomic_load_n(&g_android_window_state, __ATOMIC_ACQUIRE)) return false;
#endif
        if (!g_vk.swapchain) return false;
        r = vkAcquireNextImageKHR(g_vk.dev, g_vk.swapchain, acquire_timeout, acquire_sem[slot], VK_NULL_HANDLE, &cur_frame.image);
    }
    if (r == VK_TIMEOUT || r == VK_NOT_READY) return false;
#ifdef __ANDROID__
    if (r == VK_ERROR_SURFACE_LOST_KHR) { surface_lost = true; return false; }
#endif
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) { LOG("[vk] acquire failed: %d\n", r); return false; }
    cur_frame.acquired = acquire_sem[slot];
    slot_seq[slot] = vk_pending_seq();
    return true;
}

// direct (HDR): use the HDR window pass when there is no overlay or capture.
static void frame_begin_pass(bool direct) {
    VkCommandBuffer cb = vk_cmd();
    vk_full_barrier(cb);  // (the game's image is complete before it is sampled)
    VkClearValue black = {.color.float32 = {0, 0, 0, 1}};
    cur_frame.direct = direct && g_hdr_out;
    VkRenderPassBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = cur_frame.direct ? hdr_clear_pass : sc_pass,
                                .framebuffer = cur_frame.direct ? hdr_fb[cur_frame.image] : g_hdr_out ? compose_fb : sc_fb[cur_frame.image],
                                .renderArea = {{0, 0}, g_vk.sc_extent}, .clearValueCount = 1, .pClearValues = &black};
    vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport vp = {0, 0, (float)g_vk.sc_extent.width, (float)g_vk.sc_extent.height, 0, 1};
    VkRect2D sc = {{0, 0}, g_vk.sc_extent};
    vkCmdSetViewport(cb, 0, 1, &vp);
    vkCmdSetScissor(cb, 0, 1, &sc);
    cur_frame.ok = true;
}

// A screenshot being written: the window image's pixels (B8G8R8A8 or R8G8B8A8), made RGBA and saved as PNG.
typedef struct { char path[300]; uint8_t *px; uint32_t w, h; bool bgr; uint16_t *half; } ShotJob;
static float half_to_float(uint16_t h) {
    uint32_t e = (h >> 10) & 31, m = h & 1023;
    float v = e == 0 ? ldexpf((float)m, -24) : e == 31 ? 65504.0f : ldexpf((float)(m | 1024), (int)e - 25);
    return h & 0x8000 ? -v : v;
}
static void *shot_thread(void *arg) {
    ShotJob *j = arg;
    if (j->half && j->px) {  // (HDR: the composition image, RGBA16F holding the SDR picture)
        uint64_t n = (uint64_t)j->w * j->h * 4;
        for (uint64_t i = 0; i < n; i++) {
            float v = half_to_float(j->half[i]);
            j->px[i] = (uint8_t)(v <= 0.0f ? 0 : v >= 1.0f ? 255 : lrintf(v * 255.0f));
        }
    }
    free(j->half);
    if (j->px) {
        uint64_t n = (uint64_t)j->w * j->h;
        for (uint64_t i = 0; j->bgr && i < n; i++) { uint8_t t = j->px[i * 4]; j->px[i * 4] = j->px[i * 4 + 2]; j->px[i * 4 + 2] = t; }
        for (uint64_t i = 0; i < n; i++) j->px[i * 4 + 3] = 255;
        vk_save_png(j->path, j->px, j->w, j->h);
    } else {
        LOG("[vk] saving %s failed: out of memory\n", j->path);
    }
    free(j->px);
    free(j);
    return NULL;
}

// End the window image's render pass and present it. shot_path: also save the window image as PNG.
static uint64_t fg_present_interval;
static void frame_end(const char *shot_path, bool generated) {
    if (!cur_frame.ok) return;
    VkCommandBuffer cb = vk_cmd();
    vkCmdEndRenderPass(cb);
    { void vk_gpuprof_mark(const char *label); vk_gpuprof_mark("window image: the game's picture, the overlay"); }
    VkSpan shot = {0};
    uint32_t img = cur_frame.image;
    bool hdr = g_hdr_out != HDR_OUT_NONE;
    if (shot_path && hdr) {  // (HDR) the composition image (GENERAL): the SDR picture with the overlay
        uint32_t w = compose.width, h = compose.height;
        shot = vk_readback((uint64_t)w * h * 8);
        VkMemoryBarrier mb = {.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                              .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 1, &mb, 0, NULL, 0, NULL);
        VkBufferImageCopy rg = {.bufferOffset = shot.off, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
        vkCmdCopyImageToBuffer(cb, compose.image, VK_IMAGE_LAYOUT_GENERAL, shot.buf, 1, &rg);
    }
    if (hdr && cur_frame.direct) {
        hdr_send_metadata(false);
    } else if (hdr) {  // (HDR) the composition -> the window image (hdr.c)
        vk_full_barrier(cb);
        VkRenderPassBeginInfo bi = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO, .renderPass = hdr_pass,
                                    .framebuffer = hdr_fb[img], .renderArea = {{0, 0}, g_vk.sc_extent}};
        vkCmdBeginRenderPass(cb, &bi, VK_SUBPASS_CONTENTS_INLINE);
        vk_hdr_encode(cb, hdr_pass, &compose);
        vkCmdEndRenderPass(cb);
        hdr_send_metadata(false);
    }
    if (shot_path && !hdr) {  // PRESENT_SRC -> TRANSFER_SRC, copy, back
        uint32_t w = g_vk.sc_extent.width, h = g_vk.sc_extent.height;
        shot = vk_readback((uint64_t)w * h * 4);
        VkImageMemoryBarrier b = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT,
                                  .dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT, .oldLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                                  .newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
                                  .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = g_vk.sc_images[img],
                                  .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
        VkBufferImageCopy rg = {.bufferOffset = shot.off, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}, .imageExtent = {w, h, 1}};
        vkCmdCopyImageToBuffer(cb, g_vk.sc_images[img], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, shot.buf, 1, &rg);
        b.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        b.dstAccessMask = 0;
        b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        b.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
        vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    }
    if (!done_sem[img]) done_sem[img] = binary_semaphore();
    uint64_t seq = vk_pending_seq();
    vk_submit_extra(cur_frame.acquired, done_sem[img]);
    VkPresentInfoKHR pi = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1, .pWaitSemaphores = &done_sem[img],
                           .swapchainCount = 1, .pSwapchains = &g_vk.swapchain, .pImageIndices = &img};
#ifdef VK_GOOGLE_display_timing
    VkPresentTimeGOOGLE present_time = {0};
    VkPresentTimesInfoGOOGLE present_times = {.sType = VK_STRUCTURE_TYPE_PRESENT_TIMES_INFO_GOOGLE,
                                               .swapchainCount = 1, .pTimes = &present_time};
    if (g_vk.display_timing && g_vk.display_cycle_ns) {
        uint64_t now = plat_now_ns();
        double fps = config_live_fps();
        uint64_t interval = fps > 0.0 ? (uint64_t)(1e9 / fps) : g_vk.display_cycle_ns;
        if(fg_present_interval) interval=fg_present_interval;
        if (interval < g_vk.display_cycle_ns) interval = g_vk.display_cycle_ns;
        uint64_t earliest = now + g_vk.display_cycle_ns;
        uint64_t desired = g_vk.next_present_ns ? g_vk.next_present_ns + interval : earliest;
        if (desired < earliest || desired - now > interval * 2) desired = earliest;
        present_time.presentID = (uint32_t)(seq + 1);
        present_time.desiredPresentTime = desired;
        pi.pNext = &present_times;
        g_vk.next_present_ns = desired;
    }
#endif
    uint64_t queue_start647=plat_now_ns();
    bool async648=config_live_lsfg() && !hdr && present_jobs648.started;
    VkResult r=VK_SUCCESS;
    if(async648) {
        XthPresentJob648 job={.swapchain=g_vk.swapchain,.wait=done_sem[img],.image=img,.generated=generated};
#ifdef VK_GOOGLE_display_timing
        if(pi.pNext){job.timed=1;job.present_id=present_time.presentID;job.desired_ns=present_time.desiredPresentTime;}
#endif
        xth_present_push648(&present_jobs648,job);
    } else {
        present_collect648(1);
        r=vkQueuePresentKHR(g_vk.queue,&pi);
    }
    latency647.queue+=plat_now_ns()-queue_start647;
    if(!async648 && (r==VK_SUCCESS||r==VK_SUBOPTIMAL_KHR))vk_count_interpolation_present(generated);
#ifdef __ANDROID__
    // (Android says SUBOPTIMAL every frame while the picture is not pre-rotated for the panel (identity transform on a
    // portrait panel held sideways): the compositor turns it, which is fine; remaking the swapchain for it drained the
    // GPU every frame - half the frame time on a Galaxy S25. Only a swapchain out of date is made again.)
    if (r == VK_ERROR_OUT_OF_DATE_KHR) recreate_swapchain();
    if (r == VK_ERROR_SURFACE_LOST_KHR) surface_lost = true;
#else
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) recreate_swapchain();
#endif
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) g_vk.next_present_ns = 0;
    cur_frame.ok = false;
    if (shot_path) {  // (the copy is taken here; the PNG is made on a thread of its own: encoding the window's size
                      // stalled the game ~0.8 s on a Retina Mac)
        vk_wait_seq(seq);
        ShotJob *j = malloc(sizeof *j);
        if (!j) { LOG("[vk] saving %s failed: out of memory\n", shot_path); return; }
        j->w = hdr ? compose.width : g_vk.sc_extent.width, j->h = hdr ? compose.height : g_vk.sc_extent.height;
        j->bgr = !hdr && (g_vk.sc_format == VK_FORMAT_B8G8R8A8_UNORM || g_vk.sc_format == VK_FORMAT_B8G8R8A8_SRGB);
        j->px = malloc((size_t)j->w * j->h * 4);
        j->half = hdr ? malloc((size_t)j->w * j->h * 8) : NULL;
        snprintf(j->path, sizeof j->path, "%s", shot_path);
        pthread_t th;
        if (hdr && !j->half) { free(j->px); j->px = NULL; }
        if (j->half) memcpy(j->half, shot.ptr, (size_t)j->w * j->h * 8);
        else if (j->px) memcpy(j->px, shot.ptr, (size_t)j->w * j->h * 4);
        if (!j->px || pthread_create(&th, NULL, shot_thread, j) != 0) shot_thread(j);
        else pthread_detach(th);
    }
}

void vk_save_png(const char *path, const uint8_t *rgba, uint32_t w, uint32_t h) {
    SDL_Surface *s = SDL_CreateSurfaceFrom((int)w, (int)h, SDL_PIXELFORMAT_ABGR8888, (void *)rgba, (int)w * 4);
#ifdef __ANDROID__
    char full[1200];  // (SDL opens a relative path as an APK asset there: the home folder's, as everywhere else)
    if (path[0] != '/' && getenv("MHGU_HOME")) snprintf(full, sizeof full, "%s/%s", getenv("MHGU_HOME"), path), path = full;
#endif
    if (!s || !SDL_SavePNG(s, path)) LOG("[vk] saving %s failed: %s\n", path, SDL_GetError());
    else LOG("[vk] saved %s (%ux%u)\n", path, w, h);
    SDL_DestroySurface(s);
}

// ================================================================== presentation (nvnQueuePresentTexture)
void vk_present_draw(VkCommandBuffer cb, TexBackend *b, float vx, float vy, float vw, float vh);  // (exec.c)
void vk_present_draw_hdr(VkCommandBuffer cb, VkRenderPass rp, TexBackend *b, float vx, float vy, float vw, float vh);

static uint64_t g_frames;
uint64_t vk_frame_counter(void) { return g_frames; }

// The MHGU_SHOT_AT list: is this frame one of them?
static bool shot_frame(uint64_t f) {
    static const char *list = (const char *)1;
    if (list == (const char *)1) list = getenv("MHGU_SHOT_AT");
    for (const char *p = list; p && *p;) {
        if ((uint64_t)strtoull(p, (char **)&p, 10) == f) return true;
        if (*p == ',') p++; else break;
    }
    return false;
}

void backend_present(NvnTexture *t) {
    extern void vi_apply_framerate(void);
    vi_apply_framerate();
    vk_lock();
    if (vk_hdr_tracking()) vk_hdr_present(t);  // (HDR: learns the frame's full-screen image, hdr.c)
    if (g_low_hud_on) t = vk_low_hud_present(t);  // LowEnd: its output-size picture with the HUD (low_hud.c)
    VkDescriptorImageInfo color_sample;
    float color_exponent, color_uv[4];
    TexBackend *b = t->backend;
    bool color_pending = !g_hdr_out && !g_low_hud_on &&
                         vk_game_color_present_info(b, &color_sample, &color_exponent, color_uv);
    if (!color_pending) b = vk_tex(t, true);
    b->presented = true;
    vk_end_pass();
    vk_ms_resolve(b);
    overlay_prepare_textures();
    if (g_hdr_out) vk_hdr_analyze(vk_cmd(), b);  // ([HDR] Analysis: measured before it is drawn, hdr.c)
    extern char g_shot_request[256];  // (runtime/host_input.c: MHGU_CONTROL "shot <name>")
    extern char g_burst_name[200];
    extern int g_burst_left, g_burst_index;
    // HDR: a frame nothing is drawn over (no overlay, no screenshot, which reads the composition image) goes straight
    // into the window image (hdr.c vk_hdr_out_params). MHGU_HDR_COMPOSE=1: always through the composition image.
    static int force_compose = -1;
    if (force_compose < 0) force_compose = getenv("MHGU_HDR_COMPOSE") && atoi(getenv("MHGU_HDR_COMPOSE"));
    bool direct = g_hdr_out && !force_compose && !overlay_busy() && !g_shot_request[0] && g_burst_left <= 0 &&
                  !shot_frame(g_frames + 1);
    uint64_t acquire_start647=plat_now_ns();
    bool acquired647=frame_acquire();
    latency647.acquire+=plat_now_ns()-acquire_start647;
    if (acquired647) {
        // the game's image, as large as fits with its aspect ratio, centred
        double ww = g_vk.sc_extent.width, wh = g_vk.sc_extent.height, s = fmin(ww / t->width, wh / t->height);
        double vw = t->width * s, vh = t->height * s;
        VkViewport viewport = {(float)((ww-vw)/2), (float)((wh-vh)/2), (float)vw, (float)vh, 0, 1};
        bool color_direct = !g_config.custom664 && color_pending && !g_hdr_out &&
            vk_game_color_present_info(b, &color_sample, &color_exponent, color_uv) &&
            vk_present_game_color_supported(viewport, (float)b->width, (float)b->height,
                                            !config_live_upscale_filter());
        if (color_pending && !color_direct) vk_game_color_before_access(b, false);
        uint64_t lsfg_start647=plat_now_ns();
        TexBackend *ls_current=NULL;
        if(config_live_lsfg()&&color_pending) {vk_game_color_before_access(b,false);color_direct=false;}
        TexBackend *mid=vk_lsfg_record(b,g_hdr_out,&ls_current);
        latency647.lsfg+=plat_now_ns()-lsfg_start647;
        // Keep the real frame at source resolution. Only intermediate frames may be reduced.
        if(ls_current)color_direct=false;
        if(mid) {
            fg_present_interval=vk_lsfg_interval()/2;
            uint64_t due=plat_now_ns()+fg_present_interval;
            frame_begin_pass(false);
            vk_present_draw(vk_cmd(),mid,(float)((ww-vw)/2),(float)((wh-vh)/2),(float)vw,(float)vh);
            OverlayTarget extra_ot={g_vk.inst,g_vk.phys,g_vk.dev,g_vk.qfam,g_vk.queue,g_vk.pcache,sc_pass,
                g_vk.sc_extent.width,g_vk.sc_extent.height};
            overlay_draw(vk_cmd(),&extra_ot);
            frame_end(NULL,true);
            uint64_t now=plat_now_ns();
            if(!g_vk.display_timing && due>now && due-now<50000000ull) {
                struct timespec wait={(time_t)((due-now)/1000000000ull),(long)((due-now)%1000000000ull)};
                while(nanosleep(&wait,&wait)!=0 && errno==EINTR) {}
            }
            acquire_start647=plat_now_ns();
            bool extra_acquired647=frame_acquire();
            latency647.acquire+=plat_now_ns()-acquire_start647;
            if(!extra_acquired647) {fg_present_interval=0;vk_submit_extra(VK_NULL_HANDLE,VK_NULL_HANDLE);goto present_finished644;}
            ww=g_vk.sc_extent.width;wh=g_vk.sc_extent.height;s=fmin(ww/t->width,wh/t->height);vw=t->width*s;vh=t->height*s;
        }
        frame_begin_pass(direct);
        static int last_direct = -1, nlog;
        if (g_hdr_out && last_direct != (int)cur_frame.direct && nlog < 20) {
            nlog++;
            LOG("[hdr] window image: %s\n", cur_frame.direct ? "the game drawn straight into it"
                                                             : "through the composition image (overlay or screenshot)");
        }
        last_direct = g_hdr_out ? cur_frame.direct : -1;
        if (cur_frame.direct) {
            vk_present_draw_hdr(vk_cmd(), hdr_clear_pass, b, (float)((ww - vw) / 2), (float)((wh - vh) / 2), (float)vw, (float)vh);
        } else {
            if (color_direct)
                vk_present_draw_game_color(vk_cmd(), &color_sample, viewport, (float)b->width, (float)b->height,
                                           color_exponent, color_uv);
            else
                vk_present_draw(vk_cmd(), b, (float)((ww - vw) / 2), (float)((wh - vh) / 2), (float)vw, (float)vh);
            OverlayTarget ot = {g_vk.inst, g_vk.phys, g_vk.dev, g_vk.qfam, g_vk.queue, g_vk.pcache, sc_pass,
                                g_vk.sc_extent.width, g_vk.sc_extent.height};
            overlay_draw(vk_cmd(), &ot);  // (Forge plugins' ImGui overlay, over the game: runtime/overlay.cpp)
        }
        char path[300];
        if (!g_shot_request[0] && g_burst_left > 0) {
            g_burst_left--;
            snprintf(g_shot_request, sizeof g_shot_request, "shots/%s_%d.png", g_burst_name, g_burst_index++);
        }
        bool shot = shot_frame(g_frames + 1) || g_shot_request[0];
        if (shot) {
            mkdir("shots", 0755);
            if (g_shot_request[0]) { snprintf(path, sizeof path, "%s", g_shot_request); g_shot_request[0] = 0; }
            else snprintf(path, sizeof path, "shots/frame_%05llu.png", (unsigned long long)(g_frames + 1));
        }
        if(ls_current)vk_lsfg_mark_used(); // includes the second submission sampling the real input
        frame_end(shot ? path : NULL, false);
        fg_present_interval=0;
    } else {
        if (color_pending) vk_game_color_before_access(b, false);
        vk_submit_extra(VK_NULL_HANDLE, VK_NULL_HANDLE);
    }
present_finished644:
    if(config_live_lsfg()) {
        uint64_t now647=plat_now_ns();
        if(!latency647.since)latency647.since=now647;
        latency647.frames++;
        if(now647-latency647.since>=1000000000ull) {
            double scale647=1e-6/latency647.frames;
            LOG("[Xth] present CPU ms/base-frame acquire=%.2f queue=%.2f lsfg_record=%.2f worker_present=%.2f target_base=%.1f display=%.1fHz (CPU timings, not GPU or physical display FPS)\n",
                latency647.acquire*scale647,latency647.queue*scale647,latency647.lsfg*scale647,latency647.worker*scale647,config_live_fps(),config_display_hz());
            memset(&latency647,0,sizeof latency647);
        }
    } else memset(&latency647,0,sizeof latency647);
    vk_trace_frame(t);
    g_frames++;
    g_present_count = g_frames;
    vk_game_color_log_stats();
#ifdef __ANDROID__
    if (g_frames == 120) gpu_driver_good();  // (a driver of the player's own has drawn: it stays)
#endif
    touch_hud_frame();  // (the touch controls: where this frame's HUD parts were, runtime/touch.cpp)
    {   // (debug) MHGU_CONTROL "dump": the next whole frame's passes (exec.c dump_pass)
        extern volatile int g_dump_active, g_dump_request;
        extern int g_dump_no, g_dump_frame;
        static int left;
        if (g_dump_active) {
            LOG("[dump] frame %d done\n", g_dump_frame);
            if (--left > 0) { g_dump_frame++; g_dump_no = 0; }
            else g_dump_active = 0;
        } else if (g_dump_request) { left = g_dump_request; g_dump_request = 0; g_dump_no = 0; g_dump_frame = 0; g_dump_active = 1; }
    }
    {   // (debug) MHGU_CONTROL "hudtrace": the next whole frame's HUD quads (exec.c cbuf_info)
        extern volatile int g_hudtrace_active, g_hudtrace_request;
        if (g_hudtrace_active) { LOG("[hud] frame done\n"); g_hudtrace_active--; }  // (2: the frame recorded next may run late)
        else if (g_hudtrace_request) { g_hudtrace_request = 0; g_hudtrace_active = 2; }
    }
    {
        void vk_gpuprof_frame(void);
        vk_gpuprof_frame();
        extern void vk_scene_present(void);
        vk_scene_present();
    }  // (debug) MHGU_CONTROL "gpuprof"
    { void menulearn_frame(void); menulearn_frame(); }  // (the frame's HUD pieces: runtime/menulearn.c)
    { void prompts_frame(void); prompts_frame(); }  // (keyboard and mouse button glyphs: runtime/hle/prompts.c)
    vk_unlock();
#ifdef __ANDROID__
    perf_hint_frame();  // (this frame's work to the performance hint session, outside the lock: runtime/platform/android_perf.c)
#endif
    static int fps = -1;
    if (fps < 0) fps = getenv("MHGU_FPS") != NULL;
    static uint64_t t0, n0;
    uint64_t now = plat_now_ns();
    if (!t0) t0 = now;
    if (now - t0 >= 2000000000ull) {
        if (fps) LOG("[vk] %.1f fps (frame %llu)\n", (g_frames - n0) * 1e9 / (double)(now - t0), (unsigned long long)g_frames);
        t0 = now, n0 = g_frames;
    }
    // (the app in the background, [Application] PauseInBackground: the presenting thread stops here, outside the
    // Vulkan lock, until it is back; the next frame then makes the window's surface again: frame_begin)
    extern void vi_pause_wait(void);
    vi_pause_wait();
}

// ================================================================== init
void vk_exec_init(void);
void vk_shaders_init(void);
static SDL_AtomicInt vk_up;  // backend_init has finished (the loading screen waits for it)

// exit() from any thread. The atexit chain is the danger: SDL_Quit and libnvidia's own destructors tear the
// driver down while other threads are still inside nvnQueueSubmitCommands / vkWaitSemaphores (the exit-time
// SIGSEGV in libnvidia-glcore). So: park the guest threads (vk_lock), drain what is in flight, let the GPU
// finish, keep the pipeline cache - and leave with _exit, running no further teardown.
static void exit_handler(void) {
    exiting = true;
    vk_exit_thread = pthread_self();
    if (g_vk.dev && g_vk_owner != pthread_self()) {  // (inside a submission already: the holder is us, don't self-lock)
        pthread_mutex_lock(&g_vk_mutex);
        pthread_mutex_unlock(&g_vk_mutex);
    }
    if (g_vk.dev) {
        present_collect648(1);xth_present_stop648(&present_jobs648);
        vkDeviceWaitIdle(g_vk.dev);
        pipeline_cache_save();
    }
    engine_modules_shutdown();  // (its own atexit handler was registered before this one, so it would never run)
    fflush(stdout);
    fflush(stderr);
    _exit(rt_exit_status());  // (rt_exit's code: exit()'s own status never reaches here)
}

void backend_init(void) {
    static bool done;
    if (done) return;
    done = true;
    if (!ui_window()) FATAL("no window\n");
    create_instance();
#ifdef __ANDROID__
    while (!android_window()) SDL_Delay(50);  // (minimised right at the start: no window until the app comes back)
    void *first=android_window();
    ANativeWindow_acquire((ANativeWindow*)first);
#endif
    if (!make_surface(first)) FATAL("SDL_Vulkan_CreateSurface: %s\n", SDL_GetError());
#ifdef __ANDROID__
    surface_window = first;
#endif
    pick_device();
    create_device();
    vk_exec_init();
    vk_shaders_init();
    vk_low_hud_init();  // ([Upscaler] LowEnd: low_hud.c)
    create_swapchain();
#ifdef MHGU_DUAL_SCREEN
    // ([Dual Screen] SecondDisplay: the bottom screen on Android's second display, second_display_android.c; or, test,
    // MHGU_BOTTOM_HUD_TEST: its picture saved in shots/ without one)
    if (!bottom_hud_test_init()) second_display_apply();
#endif
    atexit(exit_handler);
    SDL_SetAtomicInt(&vk_up, 1);
}

// ================================================================== loading screen
// From backend_init until the game presents its first frame (its own start-up, then the first programs of the shader
// prewarm: seconds of a black window, more on a first run or a slow PC) a thread of its own presents the window image
// with the overlay's loading indicator (runtime/overlay.cpp overlay_loading), about 30 times a second, between the
// game's submissions (under the Vulkan lock; backend_execute submits all it records). Its frames are not counted as
// the game's (g_frames: MHGU_SHOT_AT, the control file's frame counts). MHGU_NO_LOADING_SCREEN=1: none.
static void *loading_thread(void *arg) {
    (void)arg;
    while (!SDL_GetAtomicInt(&vk_up)) SDL_Delay(20);  // (Android: the game's thread starts the renderer)
    uint64_t t0 = plat_now_ns();
    int n = 0;
    for (;;) {
        vk_lock();
        bool game = g_frames != 0;
        if (!game && frame_acquire()) {
            frame_begin_pass(false);
            OverlayTarget ot = {g_vk.inst, g_vk.phys, g_vk.dev, g_vk.qfam, g_vk.queue, g_vk.pcache, sc_pass,
                                g_vk.sc_extent.width, g_vk.sc_extent.height};
            overlay_loading(vk_cmd(), &ot);
            frame_end(NULL,false);
            n++;
        }
        vk_unlock();
        if (game) break;
        SDL_Delay(33);
    }
    LOG("[vk] loading screen: %d frames, %.1f s until the game's first\n", n, (plat_now_ns() - t0) / 1e9);
    return NULL;
}

void backend_loading_screen(void) {
    if (!g_config.loading_indicator || getenv("MHGU_NO_LOADING_SCREEN")) return;  // ([Performance] LoadingIndicator)
    pthread_t t;
    if (pthread_create(&t, NULL, loading_thread, NULL) == 0) pthread_detach(t);
}
