#include "PreRequisites.h"
#include "RenderCommand.hpp"

static void *(*s_ActiveGLLoaderProc)(const char *) = nullptr;

bool RenderCommand::LoadLoader(void *(*loadProc)(const char *))
{
    s_ActiveGLLoaderProc = loadProc;
    EnsureAPI();
    return s_RendererAPI ? s_RendererAPI->LoadLoader(loadProc) : false;
}

void RenderCommand::RecreateAPI()
{
    s_RendererAPI = RendererAPI::Create();
    if (s_RendererAPI && s_ActiveGLLoaderProc)
    {
        s_RendererAPI->LoadLoader(s_ActiveGLLoaderProc);
    }
}