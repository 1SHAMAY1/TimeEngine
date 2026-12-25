#pragma once

#include "PreRequisites.h"
#include "IInputProcessor.hpp"

TE_ENUM()
enum class EUIInputMode : uint8
{
    GameOnly = 0,
    UIOnly = 1,
    GameAndUI = 2
};

TE_STRUCT()
struct TE_API UIInputConfig
{
    GENERATED_STRUCT_BODY(UIInputConfig)

    TE_PROPERTY(EUIInputMode, InputMode, "Input Mode", EUIInputMode::GameAndUI)
    TE_PROPERTY(ECursorLockMode, CursorLockMode, "Cursor Lock Mode", ECursorLockMode::None)
    TE_PROPERTY(bool, ShowCursor, "Show Cursor", true)
    TE_PROPERTY(bool, IgnoreMoveInput, "Ignore Move Input", false)
    TE_PROPERTY(bool, IgnoreLookInput, "Ignore Look Input", false)
    TE_PROPERTY(bool, HasExplicitConfig, "Has Explicit Config", false)

    static UIInputConfig MakeGameOnly(ECursorLockMode lockMode = ECursorLockMode::Locked, bool showCursor = false)
    {
        UIInputConfig cfg;
        cfg.InputMode = EUIInputMode::GameOnly;
        cfg.CursorLockMode = lockMode;
        cfg.ShowCursor = showCursor;
        cfg.IgnoreMoveInput = false;
        cfg.IgnoreLookInput = false;
        cfg.HasExplicitConfig = true;
        return cfg;
    }

    static UIInputConfig MakeUIOnly(bool showCursor = true)
    {
        UIInputConfig cfg;
        cfg.InputMode = EUIInputMode::UIOnly;
        cfg.CursorLockMode = ECursorLockMode::None;
        cfg.ShowCursor = showCursor;
        cfg.IgnoreMoveInput = true;
        cfg.IgnoreLookInput = true;
        cfg.HasExplicitConfig = true;
        return cfg;
    }

    static UIInputConfig MakeGameAndUI(bool showCursor = true, bool ignoreLook = false, bool ignoreMove = false)
    {
        UIInputConfig cfg;
        cfg.InputMode = EUIInputMode::GameAndUI;
        cfg.CursorLockMode = ECursorLockMode::None;
        cfg.ShowCursor = showCursor;
        cfg.IgnoreMoveInput = ignoreMove;
        cfg.IgnoreLookInput = ignoreLook;
        cfg.HasExplicitConfig = true;
        return cfg;
    }
};
