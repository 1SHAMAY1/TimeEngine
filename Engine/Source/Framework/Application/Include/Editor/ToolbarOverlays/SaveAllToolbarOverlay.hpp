#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEFunction.hpp"

class TE_API SaveAllToolbarOverlay
{
public:
    static void OpenSaveModal(bool isAppExit = false);
    static void OpenSaveModalWithAction(TEFunction<void()> onProceed);
};
