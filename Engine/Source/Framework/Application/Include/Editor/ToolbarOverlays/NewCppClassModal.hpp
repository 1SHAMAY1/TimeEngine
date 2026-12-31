#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class TE_API NewCppClassModal
{
public:
    static void OpenModal(const TEString &suggestedSubFolder = "");
    static bool IsOpen();
};
