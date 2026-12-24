#pragma once
#include "PreRequisites.h"

#ifdef TE_SUPPORT_OPENGLES

uint32_t OpenGLESCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                                 bool generateMipmaps, int filterMode, int wrapMode, const char *debugPath = nullptr);
void OpenGLESDestroyTexture(uint32_t rendererID);
void OpenGLESBindTexture(uint32_t rendererID, uint32_t slot);
void OpenGLESUnbindTexture(uint32_t slot);
void OpenGLESUpdateTextureParameters(uint32_t rendererID, int filterMode, int wrapMode, bool generateMipmaps);

#endif
