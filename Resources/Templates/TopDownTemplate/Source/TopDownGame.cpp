#include "PreRequisites.h"
#include "TopDownGame.hpp"
#include "TopDownIMC.hpp"
#include "Application.hpp"
#include "InputSystem.hpp"
#include "RendererContext.hpp"
#include "Log.h"
#include "Utils/PlatformUtils.hpp"
#include "EntryPoint.h"

void TopDownGame::OnGameStart()
{
    TE_CORE_INFO("============================================");
    TE_CORE_INFO("      TOPDOWN TEMPLATE GAME BOOTED          ");
    TE_CORE_INFO("============================================");

    // 1. Initialize and activate Input Mapping Context
    auto imc = TopDownIMC::Create();
    InputSystem::Get().AddMappingContext(imc, 0);

    // 2. Initialize Game Manager (builds arena and spawns player in Scene)
    m_GameManager.Initialize();
}

void TopDownGame::OnGameUpdate(float dt)
{
    // Tick Game Manager (Player controller, movement, collision, transform sync)
    m_GameManager.Update(dt);
}

void TopDownGame::OnGameRender()
{
}

TEScope<Application> CreateApplication(int argc, char **argv)
{
    (void)argc;
    (void)argv;
    RendererContext::SetAPI(GraphicsAPI::OpenGL);
    auto app = CreateScope<Application>();
    app->SetGame(CreateScope<TopDownGame>());
    return app;
}
