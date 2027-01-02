#pragma once
#include <cstdint>

#ifdef __cplusplus
extern "C"
{
#endif

    void *MetalCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                               bool generateMipmaps);
    void MetalDestroyTexture(void *texture);
    void MetalDestroySampler(void *sampler);
    void MetalUpdateTextureParameters(void *texture, void **ioSampler, int filterMode, int wrapMode,
                                      bool generateMipmaps);

#ifdef __cplusplus
}
#endif
