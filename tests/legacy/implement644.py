from pathlib import Path
import re
r=Path('xth644_npu');a=r/'src/third_party/fsr412_lite';up=Path('fsr41_compatibility_audit/android_emulators/asterwake')
old=(a/'fsr412_lite.c').read_text();s=(up/'dm__gfx__vk_android__fsr4npu__fsr412_lite.c').read_text()
s=s.replace('#include "fsr4_qnn.h"','#define NX_NPU_API_ONLY\n#include "fsr4_qnn.h"\n#include "embedded_assets.h"').replace('#define L4_TAG "FSR412Lite"','#define L4_TAG "Xth"')
b=old[old.index('static uint8_t *l4_read_file('):old.index('static VkPipeline l4_load_pipe(')]
s=s[:s.index('static uint8_t *l4_read_file(')]+b+s[s.index('static VkPipeline l4_load_pipe('):]
# These optional workers are excluded only in the Windows GPU test, never Android production.
start=s.index('static void *l4_npu_init_worker(');end=s.index('static void l4_free_npu_scratch(')
w=s[start:end]
start2=w.index('static void wl_fsr4_pin_worker_non_prime(');end2=w.index('static void *l4_npu_exec_worker(')
w=w[:start2]+'static void wl_fsr4_pin_worker_non_prime(const char *name) { (void)name; }\n\n'+w[end2:]
w=w.replace('    const uint64_t in_offs[2]  = {','    extern int xth_fsr_npu_directory(char *, size_t);\n    if (!xth_fsr_npu_directory(c->dir, sizeof c->dir)) {\n        snprintf(c->npu_fail_reason, sizeof c->npu_fail_reason, "device or payload unavailable");\n        __atomic_store_n(&c->npu_init_state, -1, __ATOMIC_RELEASE);\n        return NULL;\n    }\n    const uint64_t in_offs[2]  = {')
s=s[:start]+'#ifndef XTH_FSR_GPU_TEST\n'+w+'#else\nstatic void *l4_npu_init_worker(void *a) { return NULL; }\nstatic void *l4_npu_exec_worker(void *a) { return NULL; }\n#endif\n\n'+s[end:]
s=s.replace('pthread_cond_clockwait(&c->npu_cv, &c->npu_mu, CLOCK_MONOTONIC, &dl)','pthread_cond_timedwait(&c->npu_cv, &c->npu_mu, &dl)').replace('pthread_cond_clockwait(&c->npu_done_cv, &c->npu_mu, CLOCK_MONOTONIC, &dl)','pthread_cond_timedwait(&c->npu_done_cv, &c->npu_mu, &dl)')
s=s.replace('    pthread_cond_init(&c->npu_cv, NULL);\n    pthread_cond_init(&c->npu_done_cv, NULL);','''#ifndef XTH_FSR_GPU_TEST
    pthread_condattr_t ca;
    pthread_condattr_init(&ca);
    pthread_condattr_setclock(&ca, CLOCK_MONOTONIC);
    pthread_cond_init(&c->npu_cv, &ca);
    pthread_cond_init(&c->npu_done_cv, &ca);
    pthread_condattr_destroy(&ca);
#else
    pthread_cond_init(&c->npu_cv, NULL);
    pthread_cond_init(&c->npu_done_cv, NULL);
#endif''')
s=s.replace('int wl_fsr412_lite_prepare_npu(WlFsr412Lite *c) {','int wl_fsr412_lite_prepare_npu(WlFsr412Lite *c) {\n#ifdef XTH_FSR_GPU_TEST\n    return 0;\n#endif')
s+='''
// Called by the renderer before destroy. Do not block a frame on graph compilation or inference.
int wl_fsr412_lite_quiescent(WlFsr412Lite *c) {
    if (!c) return 1;
    if (__atomic_load_n(&c->npu_init_state, __ATOMIC_ACQUIRE) == 1) return 0;
    pthread_mutex_lock(&c->npu_mu);
    int ready = c->npu_q_head == c->npu_q_tail;
    for (int i=0;i<2;i++) if (c->npu_slot_submitted[i] && !c->results[i].done) ready=0;
    pthread_mutex_unlock(&c->npu_mu);
    return ready;
}
'''
(a/'fsr412_lite.c').write_text(s,encoding='utf8')
s=(up/'dm__gfx__vk_android__fsr4npu__fsr4_qnn.c').read_text().replace('#define F4_TAG "FSR4NPU"','#define F4_TAG "Xth"')
(a/'fsr4_qnn.c').write_text(s,encoding='utf8')
p=a/'fsr412_lite.h';s=p.read_text();s+='\nint wl_fsr412_lite_quiescent(WlFsr412Lite *ctx);\n';p.write_text(s)
p=r/'src/native/CMakeLists.txt';s=p.read_text().replace('${S}/third_party/fsr412_lite/qnn_disabled.c','${S}/third_party/fsr412_lite/fsr4_qnn.c');p.write_text(s)
p=r/'src/tests/fsr643_host/test.c';s=p.read_text().replace('#define _Atomic','#define XTH_FSR_GPU_TEST 1\n#define _Atomic');p.write_text(s)
p=r/'src/tests/fsr643_host/pthread.h';s=p.read_text()+'\n#define pthread_cond_timedwait(...) 110\n';p.write_text(s)
# Config persistence, atomic live values, reset and dirty detection.
p=r/'src/runtime/config.h';s=p.read_text().replace('    int fsr41_lite;', '    int fsr41_npu;\n    int lsfg;\n    int fsr41_lite;').replace('int config_live_fsr41_lite(void);','int config_live_fsr41_lite(void);\nint config_live_fsr41_npu(void);\nint config_live_lsfg(void);\nvoid vk_lsfg_status(char *out, int size);\nvoid vk_lsfg_import(void);');p.write_text(s)
p=r/'src/runtime/config.c';s=p.read_text().replace('    .fsr41_lite = 0,','    .fsr41_npu = 0, \\\n    .lsfg = 0, \\\n    .fsr41_lite = 0,').replace('    ON_OFF("Display", "FSR41Lite", fsr41_lite, false),','    ON_OFF("Display", "FSR41Lite", fsr41_lite, false),\n    ON_OFF("Display", "FSR41Npu", fsr41_npu, false),\n    ON_OFF("Display", "LSFG", lsfg, false),');p.write_text(s)
p=r/'src/runtime/config_store.c';s=p.read_text().replace('live_fsr41_lite,','live_fsr41_lite, live_fsr41_npu, live_lsfg,').replace('    if (all || c->fsr41_lite != saved.fsr41_lite)', '    if (all || c->fsr41_npu != saved.fsr41_npu) SDL_SetAtomicInt(&live_fsr41_npu, c->fsr41_npu);\n    if (all || c->lsfg != saved.lsfg) SDL_SetAtomicInt(&live_lsfg, c->lsfg);\n    if (all || c->fsr41_lite != saved.fsr41_lite)').replace('int config_live_fsr41_lite(void)', 'int config_live_fsr41_npu(void) { return SDL_GetAtomicInt(&live_fsr41_npu); }\nint config_live_lsfg(void) { return SDL_GetAtomicInt(&live_lsfg); }\nint config_live_fsr41_lite(void)');p.write_text(s)
p=r/'src/runtime/settings_panel.cpp';s=p.read_text().replace('    SAME(fsr41_lite);','    SAME(fsr41_lite);\n    SAME(fsr41_npu);\n    SAME(lsfg);').replace('        c.fsr41_lite = f.fsr41_lite;','        c.fsr41_lite = f.fsr41_lite;\n        c.fsr41_npu = f.fsr41_npu;\n        c.lsfg = f.lsfg;').replace('不含插帧或 NPU。','NPU 超分与 LSFG 插帧使用下方独立开关。')
needle='        aspect_rows(r);  //'
pos=s.index(needle,s.index('add_bool(r, "fsr41lite"'))
s=s[:pos]+'''        add_bool(r, "fsr41npu", "FSR Lite 使用 NPU（实验）", &c.fsr41_npu, ini("FSR41Npu"));
        r.back().help = "默认关闭，需要同时开启 FSR 4.1.2 Lite。仅适用于兼容的高通 Hexagon HTP 和固件。首次后台编译模型期间继续使用 GPU，失败自动回退 GPU。仅消费完成的推理结果时报告 NPU 已参与输出。可能增加一帧延迟、内存和功耗，未保证提速。不会修改系统权限、安装激活工具或重启。AYN 设备暂不尝试启动 DSP。";
        { char state[256]; vk_fsr41_status(state, sizeof state); r.back().help += "\\n当前状态　"; r.back().help += state; }
        add_bool(r, "lsfg", "LSFG 2× 插帧（实验）", &c.lsfg, ini("LSFG"));
        r.back().help = "使用玩家自行导入的 Lossless.dll 中的模型，在两个游戏画面之间生成一个中间画面。默认关闭，固定性能模式与 50% 光流分辨率。增加显示帧数，不提高游戏逻辑帧率。需要兼容 GPU 和高于游戏帧率的屏幕刷新率。可能增加延迟、发热及 HUD 变形。HDR 暂不支持，Xth 触控覆盖层不参与插帧。可与 NPU 超分同时开启，实际性能需要真机验证。";
        { char state[256]; vk_lsfg_status(state, sizeof state); r.back().help += "\\n当前状态　"; r.back().help += state; }
#ifdef __ANDROID__
        action(r, "lsfg.import", "导入 Lossless.dll", []() { vk_lsfg_import(); });
        r.back().help = "选择你拥有使用权的 Lossless Scaling 的 Lossless.dll。仅复制和读取着色器资源，不执行 DLL 中的程序。原文件不会被修改。文件不随 APK 或源码包分发，导入后无需重启游戏。";
#endif
'''+s[pos:];p.write_text(s,encoding='utf8')
print('native core and settings ready')
