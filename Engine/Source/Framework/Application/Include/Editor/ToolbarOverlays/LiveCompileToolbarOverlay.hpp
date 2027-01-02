#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class TE_API LiveCompileToolbarOverlay
{
public:
    static void OpenModal();
    static bool StartLiveCompile(bool refreshProjectFiles = false);
    static bool RefreshProjectFiles();
    static bool IsCompiling();
};
