#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class EditorIPC
{
public:
    static bool CheckSingleInstanceAndForward(int argc, char **argv);
    static void StartServerThread();
    static void StopServerThread();
};
