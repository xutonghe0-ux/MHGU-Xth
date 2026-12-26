// SPDX-License-Identifier: GPL-3.0-or-later
// Executes the production LSFG chain on a desktop Vulkan GPU using a user-provided DLL.
#include <assert.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#include "../../third_party/lsfg/lsfg_backend.h"
#include "../../third_party/lsfg/lsfg.h"
XthLsfgVk g_lsfg_vk;
static VkCommandBuffer cb;
static VkQueue queue;
static int errors;
uint64_t now_ns(void){struct timespec t;timespec_get(&t,TIME_UTC);return (uint64_t)t.tv_sec*1000000000ull+t.tv_nsec;}
void xth_lsfg_log(const char *s,...){va_list a;va_start(a,s);vprintf(s,a);puts("");va_end(a);}
VkCommandBuffer xth_lsfg_cmd(void){return cb;}
#define OK(x) do{VkResult rc=(x);if(rc){fprintf(stderr,"%s returned %d\n",#x,rc);exit(2);}}while(0)
uint32_t xth_lsfg_mem_type(uint32_t bits,VkMemoryPropertyFlags req,VkMemoryPropertyFlags p){
 VkPhysicalDeviceMemoryProperties mem;vkGetPhysicalDeviceMemoryProperties(g_lsfg_vk.phys,&mem);
 for(uint32_t i=0;i<mem.memoryTypeCount;i++)if((bits&(1u<<i))&&(mem.memoryTypes[i].propertyFlags&req)==req)return i;
 return UINT32_MAX;
}
VkResult xth_lsfg_alloc_image(VkImage image,const VkMemoryRequirements *mr,void **out){
 VkDeviceMemory *p=malloc(sizeof *p);assert(p);
 VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=mr->size,.memoryTypeIndex=xth_lsfg_mem_type(mr->memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT,0)};
 VkResult r=vkAllocateMemory(g_lsfg_vk.dev,&ai,NULL,p);if(!r)r=vkBindImageMemory(g_lsfg_vk.dev,image,*p,0);
 if(r){free(p);return r;}*out=p;return VK_SUCCESS;
}
void xth_lsfg_free_image(void *p){if(p){vkFreeMemory(g_lsfg_vk.dev,*(VkDeviceMemory*)p,NULL);free(p);}}
static VKAPI_ATTR VkBool32 VKAPI_CALL debug(VkDebugUtilsMessageSeverityFlagBitsEXT s,VkDebugUtilsMessageTypeFlagsEXT t,const VkDebugUtilsMessengerCallbackDataEXT *d,void *u){if(s&VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT){errors++;fprintf(stderr,"VALIDATION %s\n",d->pMessage);}return VK_FALSE;}
static void barrier(void){VkMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_MEMORY_WRITE_BIT|VK_ACCESS_MEMORY_READ_BIT,.dstAccessMask=VK_ACCESS_MEMORY_WRITE_BIT|VK_ACCESS_MEMORY_READ_BIT};vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,1,&b,0,NULL,0,NULL);}
int main(int argc,char **argv){
 assert(argc==2);lsfg_modules mods;assert(lsfg_dll_load(argv[1],&mods)==LSFG_OK);printf("modules=%d quality=%d\n",mods.n,mods.quality);
 const char *layer="VK_LAYER_KHRONOS_validation",*ext="VK_EXT_debug_utils";
 VkApplicationInfo app={.sType=VK_STRUCTURE_TYPE_APPLICATION_INFO,.pApplicationName="Xth LSFG GPU test",.apiVersion=VK_API_VERSION_1_2};
 VkInstanceCreateInfo ic={.sType=VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,.pApplicationInfo=&app,.enabledLayerCount=1,.ppEnabledLayerNames=&layer,.enabledExtensionCount=1,.ppEnabledExtensionNames=&ext};
 VkInstance instance;OK(vkCreateInstance(&ic,NULL,&instance));
 VkDebugUtilsMessengerCreateInfoEXT dc={.sType=VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,.messageSeverity=VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,.messageType=7,.pfnUserCallback=debug};
 VkDebugUtilsMessengerEXT messenger;OK(((PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance,"vkCreateDebugUtilsMessengerEXT"))(instance,&dc,NULL,&messenger));
 uint32_t np=8;VkPhysicalDevice devices[8];OK(vkEnumeratePhysicalDevices(instance,&np,devices));g_lsfg_vk.phys=devices[0];
 vkGetPhysicalDeviceProperties(g_lsfg_vk.phys,&g_lsfg_vk.props);printf("GPU %s\n",g_lsfg_vk.props.deviceName);
 uint32_t nq=32,family=~0u;VkQueueFamilyProperties q[32];vkGetPhysicalDeviceQueueFamilyProperties(g_lsfg_vk.phys,&nq,q);
 for(uint32_t i=0;i<nq;i++)if(q[i].queueFlags&VK_QUEUE_COMPUTE_BIT){family=i;break;}
 VkPhysicalDeviceRobustness2FeaturesEXT robust={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ROBUSTNESS_2_FEATURES_EXT,.nullDescriptor=1};
 VkPhysicalDeviceVulkan12Features f12={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,.pNext=&robust,.shaderFloat16=1};
 VkPhysicalDeviceFeatures2 f={.sType=VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2,.pNext=&f12,.features={.shaderStorageImageExtendedFormats=1,.shaderStorageImageWriteWithoutFormat=1}};
 float priority=1;VkDeviceQueueCreateInfo qc={.sType=VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,.queueFamilyIndex=family,.queueCount=1,.pQueuePriorities=&priority};
 const char *de=VK_EXT_ROBUSTNESS_2_EXTENSION_NAME;
 VkDeviceCreateInfo device={.sType=VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,.pNext=&f,.queueCreateInfoCount=1,.pQueueCreateInfos=&qc,.enabledExtensionCount=1,.ppEnabledExtensionNames=&de};OK(vkCreateDevice(g_lsfg_vk.phys,&device,NULL,&g_lsfg_vk.dev));
 VkDevice dev=g_lsfg_vk.dev;vkGetDeviceQueue(dev,family,0,&queue);
 VkCommandPoolCreateInfo pc={.sType=VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,.queueFamilyIndex=family};VkCommandPool pool;OK(vkCreateCommandPool(dev,&pc,NULL,&pool));
 VkCommandBufferAllocateInfo ca={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,.commandPool=pool,.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY,.commandBufferCount=1};OK(vkAllocateCommandBuffers(dev,&ca,&cb));
 #ifndef XTH_TEST_W
#define XTH_TEST_W 512
#define XTH_TEST_H 288
#endif
 enum{W=XTH_TEST_W,H=XTH_TEST_H,SZ=W*H*4,SW=W*2,SH=H*2};
 VkImage out;VkImageCreateInfo ci={.sType=VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,.imageType=VK_IMAGE_TYPE_2D,.format=VK_FORMAT_R8G8B8A8_UNORM,.extent={W,H,1},.mipLevels=1,.arrayLayers=1,.samples=VK_SAMPLE_COUNT_1_BIT,.tiling=VK_IMAGE_TILING_OPTIMAL,.usage=VK_IMAGE_USAGE_STORAGE_BIT|VK_IMAGE_USAGE_TRANSFER_SRC_BIT|VK_IMAGE_USAGE_TRANSFER_DST_BIT|VK_IMAGE_USAGE_SAMPLED_BIT};OK(vkCreateImage(dev,&ci,NULL,&out));
 VkMemoryRequirements mr;vkGetImageMemoryRequirements(dev,out,&mr);void *alloc;OK(xth_lsfg_alloc_image(out,&mr,&alloc));
 VkImageView outview;VkImageViewCreateInfo vi={.sType=VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,.image=out,.viewType=VK_IMAGE_VIEW_TYPE_2D,.format=VK_FORMAT_R8G8B8A8_UNORM,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};OK(vkCreateImageView(dev,&vi,NULL,&outview));
 VkBuffer buf;VkBufferCreateInfo bi={.sType=VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,.size=SZ*6,.usage=VK_BUFFER_USAGE_TRANSFER_SRC_BIT|VK_BUFFER_USAGE_TRANSFER_DST_BIT};OK(vkCreateBuffer(dev,&bi,NULL,&buf));vkGetBufferMemoryRequirements(dev,buf,&mr);
 VkMemoryAllocateInfo ai={.sType=VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,.allocationSize=mr.size,.memoryTypeIndex=xth_lsfg_mem_type(mr.memoryTypeBits,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,0)};VkDeviceMemory bm;OK(vkAllocateMemory(dev,&ai,NULL,&bm));OK(vkBindBufferMemory(dev,buf,bm,0));uint8_t *mapped;OK(vkMapMemory(dev,bm,0,VK_WHOLE_SIZE,0,(void**)&mapped));

 VkImage source;ci.extent=(VkExtent3D){SW,SH,1};OK(vkCreateImage(dev,&ci,NULL,&source));
 vkGetImageMemoryRequirements(dev,source,&mr);void *source_alloc;OK(xth_lsfg_alloc_image(source,&mr,&source_alloc));
 VkImageView source_view;vi.image=source;OK(vkCreateImageView(dev,&vi,NULL,&source_view));
 VkSamplerCreateInfo sci={.sType=VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,.magFilter=VK_FILTER_LINEAR,.minFilter=VK_FILTER_LINEAR,.addressModeU=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeV=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,.addressModeW=VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
 VkSampler sampler;OK(vkCreateSampler(dev,&sci,NULL,&sampler));
 VkDescriptorSetLayoutBinding binds[2]={{.binding=0,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT},{.binding=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,.descriptorCount=1,.stageFlags=VK_SHADER_STAGE_COMPUTE_BIT}};
 VkDescriptorSetLayoutCreateInfo dlci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,.bindingCount=2,.pBindings=binds};VkDescriptorSetLayout dsl;OK(vkCreateDescriptorSetLayout(dev,&dlci,NULL,&dsl));
 VkPushConstantRange pcr={VK_SHADER_STAGE_COMPUTE_BIT,0,4};VkPipelineLayoutCreateInfo plci={.sType=VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,.setLayoutCount=1,.pSetLayouts=&dsl,.pushConstantRangeCount=1,.pPushConstantRanges=&pcr};VkPipelineLayout pl;OK(vkCreatePipelineLayout(dev,&plci,NULL,&pl));
 FILE *sf=fopen("../latency648/normalize.spv","rb");if(!sf)sf=fopen("../../latency648/normalize.spv","rb");assert(sf);fseek(sf,0,SEEK_END);long sz=ftell(sf);rewind(sf);uint32_t *spv=malloc(sz);assert(fread(spv,1,sz,sf)==sz);fclose(sf);
 VkShaderModuleCreateInfo smci={.sType=VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,.codeSize=sz,.pCode=spv};VkShaderModule sm;OK(vkCreateShaderModule(dev,&smci,NULL,&sm));free(spv);
 VkComputePipelineCreateInfo cpci={.sType=VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,.stage={.sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,.stage=VK_SHADER_STAGE_COMPUTE_BIT,.module=sm,.pName="main"},.layout=pl};VkPipeline normalize;OK(vkCreateComputePipelines(dev,VK_NULL_HANDLE,1,&cpci,NULL,&normalize));vkDestroyShaderModule(dev,sm,NULL);
 VkDescriptorPoolSize pools[2]={{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,2},{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,2}};
 VkDescriptorPoolCreateInfo dpci={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,.maxSets=2,.poolSizeCount=2,.pPoolSizes=pools};VkDescriptorPool dp;OK(vkCreateDescriptorPool(dev,&dpci,NULL,&dp));
 VkDescriptorSetLayout layouts[2]={dsl,dsl};VkDescriptorSet sets[2];VkDescriptorSetAllocateInfo dsai={.sType=VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,.descriptorPool=dp,.descriptorSetCount=2,.pSetLayouts=layouts};OK(vkAllocateDescriptorSets(dev,&dsai,sets));
 VkImageView in_views[2]={0};lsfg_chain *chain=NULL;int intermediates=0;

 for(uint64_t frame=0;frame<10;frame++){
  OK(vkResetCommandBuffer(cb,0));VkCommandBufferBeginInfo begin={.sType=VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};OK(vkBeginCommandBuffer(cb,&begin));
  if(!chain){VkImageMemoryBarrier ib={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_GENERAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=out,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&ib);VkImage outs[3]={out};VkImageView views[3]={outview};chain=lsfg_chain_new(&mods,(VkExtent2D){W,H},fminf(.5f,fminf(640.f/W,360.f/H)),1,0,outs,views);assert(chain);}

  if(frame==0){
   VkImageMemoryBarrier ib={.sType=VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,.oldLayout=VK_IMAGE_LAYOUT_UNDEFINED,.newLayout=VK_IMAGE_LAYOUT_GENERAL,.srcQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED,.image=source,.subresourceRange={VK_IMAGE_ASPECT_COLOR_BIT,0,1,0,1}};vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,0,0,NULL,0,NULL,1,&ib);
   for(int i=0;i<2;i++){
    vi.image=lsfg_chain_input(chain,i);OK(vkCreateImageView(dev,&vi,NULL,&in_views[i]));
    VkDescriptorImageInfo infos[2]={{sampler,source_view,VK_IMAGE_LAYOUT_GENERAL},{VK_NULL_HANDLE,in_views[i],VK_IMAGE_LAYOUT_GENERAL}};
    VkWriteDescriptorSet wr[2]={{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=sets[i],.dstBinding=0,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,.pImageInfo=&infos[0]},{.sType=VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,.dstSet=sets[i],.dstBinding=1,.descriptorCount=1,.descriptorType=VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,.pImageInfo=&infos[1]}};vkUpdateDescriptorSets(dev,2,wr,0,NULL);
   }
  }
  int center=100+(int)frame*8;

  for(int y=0;y<H;y++)for(int x=0;x<W;x++){
   uint8_t *p=mapped+(y*W+x)*4;p[0]=p[1]=p[2]=12+((x/16+y/16)%2)*12;p[3]=255;
   if(abs(x-center)<24&&abs(y-H/2)<48){p[0]=240;p[1]=60+((x+y)%8)*10;p[2]=20;}
  }
  barrier();VkBufferImageCopy cp={.imageSubresource={VK_IMAGE_ASPECT_COLOR_BIT,0,0,1},.imageExtent={W,H,1}};

  // Exact 2x enlargement gives a known reference for the production linear downsampler.
  for(int y=0;y<SH;y++)for(int x=0;x<SW;x++)memcpy(mapped+2*SZ+(y*SW+x)*4,mapped+((y/2)*W+x/2)*4,4);
  VkBufferImageCopy upload=cp;upload.bufferOffset=2*SZ;upload.imageExtent=(VkExtent3D){SW,SH,1};
  vkCmdCopyBufferToImage(cb,buf,source,VK_IMAGE_LAYOUT_GENERAL,1,&upload);barrier();
  int srgb=0;vkCmdBindPipeline(cb,VK_PIPELINE_BIND_POINT_COMPUTE,normalize);vkCmdBindDescriptorSets(cb,VK_PIPELINE_BIND_POINT_COMPUTE,pl,0,1,&sets[frame%2],0,NULL);vkCmdPushConstants(cb,pl,VK_SHADER_STAGE_COMPUTE_BIT,0,4,&srgb);vkCmdDispatch(cb,(W+7)/8,(H+7)/8,1);barrier();

  lsfg_chain_shared(chain,cb,frame);if(frame>=3)lsfg_chain_generate(chain,cb,frame,1,1);barrier();
  if(frame>=3){cp.bufferOffset=SZ;vkCmdCopyImageToBuffer(cb,out,VK_IMAGE_LAYOUT_GENERAL,buf,1,&cp);VkMemoryBarrier b={.sType=VK_STRUCTURE_TYPE_MEMORY_BARRIER,.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT,.dstAccessMask=VK_ACCESS_HOST_READ_BIT};vkCmdPipelineBarrier(cb,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_HOST_BIT,0,1,&b,0,NULL,0,NULL);}
  OK(vkEndCommandBuffer(cb));VkSubmitInfo si={.sType=VK_STRUCTURE_TYPE_SUBMIT_INFO,.commandBufferCount=1,.pCommandBuffers=&cb};OK(vkQueueSubmit(queue,1,&si,VK_NULL_HANDLE));OK(vkQueueWaitIdle(queue));
  if(frame>=3){double sum=0,cx=0;int different=0;
   for(int y=0;y<H;y++)for(int x=0;x<W;x++){uint8_t *p=mapped+SZ+(y*W+x)*4;double weight=p[0]-p[1];if(weight<0)weight=0;cx+=x*weight;sum+=weight;if(memcmp(p,mapped+(y*W+x)*4,3))different++;}
   assert(sum>100000);cx/=sum;printf("frame %llu previous=%d generated=%.2f current=%d changed_pixels=%d\n",(unsigned long long)frame,center-8,cx,center,different);
   assert(isfinite(cx)&&different>500);if(cx>center-7&&cx<center-1)intermediates++;
  }
 }
 printf("intermediate_centroids=%d validation_errors=%d\n",intermediates,errors);assert(intermediates>=4);assert(!errors);
 for(int i=0;i<2;i++)vkDestroyImageView(dev,in_views[i],NULL);
 vkDestroyPipeline(dev,normalize,NULL);vkDestroyDescriptorPool(dev,dp,NULL);vkDestroyPipelineLayout(dev,pl,NULL);vkDestroyDescriptorSetLayout(dev,dsl,NULL);vkDestroySampler(dev,sampler,NULL);vkDestroyImageView(dev,source_view,NULL);vkDestroyImage(dev,source,NULL);xth_lsfg_free_image(source_alloc);
 lsfg_chain_free(chain);lsfg_modules_free(&mods);vkDestroyImageView(dev,outview,NULL);vkDestroyImage(dev,out,NULL);xth_lsfg_free_image(alloc);vkUnmapMemory(dev,bm);vkDestroyBuffer(dev,buf,NULL);vkFreeMemory(dev,bm,NULL);vkDestroyCommandPool(dev,pool,NULL);
 lsfg_shutdown();vkDestroyDevice(dev,NULL);
 ((PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(instance,"vkDestroyDebugUtilsMessengerEXT"))(instance,messenger,NULL);
 vkDestroyInstance(instance,NULL);assert(!errors);
 puts("PASS production normalized downsample + real GPU LSFG model generated intermediate motion from user DLL");return 0;
}
