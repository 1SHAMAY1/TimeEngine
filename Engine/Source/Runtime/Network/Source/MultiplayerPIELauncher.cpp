#include "PreRequisites.h"
#include "MultiplayerPIELauncher.hpp"

static MultiplayerPIELauncher *s_ActivePIELauncher = nullptr;

MultiplayerPIELauncher &MultiplayerPIELauncher::Get()
{
    if (s_ActivePIELauncher)
        return *s_ActivePIELauncher;
    static MultiplayerPIELauncher s_Instance;
    return s_Instance;
}

void MultiplayerPIELauncher::SetActiveInstance(MultiplayerPIELauncher *instance) { s_ActivePIELauncher = instance; }
