#pragma once
#include "PreRequisites.h"

#if defined(TE_SUPPORT_DIRECTX11) && defined(TE_PLATFORM_WINDOWS)

bool DirectX11CreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                              bool generateMipmaps, int filterMode, int wrapMode, void **outTexture, void **outSRV,
                              void **outSampler);
void DirectX11DestroyTexture(void *texture, void *srv);
void DirectX11BindTexture(void *srv, uint32_t slot);
void DirectX11UnbindTexture(uint32_t slot);
void DirectX11UpdateTextureParameters(void *texture, void *srv, void **ioSampler, int filterMode, int wrapMode,
                                      bool generateMipmaps);
void DirectX11ShutdownTextureSamplers();

#endif
