#pragma once
#include "PreRequisites.h"
#include "IGame.hpp"
#include "TopDownGameManager.hpp"

class TopDownGame : public IGame
{
public:
    TopDownGame() = default;
    virtual ~TopDownGame() override = default;

    virtual void OnGameStart() override;
    virtual void OnGameUpdate(float dt) override;
    virtual void OnGameRender() override;

private:
    TopDownGameManager m_GameManager;
};
