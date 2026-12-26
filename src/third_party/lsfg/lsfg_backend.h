// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <vulkan/vulkan.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef struct { VkDevice dev; VkPhysicalDevice phys; VkPhysicalDeviceProperties props; VkPipelineCache cache; } XthLsfgVk;
extern XthLsfgVk g_lsfg_vk;
uint32_t xth_lsfg_mem_type(uint32_t bits,VkMemoryPropertyFlags required,VkMemoryPropertyFlags preferred);
VkResult xth_lsfg_alloc_image(VkImage image,const VkMemoryRequirements *mr,void **allocation);
void xth_lsfg_free_image(void *allocation);
VkCommandBuffer xth_lsfg_cmd(void);
uint64_t now_ns(void);
void xth_lsfg_log(const char *fmt,...);
#define VRED(...) xth_lsfg_log(__VA_ARGS__)
#define VLOGQ(kind,...) xth_lsfg_log(__VA_ARGS__)
