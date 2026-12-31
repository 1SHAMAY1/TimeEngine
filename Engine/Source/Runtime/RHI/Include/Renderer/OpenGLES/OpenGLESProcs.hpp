#pragma once
#include "PreRequisites.h"

#ifdef TE_SUPPORT_OPENGLES

#include <GLES3/gl3.h>

// Dispatch table for GL 1.x symbols that collide with opengl32.lib when Windows
// links both opengl32.lib and libGLESv2.dll.lib in multi-backend (--graphics-api=all) builds.
struct OpenGLESCoreProcs
{
    void(GL_APIENTRY *PixelStorei)(GLenum pname, GLint param) = nullptr;
    GLenum(GL_APIENTRY *GetError)(void) = nullptr;
    void(GL_APIENTRY *StencilOp)(GLenum fail, GLenum zfail, GLenum zpass) = nullptr;
    void(GL_APIENTRY *StencilFunc)(GLenum func, GLint ref, GLuint mask) = nullptr;
    void(GL_APIENTRY *FrontFace)(GLenum mode) = nullptr;
    void(GL_APIENTRY *DepthFunc)(GLenum func) = nullptr;
    void(GL_APIENTRY *CullFace)(GLenum mode) = nullptr;
    const GLubyte *(GL_APIENTRY *GetString)(GLenum name) = nullptr;
    void(GL_APIENTRY *GetIntegerv)(GLenum pname, GLint *data) = nullptr;
    void(GL_APIENTRY *GetFloatv)(GLenum pname, GLfloat *data) = nullptr;
    void(GL_APIENTRY *Enable)(GLenum cap) = nullptr;
    void(GL_APIENTRY *DrawElements)(GLenum mode, GLsizei count, GLenum type, const void *indices) = nullptr;
    void(GL_APIENTRY *Disable)(GLenum cap) = nullptr;
    void(GL_APIENTRY *ClearColor)(GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha) = nullptr;
    void(GL_APIENTRY *Clear)(GLbitfield mask) = nullptr;
    void(GL_APIENTRY *BlendFunc)(GLenum sfactor, GLenum dfactor) = nullptr;
    void(GL_APIENTRY *ReadBuffer)(GLenum src) = nullptr;
    void(GL_APIENTRY *Viewport)(GLint x, GLint y, GLsizei width, GLsizei height) = nullptr;
    void(GL_APIENTRY *TexParameteri)(GLenum target, GLenum pname, GLint param) = nullptr;
    void(GL_APIENTRY *TexImage2D)(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height,
                                   GLint border, GLenum format, GLenum type, const void *pixels) = nullptr;
    void(GL_APIENTRY *ReadPixels)(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type,
                                  void *pixels) = nullptr;
    void(GL_APIENTRY *GenTextures)(GLsizei n, GLuint *textures) = nullptr;
    void(GL_APIENTRY *DeleteTextures)(GLsizei n, const GLuint *textures) = nullptr;
    void(GL_APIENTRY *BindTexture)(GLenum target, GLuint texture) = nullptr;
};

bool LoadOpenGLESCoreProcs(void *(*loadProc)(const char *));
const OpenGLESCoreProcs &GetOpenGLESCoreProcs();

#endif // TE_SUPPORT_OPENGLES
