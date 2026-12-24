#pragma once
#include "PreRequisites.h"

#ifdef TE_SUPPORT_OPENGL

uint32_t OpenGLCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                               bool generateMipmaps, int filterMode, int wrapMode, const char *debugPath = nullptr);
void OpenGLDestroyTexture(uint32_t rendererID);
void OpenGLBindTexture(uint32_t rendererID, uint32_t slot);
void OpenGLUnbindTexture(uint32_t slot);
void OpenGLUpdateTextureParameters(uint32_t rendererID, int filterMode, int wrapMode, bool generateMipmaps);

#endif
