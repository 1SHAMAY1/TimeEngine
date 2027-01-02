#include "PreRequisites.h"
#include "Renderer/OpenGL/OpenGLTexture.hpp"

#ifdef TE_SUPPORT_OPENGL

#include "Log.h"
#include "RHIDeferredDestroyQueue.hpp"
#include "Threading/TaskSystem.hpp"
#include <glad/glad.h>

uint32_t OpenGLCreateTexture2D(uint32_t width, uint32_t height, uint32_t channels, const void *data,
                               bool generateMipmaps, int filterMode, int wrapMode, const char *debugPath)
{
    uint32_t rendererID = 0;
    TaskSystem::ExecuteOnRenderThreadBlocking(
        [&, width, height, channels, data, generateMipmaps, filterMode, wrapMode, debugPath]()
        {
            if (!glad_glGenTextures || !glad_glBindTexture || !glad_glTexImage2D)
                return;

            GLenum internalFormat = (channels == 4)   ? GL_RGBA8
                                    : (channels == 3) ? GL_RGB8
                                    : (channels == 2) ? GL_RG8
                                                      : GL_R8;
            GLenum dataFormat = (channels == 4) ? GL_RGBA : (channels == 3) ? GL_RGB : (channels == 2) ? GL_RG : GL_RED;

            if (glad_glGetError)
            {
                for (int i = 0; i < 16 && glGetError() != GL_NO_ERROR; ++i)
                    ;
            }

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
                TE_CORE_ERROR("Texture [OpenGL]: Allocation failed for '{0}' (GL Error: 0x{1:x})",
                              debugPath ? debugPath : "memory", glErr);
            }
            else
            {
                TE_CORE_INFO("Texture [OpenGL]: Allocated texture '{0}' -> Handle ID: {1} ({2}x{3}, {4} channels)",
                             debugPath ? debugPath : "memory", rendererID, width, height, channels);
            }
        });

    return rendererID;
}

static void DeleteGLTexDeferred(uint64_t handle, uint64_t /*aux*/)
{
    const uint32_t id = static_cast<uint32_t>(handle);
    if (id != 0u && glad_glDeleteTextures)
        glDeleteTextures(1, &id);
}

void OpenGLDestroyTexture(uint32_t rendererID)
{
    if (rendererID != 0)
        RHIDeferredDestroyQueue::Enqueue(DeleteGLTexDeferred, static_cast<uint64_t>(rendererID));
}

void OpenGLBindTexture(uint32_t rendererID, uint32_t slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, rendererID);
}

void OpenGLUnbindTexture(uint32_t slot)
{
    glActiveTexture(GL_TEXTURE0 + slot);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void OpenGLUpdateTextureParameters(uint32_t rendererID, int filterMode, int wrapMode, bool generateMipmaps)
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
