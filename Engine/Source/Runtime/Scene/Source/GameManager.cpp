#include "PreRequisites.h"
#include "GameManager.hpp"
#include "InputRouting.hpp"

static GameManager *s_ActiveGameManager = nullptr;

GameManager &GameManager::Get()
{
    if (s_ActiveGameManager)
        return *s_ActiveGameManager;
    static GameManager instance;
    return instance;
}

void GameManager::SetActiveInstance(GameManager *instance) { s_ActiveGameManager = instance; }

void GameManager::RegisterGameplayComponents()
{
    // Gameplay components are registered automatically via TE_CLASS(Component) and TEHT.
}

void GameManager::Init() { RegisterGameplayComponents(); }

void GameManager::Update(float dt) { InputRouting::UpdateMappings(dt); }
