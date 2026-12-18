#pragma once

#include "EngineTypes/TEFunction.hpp"

class VirtualPianoKeyboard
{
public:
    VirtualPianoKeyboard() = default;

    TEFunction<void(int midiNote, float velocity)> OnNoteOn;
    TEFunction<void()> OnNoteOff;

    void Draw(float width, float height);
};
