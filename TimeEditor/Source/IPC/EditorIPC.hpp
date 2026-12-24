#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class EditorIPC
{
public:
    static bool CheckSingleInstanceAndForward(int argc, char **argv, bool bypassSingleInstance = false,
                                              const TEString &projectKey = "");
    static void StartServerThread(const TEString &projectKey = "");
    static void StopServerThread();
};
