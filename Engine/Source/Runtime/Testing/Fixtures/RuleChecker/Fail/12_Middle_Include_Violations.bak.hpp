#pragma once

void SomeFunction()
{
    int a = 10;
}

// Intentional Middle Include Violation
#include "Scene.hpp"

class SomeClass
{
public:
    int b = 20;
};

// Intentional Bottom Include Violation
#include "Log.h"
