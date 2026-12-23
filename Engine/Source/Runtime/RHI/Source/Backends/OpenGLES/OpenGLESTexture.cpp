#include "PreRequisites.h"
#include "Renderer/OpenGLES/OpenGLESTexture.hpp"

#ifdef TE_SUPPORT_OPENGLES

#include "Log.h"
#include "Threading/TaskSystem.hpp"
#include <GLES3/gl3.h>

uint32_t OpenGLESCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                                 bool generateMipmaps, int filterMode, int wrapMode, const char *debugPath)
{
    uint32_t rendererID = 0;
    TaskSystem::ExecuteOnRenderThreadBlocking(
        [&, width, height, channels, data, generateMipmaps, filterMode, wrapMode, debugPath]()
        {
            GLenum internalFormat = (channels == 4)   ? GL_RGBA8
                                    : (channels == 3) ? GL_RGB8
                                    : (channels == 2) ? GL_RG8
                                                      : GL_R8;
            GLenum dataFormat = (channels == 4) ? GL_RGBA : (channels == 3) ? GL_RGB : (channels == 2) ? GL_RG : GL_RED;

            for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; ++i)
                ;

            glGenTextures(1, &rendererID);
            glBindTexture(GL_TEXTURE_2D, rendererID);

            GLenum minFilter = GL_LINEAR;
            GLenum magFilter = GL_LINEAR;
            if (filterMode == 1) // Nearest
            {
                minFilter = generateMipmaps ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
                magFilter = GL_NEAREST;
            }
            else
            {
                minFilter = generateMipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
                magFilter = GL_LINEAR;
            }

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);

            GLenum wrap = GL_REPEAT;
            if (wrapMode == 1) // ClampToEdge
                wrap = GL_CLAMP_TO_EDGE;
            else if (wrapMode == 2) // MirroredRepeat
                wrap = GL_MIRRORED_REPEAT;

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
            glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
            glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, width, height, 0, dataFormat, GL_UNSIGNED_BYTE, data);

            if (generateMipmaps)
            {
                glGenerateMipmap(GL_TEXTURE_2D);
            }

            GLenum glErr = glGetError();
            if (glErr != GL_NO_ERROR)
            {
                TE_CORE_ERROR("Texture [OpenGLES]: Allocation failed for '{0}' (GL Error: 0x{1:x})",
                              debugPath ? debugPath : "memory", glErr);
            }
            else
            {
                TE_CORE_INFO("Texture [OpenGLES]: Allocated texture '{0}' -> Handle ID: {1} ({2}x{3}, {4} channels)",
                             debugPath ? debugPath : "memory", rendererID, width, height, channels);
            }
        });

    return rendererID;
}

void OpenGLESDestroyTexture(uint32_t rendererID)
{
    if (rendererID != 0)
    {
        TaskSystem::ExecuteOnRenderThreadBlocking(
            [rendererID]()
            {
                uint32_t id = rendererID;
                glDeleteTextures(1, &id);
            });
    }
}

void OpenGLESBindTexture(uint32_t rendererID, uint32_t slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, rendererID);
}

void OpenGLESUnbindTexture(uint32_t slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void OpenGLESUpdateTextureParameters(uint32_t rendererID, int filterMode, int wrapMode, bool generateMipmaps)
{
    if (rendererID == 0)
        return;

    TaskSystem::ExecuteOnRenderThreadBlocking(
        [rendererID, filterMode, wrapMode, generateMipmaps]()
        {
            glBindTexture(GL_TEXTURE_2D, rendererID);

            GLenum minFilter = GL_LINEAR;
            GLenum magFilter = GL_LINEAR;
            if (filterMode == 1) // Nearest
            {
                minFilter = generateMipmaps ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
                magFilter = GL_NEAREST;
            }
            else
            {
                minFilter = generateMipmaps ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
                magFilter = GL_LINEAR;
            }

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, minFilter);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, magFilter);

            GLenum wrap = GL_REPEAT;
            if (wrapMode == 1) // ClampToEdge
                wrap = GL_CLAMP_TO_EDGE;
            else if (wrapMode == 2) // MirroredRepeat
                wrap = GL_MIRRORED_REPEAT;

            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);

            if (generateMipmaps)
            {
                glGenerateMipmap(GL_TEXTURE_2D);
            }
        });
}

#endif
