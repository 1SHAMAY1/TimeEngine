#pragma once
#include "PreRequisites.h"

#ifdef TE_SUPPORT_VULKAN

bool VulkanCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                          bool generateMipmaps, int filterMode, int wrapMode,
                          void **outImage, void **outImageView, void **outSampler);
void VulkanDestroyTexture(void *image, void *imageView, void *sampler);
void VulkanBindTexture(void *imageView, void *sampler, uint32_t slot);
void VulkanUnbindTexture(uint32_t slot);
void VulkanUpdateTextureParameters(void **ioSampler, int filterMode, int wrapMode, bool generateMipmaps);

#endif
