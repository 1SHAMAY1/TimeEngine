#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class EditorCrashHandler
{
public:
    static void Initialize();
    static void EmergencySaveScene();
};
