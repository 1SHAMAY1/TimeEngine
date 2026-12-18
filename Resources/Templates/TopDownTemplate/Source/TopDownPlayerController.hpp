#pragma once

#include "PreRequisites.h"
#include "2DPlayerController.hpp"
#include "Input.hpp"
#include "KeyCodes.hpp"
#include "GameplayUtils.hpp"
#include "MathUtils.hpp"
#include "TopDownAudio.hpp"
#include "TopDownUIAsset.hpp"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "CanvasLayerComponent.hpp"
#include "UIWidgetComponent.hpp"
#include "Widgets/UIContainers.hpp"

class TopDownPlayerController : public PlayerController2D
{
public:
    GENERATED_BODY(TopDownPlayerController)

    virtual TEString GetClassName() const override { return StaticClassName; }

    float MoveSpeed = 300.0f;     // Pixels per second
    float DashSpeed = 700.0f;     // Dash speed
    float DashDuration = 0.18f;   // Seconds
    float DashCooldown = 0.6f;    // Seconds

    TopDownPlayerController() = default;
    virtual ~TopDownPlayerController() override
    {
        if (m_RootWidget.IsValid())
        {
            m_RootWidget->RemoveFromViewport();
        }
    }

    // ── Screen HUD Initialization ─────────────────────────────────────────
    void InitializeHUD(Scene &scene, TERef<TopDownUIAsset> uiAsset)
    {
        m_UIAsset = uiAsset;
        if (!m_UIAsset.IsValid())
            m_UIAsset = CreateRef<TopDownUIAsset>();

        // Create dedicated HUD entity in the Scene using GameplayUtils
        m_HUDEntity = GameplayUtils::SpawnEntity(scene, "Player_HUD");
        auto *canvas = m_HUDEntity.AddComponent<CanvasLayerComponent>();
        if (canvas)
        {
            canvas->LayerOrder = 100;
            canvas->Visible = true;
        }

        auto *widgetComp = m_HUDEntity.AddComponent<UIWidgetComponent>();
        if (widgetComp)
        {
            widgetComp->SetWidgetSpace(EWidgetSpace::Screen);
            widgetComp->DrawSize = {400.0f, 150.0f};
            widgetComp->Pivot = {0.0f, 0.0f};

            m_RootWidget = m_UIAsset->InstantiateWidgetTree();
            widgetComp->SetWidget(m_RootWidget);
            if (canvas && m_RootWidget.IsValid())
            {
                canvas->AddWidget(m_RootWidget);
            }
            if (m_RootWidget.IsValid())
            {
                m_RootWidget->AddToViewport(100);
            }
        }
    }

    // ── Live HUD Data Updates ─────────────────────────────────────────────
    void UpdateHUD(float health, float maxHealth, float stamina, int32_t score, float survivalTime)
    {
        if (!m_RootWidget.IsValid())
            return;

        float healthPct = (maxHealth > 0.0f) ? Clamp(health / maxHealth, 0.0f, 1.0f) : 0.0f;
        float staminaPct = Clamp(stamina, 0.0f, 1.0f);

        auto healthFill = m_RootWidget->FindWidget("Health_Fill");
        if (healthFill.IsValid())
        {
            auto *border = dynamic_cast<UIBorder *>(healthFill.Get());
            if (border)
                border->SetSize({220.0f * healthPct, 16.0f});
        }

        auto staminaFill = m_RootWidget->FindWidget("Stamina_Fill");
        if (staminaFill.IsValid())
        {
            auto *border = dynamic_cast<UIBorder *>(staminaFill.Get());
            if (border)
                border->SetSize({220.0f * staminaPct, 10.0f});
        }

        auto scoreText = m_RootWidget->FindWidget("Score_Text");
        if (scoreText.IsValid() && m_UIAsset.IsValid())
        {
            auto *button = dynamic_cast<UIButton *>(scoreText.Get());
            if (button)
                button->SetLabel(m_UIAsset->GetScorePrefix() + TEString::FromInt(score));
        }

        auto timerText = m_RootWidget->FindWidget("Timer_Text");
        if (timerText.IsValid())
        {
            auto *button = dynamic_cast<UIButton *>(timerText.Get());
            if (button)
                button->SetLabel("Time: " + TEString::FromFloat(survivalTime) + "s");
        }
    }

    virtual void UpdateInput() override
    {
        // 1. Dash timers
        if (m_DashTimer > 0.0f)
        {
            m_DashTimer -= dt_cache;
        }
        if (m_DashCooldownTimer > 0.0f)
        {
            m_DashCooldownTimer -= dt_cache;
        }

        // 2. Poll WASD / Arrow Keys
        m_InputVector = {0.0f, 0.0f};

        if (Input::IsKeyPressed(Key::W) || Input::IsKeyPressed(Key::Up))
            m_InputVector.y += 1.0f;
        if (Input::IsKeyPressed(Key::S) || Input::IsKeyPressed(Key::Down))
            m_InputVector.y -= 1.0f;
        if (Input::IsKeyPressed(Key::A) || Input::IsKeyPressed(Key::Left))
            m_InputVector.x -= 1.0f;
        if (Input::IsKeyPressed(Key::D) || Input::IsKeyPressed(Key::Right))
            m_InputVector.x += 1.0f;

        // Normalize diagonal movement
        if (m_InputVector.LengthSquared() > 1.0f)
        {
            float len = Sqrt(m_InputVector.LengthSquared());
            m_InputVector.x /= len;
            m_InputVector.y /= len;
        }

        // 3. Poll Dash (Space)
        if (Input::IsKeyPressed(Key::Space))
        {
            if (m_DashCooldownTimer <= 0.0f && m_InputVector.LengthSquared() > 0.01f)
            {
                m_DashTimer = DashDuration;
                m_DashCooldownTimer = DashCooldown;
                m_DashDirection = m_InputVector;
                TopDownAudio::PlayDashSound(0.85f);
            }
        }

        // 4. Poll Quit (Escape)
        if (Input::IsKeyPressed(Key::Escape))
        {
            GameplayUtils::QuitGame();
        }
    }

    void Update(float dt)
    {
        dt_cache = dt;
        UpdateInput();
    }

    TEVector2 GetMoveInput() const { return m_InputVector; }

    TEVector2 GetVelocity() const
    {
        if (m_DashTimer > 0.0f)
        {
            return m_DashDirection * DashSpeed;
        }
        return m_InputVector * MoveSpeed;
    }

    bool IsDashing() const { return m_DashTimer > 0.0f; }
    float GetDashCooldownPercent() const
    {
        return (DashCooldown > 0.0f) ? (1.0f - Clamp(m_DashCooldownTimer / DashCooldown, 0.0f, 1.0f)) : 1.0f;
    }

private:
    TERef<TopDownUIAsset> m_UIAsset = nullptr;
    TERef<UIWidget> m_RootWidget = nullptr;
    Entity m_HUDEntity;

    TEVector2 m_InputVector = {0.0f, 0.0f};
    TEVector2 m_DashDirection = {0.0f, 0.0f};
    float m_DashTimer = 0.0f;
    float m_DashCooldownTimer = 0.0f;
    float dt_cache = 0.016f;
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(TopDownPlayerController, "TopDown Player Controller")
#endif
