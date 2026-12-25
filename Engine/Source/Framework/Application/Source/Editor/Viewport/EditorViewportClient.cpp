#include "PreRequisites.h"
#include "Editor/Viewport/EditorViewportClient.hpp"
#include "InputRouter.hpp"

void EditorViewportClient::OnActivate()
{
    InputRouter &router = InputRouter::Get();
    router.ReleaseSurfaceCapture();
}

void EditorViewportClient::OnDeactivate() {}
