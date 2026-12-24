#pragma once

#include "TScriptAST.hpp"
#include "Reflection/TEReflection.hpp"

class TE_API TScriptReflectionSync
{
public:
    // Unregisters any previous types registered from assetPath, then registers
    // all classes, structs, and enums from program into TEReflectionRegistry.
    static void RegisterProgram(const TScriptProgram &program, const TEString &assetPath);
    static void UnregisterAsset(const TEString &assetPath);
};
