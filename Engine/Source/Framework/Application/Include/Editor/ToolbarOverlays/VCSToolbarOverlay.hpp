#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

// ==============================================================================
// VCSToolbarOverlay - Top Toolbar VCS Button & Popover Modal Launcher
// ==============================================================================

class TE_API VCSToolbarOverlay
{
public:
    static void OpenVCSModal();
    static void DrawVCSModal();
    static bool IsVCSModalOpen();
    static void InspectFileHistory(const TEString &filePath);
};
