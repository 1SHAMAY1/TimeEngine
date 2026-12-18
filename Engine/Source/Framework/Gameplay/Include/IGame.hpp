#pragma once
#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

class Scene;

class TE_API IGame
{
public:
    virtual ~IGame() = default;

    // ----- Core Lifecycle Hooks -----
    virtual void OnGameStart() = 0;
    virtual void OnGameUpdate(float dt) { (void)dt; }
    virtual void OnGameRender() {}
    virtual void OnGameShutdown() {}

    // ----- Scene & Loading Screen Lifecycle Hooks -----
    virtual void OnBeginLoadingScene(const TEString &sceneName) { (void)sceneName; }
    virtual void OnLoadingProgress(float progress, const TEString &stage)
    {
        (void)progress;
        (void)stage;
    }
    virtual void OnFinishLoadingScene(TERef<Scene> loadedScene) { (void)loadedScene; }
    virtual void OnUnloadScene(TERef<Scene> oldScene) { (void)oldScene; }
};

#define TE_IMPLEMENT_GAME(GameClass)                                                                                   \
    TEScope<IGame> CreateGame() { return CreateScope<GameClass>(); }
