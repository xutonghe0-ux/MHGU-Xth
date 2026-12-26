// Xth fix655: HDR removed. Shared SDR renderer interface only.
#include "hdr.h"
#include "../../hdr_stats.h"
#include <stdlib.h>
#include <string.h>
int g_hdr_out;
int vk_hdr_draw(const HdrDraw *d,uint64_t h){return 0;}
bool vk_hdr_rt_float(NvnTexture*t){return false;}
bool vk_hdr_post_target(NvnTexture*t){return false;}
char *vk_hdr_wrap_fs(const char*s,int p){return strdup(s);}
char *vk_hdr_guard_fs(const char*s){return strdup(s);}
void vk_hdr_params(float o[HDR_NPARAMS]){memset(o,0,sizeof(float)*HDR_NPARAMS);}
void vk_hdr_present(NvnTexture*t){}
bool vk_hdr_presented_bt2020(void){return false;}
float vk_hdr_gamma(void){return 0;}
void vk_hdr_variant_used(int p,bool r,int s){}
void vk_hdr_encode(VkCommandBuffer c,VkRenderPass r,TexBackend*t){}
void vk_hdr_out_params(float h[4],float l[4]){memset(h,0,16);memset(l,0,16);}
void vk_hdr_metadata_values(float*p,float*a){*p=*a=0;}
void vk_hdr_analyze(VkCommandBuffer c,TexBackend*t){}
bool vk_hdr_stats(HdrStats*out){return false;}
