// SPDX-License-Identifier: GPL-3.0-or-later
#include "vk.h"
#include "latency647.h"
#include "../../platform.h"
#include "../../../third_party/lsfg/lsfg_backend.h"
#include "../../../third_party/lsfg/lsfg.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_system.h>
#include <jni.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <pthread.h>
#include <string.h>
#include <math.h>
XthLsfgVk g_lsfg_vk;
uint64_t now_ns(void) {return plat_now_ns();}
void xth_lsfg_log(const char *fmt,...) {
    char s[512];va_list args;va_start(args,fmt);vsnprintf(s,sizeof s,fmt,args);va_end(args);LOG("[Xth] LSFG %s\n",s);
}
uint32_t xth_lsfg_mem_type(uint32_t bits,VkMemoryPropertyFlags req,VkMemoryPropertyFlags pref) {
    VkPhysicalDeviceMemoryProperties p;vkGetPhysicalDeviceMemoryProperties(g_vk.phys,&p);
    for(uint32_t i=0;i<p.memoryTypeCount;i++)if((bits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&req)==req)return i;
    return UINT32_MAX;
}
VkResult xth_lsfg_alloc_image(VkImage image,const VkMemoryRequirements *mr,void **out) {
    (void)mr;
    VmaAllocationCreateInfo ci={.usage=VMA_MEMORY_USAGE_GPU_ONLY};VmaAllocation alloc=NULL;
    VkResult r=vmaAllocateMemoryForImage(g_vk.vma,image,&ci,&alloc,NULL);
    if(r==VK_SUCCESS)r=vmaBindImageMemory(g_vk.vma,alloc,image);
    if(r!=VK_SUCCESS){if(alloc)vmaFreeMemory(g_vk.vma,alloc);return r;}
    *out=alloc;return VK_SUCCESS;
}
void xth_lsfg_free_image(void *p) {if(p)vmaFreeMemory(g_vk.vma,p);}
VkCommandBuffer xth_lsfg_cmd(void) {return vk_cmd();}
static pthread_mutex_t parser_mu=PTHREAD_MUTEX_INITIALIZER,ls_status_mu=PTHREAD_MUTEX_INITIALIZER;
static _Atomic unsigned import_epoch;
static char ls_status[256]="关闭";
static void lsstate(const char *s) {
    pthread_mutex_lock(&ls_status_mu);
    if(strcmp(ls_status,s)) {
        snprintf(ls_status,sizeof ls_status,"%s",s);
        if(strncmp(s,"LSFG 2×",strlen("LSFG 2×")))LOG("[Xth] LSFG status %s\n",s);
    }
    pthread_mutex_unlock(&ls_status_mu);
}
void vk_lsfg_status(char *out,int size) {if(out&&size>0){pthread_mutex_lock(&ls_status_mu);snprintf(out,size,"%s",ls_status);pthread_mutex_unlock(&ls_status_mu);}}
JNIEXPORT jint JNICALL Java_com_mhgu_xth_GameActivity_nativeValidateLossless(JNIEnv *env,jclass c,jstring path) {
    const char *p=(*env)->GetStringUTFChars(env,path,NULL);if(!p)return LSFG_UNREADABLE;
    pthread_mutex_lock(&parser_mu);int rc=lsfg_dll_validate(p);pthread_mutex_unlock(&parser_mu);
    (*env)->ReleaseStringUTFChars(env,path,p);return rc;
}
JNIEXPORT void JNICALL Java_com_mhgu_xth_GameActivity_nativeLosslessImported(JNIEnv *e,jclass c) {atomic_fetch_add(&import_epoch,1);}
static struct {
    lsfg_modules mods;lsfg_chain *chain;
    TexBackend out,input[2];VkImageView output_view;
    VkDescriptorSetLayout ds;VkPipelineLayout layout;VkPipeline convert;
    uint64_t last_seq,count,interval,last_frame,sample_t,real,extra;
    double real_fps,extra_fps;
    unsigned epoch;int attempted;
    uint32_t w,h,source_w,source_h;int high;
} ls;
static void lsdrop(void) {
    // Caller has checked the last GPU submission. No hidden GPU or inference waits.
    vk_views_forget(&ls.input[0]);vk_views_forget(&ls.input[1]);
    if(ls.chain)lsfg_chain_free(ls.chain);
    lsfg_shutdown();
    if(ls.output_view)vkDestroyImageView(g_vk.dev,ls.output_view,NULL);
    if(ls.out.image){vk_views_forget(&ls.out);vk_defer_image(ls.out.image,ls.out.mem);}
    if(ls.convert)vkDestroyPipeline(g_vk.dev,ls.convert,NULL);
    if(ls.layout)vkDestroyPipelineLayout(g_vk.dev,ls.layout,NULL);
    if(ls.ds)vkDestroyDescriptorSetLayout(g_vk.dev,ls.ds,NULL);
    lsfg_modules_free(&ls.mods);memset(&ls,0,sizeof ls);
}
static VkImageView lsview(TexBackend *b) {
    return vk_image_view(b,VK_IMAGE_VIEW_TYPE_2D,b->format,0,1,0,1,(VkComponentMapping){0},VK_IMAGE_ASPECT_COLOR_BIT);
}
static void texmeta(TexBackend *b,VkImage image,uint32_t w,uint32_t h) {
    b->image=image;b->width=w;b->height=h;b->format=VK_FORMAT_R8G8B8A8_UNORM;b->base_type=VK_IMAGE_VIEW_TYPE_2D;
    b->depth=b->layers=b->levels=b->samples=1;b->aspect=VK_IMAGE_ASPECT_COLOR_BIT;b->uploaded=true;
}
static bool lsinit(uint32_t source_w,uint32_t source_h,XthLsfgSize647 size) {
    uint32_t w=size.w,h=size.h;ls.source_w=source_w;ls.source_h=source_h;ls.high=size.high;
    ls.attempted=1;ls.epoch=atomic_load(&import_epoch);ls.w=w;ls.h=h;
    g_lsfg_vk=(XthLsfgVk){g_vk.dev,g_vk.phys,g_vk.props,g_vk.pcache};
    char path[1200];snprintf(path,sizeof path,"%s/Lossless.dll",SDL_GetAndroidInternalStoragePath());
    pthread_mutex_lock(&parser_mu);int rc=lsfg_dll_load(path,&ls.mods);pthread_mutex_unlock(&parser_mu);
    if(rc){lsstate(lsfg_status_name(rc));return false;}
    VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=VK_FORMAT_R8G8B8A8_UNORM,
        .extent={w,h,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,
        .usage=VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT};
    VmaAllocationCreateInfo ai={.usage=VMA_MEMORY_USAGE_GPU_ONLY};VkImage im;
    if(vmaCreateImage(g_vk.vma,&ci,&ai,&im,&ls.out.mem,NULL)!=VK_SUCCESS){lsstate("显存不足，保持原画面");return false;}
    texmeta(&ls.out,im,w,h);vk_image_init_layout(vk_cmd(),im,VK_IMAGE_ASPECT_COLOR_BIT);
    VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=im,.viewType=VK_IMAGE_VIEW_TYPE_2D,
        .format=VK_FORMAT_R8G8B8A8_UNORM,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};
    if(vkCreateImageView(g_vk.dev,&vi,NULL,&ls.output_view)!=VK_SUCCESS){lsstate("插帧输出视图创建失败");return false;}
    VkImage outs[LSFG_MAX_GENERATIONS]={im};VkImageView views[LSFG_MAX_GENERATIONS]={ls.output_view};
    float flow=fminf(.5f,fminf((float)size.flow_w/(float)w,(float)size.flow_h/(float)h));
    LOG("[Xth] LSFG intermediate %ux%u from %ux%u high_refresh=%d, original real frame preserved, flow scale %.4f, flow %ux%u\n",w,h,source_w,source_h,size.high,flow,(unsigned)(w*flow),(unsigned)(h*flow));
    ls.chain=lsfg_chain_new(&ls.mods,(VkExtent2D){w,h},flow,1,0,outs,views);
    if(!ls.chain){lsstate("插帧模型创建失败，保持原画面");return false;}
    for(int i=0;i<2;i++)texmeta(&ls.input[i],lsfg_chain_input(ls.chain,i),w,h);
    VkDescriptorSetLayoutBinding bindings[2]={
        {.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT},
        {.binding=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT}};
    VkDescriptorSetLayoutCreateInfo di={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};
    if(vkCreateDescriptorSetLayout(g_vk.dev,&di,NULL,&ls.ds)!=VK_SUCCESS){lsstate("插帧描述符布局创建失败");return false;}
    VkPushConstantRange push={VK_SHADER_STAGE_COMPUTE_BIT,0,4};
    VkPipelineLayoutCreateInfo pi={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&ls.ds,.pushConstantRangeCount=1,.pPushConstantRanges=&push};
    if(vkCreatePipelineLayout(g_vk.dev,&pi,NULL,&ls.layout)!=VK_SUCCESS){lsstate("插帧转换布局创建失败");return false;}
    const char *source="#version 450\nlayout(local_size_x=8,local_size_y=8)in;layout(binding=0)uniform sampler2D src;"
        "layout(rgba8,binding=1)writeonly uniform image2D dst;layout(push_constant)uniform P{int srgb;}pc;"
        "void main(){ivec2 p=ivec2(gl_GlobalInvocationID.xy);if(any(greaterThanEqual(p,imageSize(dst))))return;"
        "vec4 v=textureLod(src,(vec2(p)+.5)/vec2(imageSize(dst)),0.);vec3 c=clamp(v.rgb,0.,1.);"
        "if(pc.srgb!=0)c=mix(c*12.92,1.055*pow(c,vec3(1./2.4))-.055,step(vec3(.0031308),c));imageStore(dst,p,vec4(c,1.));}";
    VkShaderModule module=vk_compile_glsl(source,STAGE_COMPUTE,"xth-lsfg-normalize");
    if(!module){lsstate("插帧颜色转换着色器编译失败");return false;}
    VkComputePipelineCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=module,.pName="main"},.layout=ls.layout};
    VkResult result=vkCreateComputePipelines(g_vk.dev,VK_NULL_HANDLE,1,&pc,NULL,&ls.convert);
    vkDestroyShaderModule(g_vk.dev,module,NULL);if(result!=VK_SUCCESS)lsstate("插帧颜色转换管线创建失败");return result==VK_SUCCESS;
}
TexBackend *vk_lsfg_record(TexBackend *src,bool hdr,TexBackend **current) {
    *current=NULL;
    if(!config_live_lsfg()) {
        config_set_lsfg_runtime(0);
        if(ls.attempted&&vk_completed_seq()>=ls.last_seq)lsdrop();
        lsstate(ls.attempted?"关闭，等待 GPU 完成后释放资源":"关闭");return NULL;
    }
    if(hdr){config_set_lsfg_runtime(0);lsstate("HDR 暂不支持插帧");ls.count=0;return NULL;}
    if(!g_vk.lsfg_caps){config_set_lsfg_runtime(0);char s[256];snprintf(s,sizeof s,"插帧未运行，GPU 能力不足，需 1024 线程、32×32 工作组、FP16、空描述符及图像格式支持；本机工作组 %u，尺寸 %u×%u",g_vk.props.limits.maxComputeWorkGroupInvocations,g_vk.props.limits.maxComputeWorkGroupSize[0],g_vk.props.limits.maxComputeWorkGroupSize[1]);lsstate(s);return NULL;}
    if(!src||src->width<426||src->height<240||src->width>4096||src->height>2160||src->width>g_vk.props.limits.maxImageDimension2D||src->height>g_vk.props.limits.maxImageDimension2D||src->samples!=1||src->layers!=1){
        config_set_lsfg_runtime(0);char s[256];snprintf(s,sizeof s,"插帧未运行，输入 %u×%u，支持 426×240 至 4096×2160 单层单采样",src?src->width:0,src?src->height:0);lsstate(s);ls.count=0;return NULL;
    }
    bool srgb=src->format==VK_FORMAT_R8G8B8A8_SRGB||src->format==VK_FORMAT_B8G8R8A8_SRGB;
    if(!srgb&&src->format!=VK_FORMAT_R8G8B8A8_UNORM&&src->format!=VK_FORMAT_B8G8R8A8_UNORM){config_set_lsfg_runtime(0);lsstate("当前颜色格式暂不支持");ls.count=0;return NULL;}
    XthLsfgSize647 size=xth_lsfg_size647(src->width,src->height,config_requested_fps(),config_display_hz());
    if(ls.attempted&&(ls.source_w!=src->width||ls.source_h!=src->height||ls.high!=size.high||ls.epoch!=atomic_load(&import_epoch))) {
        if(vk_completed_seq()<ls.last_seq){lsstate("等待旧画面完成后重新准备插帧");return NULL;}
        lsdrop();
    }
    if(!ls.attempted){ls.last_seq=vk_pending_seq();if(!lsinit(src->width,src->height,size)){config_set_lsfg_runtime(0);vk_external_compute_forget_state();return NULL;}}
    if(!ls.chain||!ls.convert){config_set_lsfg_runtime(0);return NULL;}
    config_set_lsfg_runtime(1);
    float display_hz=config_display_hz();
    if(display_hz<20 && g_vk.display_cycle_ns){display_hz=(float)(1e9/g_vk.display_cycle_ns);config_set_display_hz(display_hz);}
    if(display_hz>=20) {
        uint64_t cycle=(uint64_t)(1e9/display_hz);
        if(!g_vk.display_cycle_ns || fabs((double)cycle/g_vk.display_cycle_ns-1.0)>.02)g_vk.next_present_ns=0;
        g_vk.display_cycle_ns=cycle;
    }
    uint64_t now=plat_now_ns(),dt=ls.last_frame?now-ls.last_frame:0;ls.last_frame=now;
    if(dt>500000000ull){ls.count=0;ls.interval=0;}
    if(dt>=8000000ull&&dt<=100000000ull)ls.interval=ls.interval?(ls.interval*7+dt)/8:dt;
    if(ls.interval&&g_vk.display_cycle_ns&&ls.interval<g_vk.display_cycle_ns*18/10){char s[256];snprintf(s,sizeof s,"插帧暂停，屏幕约 %.0f Hz，刷新率余量不足，60 帧建议 120 Hz",1e9/g_vk.display_cycle_ns);lsstate(s);ls.count=0;return NULL;}
    ls.last_seq=vk_pending_seq();uint64_t count=ls.count++;
    TexBackend *dst=&ls.input[count%2];VkCommandBuffer cb=vk_cmd();vk_full_barrier(cb);
    VkDescriptorSet ds=vk_alloc_set(ls.ds);
    VkDescriptorImageInfo ii[2]={{vk_default_sampler(true),lsview(src),VK_IMAGE_LAYOUT_GENERAL},{VK_NULL_HANDLE,lsview(dst),VK_IMAGE_LAYOUT_GENERAL}};
    VkWriteDescriptorSet wr[2]={
        {.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=ds,.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&ii[0]},
        {.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=ds,.dstBinding=1,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,.pImageInfo=&ii[1]}};
    vkUpdateDescriptorSets(g_vk.dev,2,wr,0,NULL);vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,ls.convert);
    vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,ls.layout,0,1,&ds,0,NULL);int is_srgb=srgb;
    vkCmdPushConstants(cb,ls.layout,VK_SHADER_STAGE_COMPUTE_BIT,0,4,&is_srgb);vkCmdDispatch(cb,(ls.w+7)/8,(ls.h+7)/8,1);vk_full_barrier(cb);
    lsfg_chain_shared(ls.chain,cb,count);
    bool ready=count>=3 && ls.interval;
    if(ready)lsfg_chain_generate(ls.chain,cb,count,1,1);
    vk_full_barrier(cb);vk_external_compute_forget_state();*current=dst;
    char state[256];
    if(ready)snprintf(state,sizeof state,"LSFG 2×，游戏 %.1f 帧/秒，额外已提交 %.1f 帧/秒，%u×%u",ls.real_fps,ls.extra_fps,ls.w,ls.h);
    else snprintf(state,sizeof state,"模型已加载，画面预热中（尚未提交额外画面）");
    lsstate(state);return ready?&ls.out:NULL;
}
void vk_lsfg_mark_used(void){if(ls.chain)ls.last_seq=vk_pending_seq();}
uint64_t vk_lsfg_interval(void){return xth_lsfg_period647(config_live_fps());}
// Count completed presentation submissions on both synchronous and async paths.
static _Atomic uint64_t submitted720;
uint64_t vk_interpolation_submitted_frames(void){
    return atomic_load_explicit(&submitted720,memory_order_relaxed);
}
void vk_count_interpolation_present(bool generated) {
    if(!config_live_lsfg())return;
    atomic_fetch_add_explicit(&submitted720,1,memory_order_relaxed);
    if(generated)ls.extra++;else ls.real++;
    uint64_t now=plat_now_ns();if(!ls.sample_t)ls.sample_t=now;
    if(now-ls.sample_t>=1000000000ull) {
        double dt=(now-ls.sample_t)*1e-9;ls.real_fps=ls.real/dt;ls.extra_fps=ls.extra/dt;
        char reason[256];vk_lsfg_status(reason,sizeof reason);
        LOG("[Xth] LSFG game=%.1f submitted=%.1f generated=%.1f fps requested=%.1f base_cap=%.1f display=%.1fHz status=%s\n",ls.real_fps,ls.real_fps+ls.extra_fps,ls.extra_fps,config_requested_fps(),config_live_fps(),config_display_hz(),reason);
        ls.real=ls.extra=0;ls.sample_t=now;
    }
}
