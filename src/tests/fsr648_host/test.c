// Windows GPU smoke test of the same GPU-only recorder and embedded model.
// The pthread shim is single-threaded and only valid because NPU is disabled.
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <time.h>
#define XTH_FSR_GPU_TEST 1
#define _Atomic
#define CLOCK_MONOTONIC 0
#define clock_gettime(c,t) timespec_get(t,TIME_UTC)
#define __ATOMIC_ACQUIRE 0
#define __ATOMIC_RELEASE 0
#define __atomic_load_n(p,o) (*(p))
#define __atomic_store_n(p,v,o) (*(p)=(v))
#include "../../third_party/fsr412_lite/fsr412_lite.c"
#include "../../third_party/fsr412_lite/qnn_disabled.c"
static uint64_t seq=1,done=0;
uint64_t vka_rp_fence(void){return seq;}
uint64_t vka_done(void){return done;}
void vka_after(uint64_t s,void(*fn)(void*),void*a){assert(!"NPU path entered in GPU-only test");}
static int errors;
static VKAPI_ATTR VkBool32 VKAPI_CALL debug(VkDebugUtilsMessageSeverityFlagBitsEXT severity,VkDebugUtilsMessageTypeFlagsEXT ty,const VkDebugUtilsMessengerCallbackDataEXT*d,void*p){
 if(severity&VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT){errors++;fprintf(stderr,"VALIDATION %s\n",d->pMessage);}return VK_FALSE;
}
#define OK(x) do{VkResult res=(x);if(res){fprintf(stderr,"%s => %d\n",#x,res);exit(2);}}while(0)
static float half(uint16_t x){int e=(x>>10)&31;float v=e?ldexpf((x&1023)+1024,e-25):ldexpf(x&1023,-24);return x&32768?-v:v;}
#include "../../runtime/nvn/vulkan/fsr_canvas648.h"
#ifndef XTH_SOURCE_W
#define XTH_SOURCE_W 1266
#define XTH_SOURCE_H 576
#endif
static VkPipeline adapter_pipe(VkDevice dev,VkPipelineLayout layout,const char *path){
 FILE *f=fopen(path,"rb");if(!f){char backup[512];snprintf(backup,sizeof backup,"../%s",path);f=fopen(backup,"rb");}assert(f);fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);uint32_t *words=malloc(n);assert(fread(words,1,n,f)==n);fclose(f);
 VkShaderModuleCreateInfo mi={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=n,.pCode=words};VkShaderModule sm;OK(vkCreateShaderModule(dev,&mi,NULL,&sm));free(words);
 VkComputePipelineCreateInfo pi={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=sm,.pName="main"},.layout=layout};VkPipeline p;OK(vkCreateComputePipelines(dev,0,1,&pi,NULL,&p));vkDestroyShaderModule(dev,sm,NULL);return p;
}
int main(void){
 const char *layer="VK_LAYER_KHRONOS_validation",*ext="VK_EXT_debug_utils";
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="Xth FSR GPU test",.apiVersion=VK_API_VERSION_1_3};
 VkInstanceCreateInfo ic={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledLayerCount=1,.ppEnabledLayerNames=&layer,.enabledExtensionCount=1,.ppEnabledExtensionNames=&ext};
 VkInstance inst;OK(vkCreateInstance(&ic,NULL,&inst));
 VkDebugUtilsMessengerCreateInfoEXT dc={.sType=VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,.messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,.messageType=7,.pfnUserCallback=debug};
 VkDebugUtilsMessengerEXT messenger;PFN_vkCreateDebugUtilsMessengerEXT create_debug=(PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(inst,"vkCreateDebugUtilsMessengerEXT");OK(create_debug(inst,&dc,NULL,&messenger));
 uint32_t np=4;VkPhysicalDevice pd[4];OK(vkEnumeratePhysicalDevices(inst,&np,pd));
 VkPhysicalDeviceProperties props;vkGetPhysicalDeviceProperties(pd[0],&props);printf("GPU %s\n",props.deviceName);
 VkPhysicalDeviceSubgroupProperties sg={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SUBGROUP_PROPERTIES};
 VkPhysicalDeviceProperties2 p2={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,.pNext=&sg};vkGetPhysicalDeviceProperties2(pd[0],&p2);
 VkPhysicalDeviceShaderIntegerDotProductFeatures dot={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_SHADER_INTEGER_DOT_PRODUCT_FEATURES};
 VkPhysicalDeviceVulkan12Features f12={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,.pNext=&dot};
 VkPhysicalDeviceFeatures2 feats={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&f12};vkGetPhysicalDeviceFeatures2(pd[0],&feats);
 assert(f12.shaderFloat16&&dot.shaderIntegerDotProduct&&feats.features.shaderStorageImageWriteWithoutFormat);
 printf("features fp16=%d dot=%d quad=%d allStages=%d\n",f12.shaderFloat16,dot.shaderIntegerDotProduct,!!(sg.supportedOperations&VK_SUBGROUP_FEATURE_QUAD_BIT),sg.quadOperationsInAllStages);
 uint32_t nq=32,qfam=~0u;VkQueueFamilyProperties qp[32];vkGetPhysicalDeviceQueueFamilyProperties(pd[0],&nq,qp);
 for(uint32_t i=0;i<nq;i++)if(qp[i].queueFlags&VK_QUEUE_COMPUTE_BIT){qfam=i;break;}
 float priority=1;VkDeviceQueueCreateInfo qc={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=qfam,.queueCount=1,.pQueuePriorities=&priority};
 // Only enable features the recorder needs, matching the Android adapter.
 memset(&feats.features,0,sizeof feats.features);feats.features.shaderStorageImageWriteWithoutFormat=1;
 memset(&f12,0,sizeof f12);f12.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES;f12.shaderFloat16=1;f12.pNext=&dot;
 VkDeviceCreateInfo devc={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=&feats,.queueCreateInfoCount=1,.pQueueCreateInfos=&qc};
 VkDevice dev;OK(vkCreateDevice(pd[0],&devc,NULL,&dev));VkQueue queue;vkGetDeviceQueue(dev,qfam,0,&queue);
 WlVkDispatch d={0};d.instance=inst;d.phys_dev=pd[0];d.device=dev;d.graphics_qf=qfam;d.has_f16=d.has_int_dot=d.has_compute_derivs=1;
#define I(n) d.n=(PFN_vk##n)vkGetInstanceProcAddr(inst,"vk" #n)
#define D(n) d.n=(PFN_vk##n)vkGetDeviceProcAddr(dev,"vk" #n)
 I(GetPhysicalDeviceProperties);I(GetPhysicalDeviceProperties2);I(GetPhysicalDeviceMemoryProperties);I(GetPhysicalDeviceFormatProperties);I(GetPhysicalDeviceQueueFamilyProperties);d.GetDeviceProcAddr=vkGetDeviceProcAddr;
 D(CreateBuffer);D(DestroyBuffer);D(GetBufferMemoryRequirements);D(BindBufferMemory);D(AllocateMemory);D(FreeMemory);D(MapMemory);D(UnmapMemory);
 D(CreateImage);D(DestroyImage);D(GetImageMemoryRequirements);D(BindImageMemory);D(CreateImageView);D(DestroyImageView);D(CreateSampler);D(DestroySampler);
 D(CreateShaderModule);D(DestroyShaderModule);D(CreateDescriptorSetLayout);D(DestroyDescriptorSetLayout);D(CreateDescriptorPool);D(DestroyDescriptorPool);
 D(AllocateDescriptorSets);D(UpdateDescriptorSets);D(CmdBindDescriptorSets);D(CreatePipelineLayout);D(DestroyPipelineLayout);D(CreateComputePipelines);D(DestroyPipeline);
 D(CmdBindPipeline);D(CmdPushConstants);D(CmdDispatch);D(CmdPipelineBarrier);D(CmdClearColorImage);D(CmdFillBuffer);D(CmdCopyBuffer);D(CmdBlitImage);D(CmdCopyImage);
 WlFsr412Lite *core=wl_fsr412_lite_create(&d,"embedded","off",0,0);assert(wl_fsr412_lite_is_gpu_ready(core));
 L4Img images[4]={0};VkFormat formats[]={VK_FORMAT_R16G16B16A16_SFLOAT,VK_FORMAT_R32_SFLOAT,VK_FORMAT_R16G16_SFLOAT,VK_FORMAT_R16G16B16A16_SFLOAT};
 for(int i=0;i<4;i++)assert(l4_make_img(&d,&images[i],i==3?1920:1280,i==3?1080:720,formats[i],VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT));
 L4Buf rb={0};assert(l4_make_buf(&d,&rb,1920*1080*8,VK_BUFFER_USAGE_TRANSFER_DST_BIT,1));
 VkCommandPoolCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=qfam};VkCommandPool pool;OK(vkCreateCommandPool(dev,&pc,NULL,&pool));
 VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};VkCommandBuffer cb;OK(vkAllocateCommandBuffers(dev,&ca,&cb));
 float values[6]={0.0f,1.0f,0.25f,0.75f,0.125f,0.5f},means[6];
 for(int frame=0;frame<6;frame++){
  OK(vkResetCommandBuffer(cb,0));VkCommandBufferBeginInfo bi={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};OK(vkBeginCommandBuffer(cb,&bi));
  VkImageSubresourceRange range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
  for(int i=0;i<4;i++){
   if(!frame)l4_img_bar_asp(&d,cb,images[i].img,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
   VkClearColorValue clear={.float32={i==0?values[frame]:i==1?.5f:0,i==0?values[frame]:0,i==0?values[frame]:0,1}};
   vkCmdClearColorImage(cb,images[i].img,VK_IMAGE_LAYOUT_GENERAL,&clear,1,&range);
  }
  l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
  WlFsr4FrameDesc fd={0};fd.seq=seq;fd.render_w=1280;fd.render_h=720;fd.output_w=1920;fd.output_h=1080;fd.pre_exposure=fd.mv_scale_x=fd.mv_scale_y=1;fd.flags=WLFSR4_FLAG_COLOR_ONLY|WLFSR4_FLAG_RESET;
  WlFsr4ImageRef*refs[]={&fd.color,&fd.depth,&fd.motion,&fd.output};for(int i=0;i<4;i++)*refs[i]=(WlFsr4ImageRef){.vk_image=(uint64_t)images[i].img,.vk_view=(uint64_t)images[i].view,.vk_format=formats[i],.vk_layout=VK_IMAGE_LAYOUT_GENERAL,.width=images[i].w,.height=images[i].h,.aspect=VK_IMAGE_ASPECT_COLOR_BIT};
  const char *why=NULL;uint64_t dispatches=0;
  int rc=wl_fsr412_lite_dispatch(core,cb,&fd,images[0].img,formats[0],1280,720,images[1].img,formats[1],images[2].img,formats[2],VK_NULL_HANDLE,VK_FORMAT_UNDEFINED,images[3].img,formats[3],VK_IMAGE_USAGE_STORAGE_BIT,1920,1080,0,0,NULL,NULL,NULL,&dispatches,&why);
  assert(rc==2);l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
  VkBufferImageCopy cp={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={1920,1080,1}};vkCmdCopyImageToBuffer(cb,images[3].img,VK_IMAGE_LAYOUT_GENERAL,rb.buf,1,&cp);
  l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_HOST_READ_BIT);
  OK(vkEndCommandBuffer(cb));VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cb};OK(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE));OK(vkQueueWaitIdle(queue));done=seq++;
  double sum=0;uint16_t*p=(uint16_t*)rb.mapped;for(int i=0;i<1920*1080;i+=101){float v=half(p[i*4]);assert(isfinite(v));sum+=v;}means[frame]=(float)(sum/((1920*1080+100)/101));printf("frame %d input %.3f output mean %.6f total dispatches %llu reason %s\n",frame,values[frame],means[frame],(unsigned long long)dispatches,why);
  assert(fabsf(means[frame]-values[frame])<0.15f);
 }

 // Execute the exact production decode + neural model + encode on a wide image.
 XthFsrCanvas canvas=xth_fsr_canvas648(XTH_SOURCE_W,XTH_SOURCE_H);assert(canvas.ow==1920&&canvas.oh==1080);
 for(int i=0;i<3;i++){l4_free_img(&d,&images[i]);assert(l4_make_img(&d,&images[i],XTH_SOURCE_W,XTH_SOURCE_H,formats[i],VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT));}
 L4Img source={0},encoded={0};L4Buf upload={0};
 assert(l4_make_img(&d,&source,XTH_SOURCE_W,XTH_SOURCE_H,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_SAMPLED_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT));
 assert(l4_make_img(&d,&encoded,canvas.ow,canvas.oh,VK_FORMAT_R8G8B8A8_UNORM,VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT));
 assert(l4_make_buf(&d,&upload,(uint64_t)XTH_SOURCE_W*XTH_SOURCE_H*4,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,1));
 for(int y=0;y<XTH_SOURCE_H;y++)for(int x=0;x<XTH_SOURCE_W;x++){uint8_t *p=(uint8_t*)upload.mapped+(y*XTH_SOURCE_W+x)*4;p[0]=(uint8_t)((x+.5)*255/XTH_SOURCE_W);p[1]=(uint8_t)((y+.5)*255/XTH_SOURCE_H);p[2]=64;p[3]=255;}
 VkDescriptorSetLayoutBinding bindings[2]={{.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT},{.binding=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT}};
 VkDescriptorSetLayoutCreateInfo dlc={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=bindings};VkDescriptorSetLayout dsl;OK(vkCreateDescriptorSetLayout(dev,&dlc,NULL,&dsl));
 VkPushConstantRange pushrange={VK_SHADER_STAGE_COMPUTE_BIT,0,20};VkPipelineLayoutCreateInfo plc={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&dsl,.pushConstantRangeCount=1,.pPushConstantRanges=&pushrange};VkPipelineLayout pl;OK(vkCreatePipelineLayout(dev,&plc,NULL,&pl));
 VkPipeline decoder=adapter_pipe(dev,pl,"../fsr648/decode.spv"),encoder=adapter_pipe(dev,pl,"../fsr648/encode.spv");
 VkDescriptorPoolSize sizes[2]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,2},{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,2}};VkDescriptorPoolCreateInfo poolinfo={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=2,.poolSizeCount=2,.pPoolSizes=sizes};VkDescriptorPool dp;OK(vkCreateDescriptorPool(dev,&poolinfo,NULL,&dp));
 VkDescriptorSetLayout layouts[2]={dsl,dsl};VkDescriptorSetAllocateInfo sai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=dp,.descriptorSetCount=2,.pSetLayouts=layouts};VkDescriptorSet sets[2];OK(vkAllocateDescriptorSets(dev,&sai,sets));
 VkSamplerCreateInfo samplerinfo={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.minFilter=VK_FILTER_LINEAR,.magFilter=VK_FILTER_LINEAR,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};VkSampler sampler;OK(vkCreateSampler(dev,&samplerinfo,NULL,&sampler));
 VkDescriptorImageInfo infos[4]={{sampler,source.view,VK_IMAGE_LAYOUT_GENERAL},{0,images[0].view,VK_IMAGE_LAYOUT_GENERAL},{sampler,images[3].view,VK_IMAGE_LAYOUT_GENERAL},{0,encoded.view,VK_IMAGE_LAYOUT_GENERAL}};
 VkWriteDescriptorSet writes[4]={0};for(int i=0;i<4;i++)writes[i]=(VkWriteDescriptorSet){.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=sets[i/2],.dstBinding=i%2,.descriptorCount=1,.descriptorType=i%2?VK_DESCRIPTOR_TYPE_STORAGE_IMAGE:VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&infos[i]};vkUpdateDescriptorSets(dev,4,writes,0,NULL);
 OK(vkResetCommandBuffer(cb,0));VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};OK(vkBeginCommandBuffer(cb,&begin));
 VkImageSubresourceRange fresh_range={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1};
 for(int i=0;i<3;i++){
  l4_img_bar_asp(&d,cb,images[i].img,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
  VkClearColorValue zero={0};vkCmdClearColorImage(cb,images[i].img,VK_IMAGE_LAYOUT_GENERAL,&zero,1,&fresh_range);
 }
 l4_img_bar_asp(&d,cb,source.img,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,0,VK_ACCESS_TRANSFER_WRITE_BIT);
 l4_img_bar_asp(&d,cb,encoded.img,VK_IMAGE_ASPECT_COLOR_BIT,VK_IMAGE_LAYOUT_UNDEFINED,VK_IMAGE_LAYOUT_GENERAL,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,0,VK_ACCESS_SHADER_WRITE_BIT);
 VkBufferImageCopy cp={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={XTH_SOURCE_W,XTH_SOURCE_H,1}};vkCmdCopyBufferToImage(cb,upload.buf,source.img,VK_IMAGE_LAYOUT_GENERAL,1,&cp);
 l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_ACCESS_MEMORY_WRITE_BIT|VK_ACCESS_MEMORY_READ_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
 struct{float rect[4];int linear;} push={{canvas.x,canvas.y,canvas.w,canvas.h},0};
 vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,decoder);vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&sets[0],0,NULL);vkCmdPushConstants(cb,pl,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof push,&push);vkCmdDispatch(cb,(XTH_SOURCE_W+7)/8,(XTH_SOURCE_H+7)/8,1);
 l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
 WlFsr4FrameDesc fd={0};fd.seq=seq;fd.render_w=XTH_SOURCE_W;fd.render_h=XTH_SOURCE_H;fd.output_w=1920;fd.output_h=1080;fd.pre_exposure=fd.mv_scale_x=fd.mv_scale_y=1;fd.flags=WLFSR4_FLAG_COLOR_ONLY;
 WlFsr4ImageRef *refs[]={&fd.color,&fd.depth,&fd.motion,&fd.output};for(int i=0;i<4;i++)*refs[i]=(WlFsr4ImageRef){.vk_image=(uint64_t)images[i].img,.vk_view=(uint64_t)images[i].view,.vk_format=formats[i],.vk_layout=VK_IMAGE_LAYOUT_GENERAL,.width=images[i].w,.height=images[i].h,.aspect=VK_IMAGE_ASPECT_COLOR_BIT};
 const char *reason=NULL;assert(wl_fsr412_lite_dispatch(core,cb,&fd,images[0].img,formats[0],XTH_SOURCE_W,XTH_SOURCE_H,images[1].img,formats[1],images[2].img,formats[2],VK_NULL_HANDLE,VK_FORMAT_UNDEFINED,images[3].img,formats[3],VK_IMAGE_USAGE_STORAGE_BIT,1920,1080,0,0,NULL,NULL,NULL,NULL,&reason)==2);
 l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_SHADER_READ_BIT|VK_ACCESS_SHADER_WRITE_BIT);
 push.rect[0]=push.rect[1]=0;push.rect[2]=1920;push.rect[3]=1080;push.linear=1;
 vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,encoder);vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&sets[1],0,NULL);vkCmdPushConstants(cb,pl,VK_SHADER_STAGE_COMPUTE_BIT,0,sizeof push,&push);vkCmdDispatch(cb,(canvas.ow+7)/8,(canvas.oh+7)/8,1);
 l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_ACCESS_SHADER_WRITE_BIT,VK_ACCESS_TRANSFER_READ_BIT);
 cp.imageExtent=(VkExtent3D){canvas.ow,canvas.oh,1};vkCmdCopyImageToBuffer(cb,encoded.img,VK_IMAGE_LAYOUT_GENERAL,rb.buf,1,&cp);
 l4_mem_bar(&d,cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,VK_ACCESS_TRANSFER_WRITE_BIT,VK_ACCESS_HOST_READ_BIT);OK(vkEndCommandBuffer(cb));VkSubmitInfo submit={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cb};OK(vkQueueSubmit(queue,1,&submit,VK_NULL_HANDLE));OK(vkQueueWaitIdle(queue));done=seq++;
 for(int iy=0;iy<2;iy++)for(int ix=0;ix<2;ix++){float u=ix?.9f:.1f,v=iy?.9f:.1f;int x=(int)(canvas.ow*u),y=(int)(canvas.oh*v);uint8_t *p=(uint8_t*)rb.mapped+(y*canvas.ow+x)*4;printf("wide sample %.1f %.1f output %.3f %.3f %.3f\n",u,v,p[0]/255.f,p[1]/255.f,p[2]/255.f);assert(fabsf(p[0]/255.f-u)<.08f&&fabsf(p[1]/255.f-v)<.08f&&fabsf(p[2]/255.f-.25f)<.08f&&p[3]==255);}
 vkDestroyDescriptorPool(dev,dp,NULL);vkDestroySampler(dev,sampler,NULL);vkDestroyPipeline(dev,decoder,NULL);vkDestroyPipeline(dev,encoder,NULL);vkDestroyPipelineLayout(dev,pl,NULL);vkDestroyDescriptorSetLayout(dev,dsl,NULL);l4_free_img(&d,&source);l4_free_img(&d,&encoded);l4_free_buf(&d,&upload);
 printf("PASS direct actual-size decode + neural model + encode %dx%d to 1920x1080, four spatial samples\n",XTH_SOURCE_W,XTH_SOURCE_H);
 assert(means[1]>means[0]+.5f);wl_fsr412_lite_destroy(core);for(int i=0;i<4;i++)l4_free_img(&d,&images[i]);l4_free_buf(&d,&rb);
 vkDestroyCommandPool(dev,pool,NULL);vkDestroyDevice(dev,NULL);
 ((PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(inst,"vkDestroyDebugUtilsMessengerEXT"))(inst,messenger,NULL);vkDestroyInstance(inst,NULL);
 printf("validation_errors=%d\n",errors);assert(!errors);puts("PASS real GPU 6-frame model execution, finite output, changed input reflected, Vulkan validation");return 0;
}

