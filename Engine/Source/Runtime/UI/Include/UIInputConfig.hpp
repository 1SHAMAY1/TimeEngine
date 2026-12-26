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
    GENERATED_BODY(UIInputConfig)

    TE_PROPERTY(DisplayName = "Input Mode")
    EUIInputMode InputMode = EUIInputMode::GameAndUI;
    TE_PROPERTY(DisplayName = "Cursor Lock Mode")
    ECursorLockMode CursorLockMode = ECursorLockMode::None;
    TE_PROPERTY(DisplayName = "Show Cursor")
    bool ShowCursor = true;
    TE_PROPERTY(DisplayName = "Ignore Move Input")
    bool IgnoreMoveInput = false;
    TE_PROPERTY(DisplayName = "Ignore Look Input")
    bool IgnoreLookInput = false;
    TE_PROPERTY(DisplayName = "Has Explicit Config")
    bool HasExplicitConfig = false;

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
