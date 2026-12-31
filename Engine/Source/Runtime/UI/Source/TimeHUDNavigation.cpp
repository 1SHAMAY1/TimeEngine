#include "PreRequisites.h"
#include "TimeHUD.hpp"
#include "InputRouting.hpp"
#include "Input.hpp"
#include "EntityManager.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "TransformComponent.hpp"
#include "UI/UIComponents.hpp"
#include "UI/UISystems.hpp"
#include "Plugin/GameplayMessageBus.hpp"
#include "Events/KeyEvent.h"
#include "Events/MouseEvent.h"

struct TimeHUDNavRuntimeState
{
    TimeHUDNav Nav;
    EntityManager *ExplicitEntityManager = nullptr;
    EntityID FocusedEntity = 0;
    EntityID HoveredEntity = 0;
};

static TimeHUDNavRuntimeState &GetHUDNavRuntimeState()
{
    static TimeHUDNavRuntimeState s_State;
    return s_State;
}

void TimeHUDNav::SetActiveEntityManager(EntityManager *em) { GetHUDNavRuntimeState().ExplicitEntityManager = em; }

EntityManager *TimeHUDNav::GetActiveEntityManager()
{
    auto &st = GetHUDNavRuntimeState();
    if (st.ExplicitEntityManager)
        return st.ExplicitEntityManager;
    if (auto scene = SceneManager::Get().GetActiveScene())
        return &scene->GetEntityManager();
    return nullptr;
}

static EntityID ResolveEffectiveScreen(const EntityManager &em, EntityID canvasEntity)
{
    const EntityID topScreen = UINavSystem::GetActiveScreen(em, canvasEntity);
    return (topScreen != 0 && em.IsValid(topScreen)) ? topScreen : canvasEntity;
}

static bool IsDescendantOrSelf(const EntityManager &em, EntityID candidate, EntityID root)
{
    EntityID cur = candidate;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        if (cur == root)
            return true;
        const auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }
    return false;
}

static bool CollectSortedActiveCanvases(EntityManager &em, TEArray<EntityID> &outCanvases)
{
    struct CanvasRec
    {
        EntityID ID = 0;
        int32_t Order = 0;
    };
    TEArray<CanvasRec> recs;
    ComponentQuery<HUDCanvasComponent> query(em);
    query.ForEach(
        [&](EntityID id, HUDCanvasComponent &cv)
        {
            if (cv.Visible && cv.Active && cv.InputEnabled)
                recs.Add({id, cv.LayerOrder});
        });
    recs.StableSortBy([](const CanvasRec &a, const CanvasRec &b) { return a.Order < b.Order; });
    for (size_t i = 0; i < recs.Num(); ++i)
        outCanvases.Add(recs[i].ID);
    return !outCanvases.IsEmpty();
}

static TEOption<InputPolicy> ResolveHUDInputPolicy()
{
    EntityManager *em = TimeHUDNav::GetActiveEntityManager();
    if (!em)
        return TENone;

    TEArray<EntityID> canvases;
    if (!CollectSortedActiveCanvases(*em, canvases))
        return TENone;

    for (size_t i = canvases.Num(); i > 0; --i)
    {
        const EntityID hostId = canvases[i - 1];
        const EntityID effId = ResolveEffectiveScreen(*em, hostId);
        const auto *cv = em->GetComponent<HUDCanvasComponent>(effId);
        if (!cv)
            cv = em->GetComponent<HUDCanvasComponent>(hostId);
        if (!cv)
            continue;

        const UIInputConfig &cfg = cv->InputConfig;
        if (!cfg.HasExplicitConfig && !cv->IsModal)
            continue;

        InputPolicy policy;
        if (cv->IsModal && !cfg.HasExplicitConfig)
        {
            policy.AllowGameplayKeyboard = false;
            policy.AllowGameplayMouse = false;
            policy.IgnoreMoveInput = true;
            policy.IgnoreLookInput = true;
            policy.CursorLockMode = ECursorLockMode::None;
            policy.ShowCursor = true;
            return policy;
        }

        switch (cfg.InputMode)
        {
        case EUIInputMode::UIOnly:
            policy.AllowGameplayKeyboard = false;
            policy.AllowGameplayMouse = false;
            break;
        case EUIInputMode::GameAndUI:
        case EUIInputMode::GameOnly:
        default:
            policy.AllowGameplayKeyboard = true;
            policy.AllowGameplayMouse = true;
            break;
        }

        policy.IgnoreMoveInput = cfg.IgnoreMoveInput;
        policy.IgnoreLookInput = cfg.IgnoreLookInput;
        policy.CursorLockMode = cfg.CursorLockMode;
        policy.ShowCursor = cfg.ShowCursor;
        return policy;
    }

    return TENone;
}

static void SetHUDFocusedEntity(TimeHUDNavRuntimeState &st, EntityManager &em, EntityID nextEntity)
{
    if (st.FocusedEntity == nextEntity)
        return;

    if (st.FocusedEntity != 0 && em.IsValid(st.FocusedEntity))
    {
        if (auto *prevNav = em.GetComponent<HUDNavComponent>(st.FocusedEntity))
            prevNav->Focused = false;
    }

    st.FocusedEntity = nextEntity;
    st.Nav.SetFocusedID(static_cast<uint64_t>(nextEntity));
    UISystemPipeline::GetNav().SetFocusedID(static_cast<uint64_t>(nextEntity));

    if (nextEntity != 0 && em.IsValid(nextEntity))
    {
        if (auto *curNav = em.GetComponent<HUDNavComponent>(nextEntity))
            curNav->Focused = true;
    }
}

static bool IsHierarchyVisible(const EntityManager &em, EntityID id)
{
    EntityID cur = id;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        if (const auto *rc = em.GetComponent<HUDRectComponent>(cur); rc && !rc->Visible)
            return false;
        if (const auto *cv = em.GetComponent<HUDCanvasComponent>(cur); cv && (!cv->Visible || !cv->Active))
            return false;
        const auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }
    return true;
}

static int32_t ResolveEntityCanvasLayerOrder(const EntityManager &em, EntityID id)
{
    int32_t order = 0;
    EntityID cur = id;
    for (int depth = 0; depth < 32 && cur != 0; ++depth)
    {
        if (const auto *cv = em.GetComponent<HUDCanvasComponent>(cur))
            order = cv->LayerOrder;
        const auto *tc = em.GetComponent<TransformComponent>(cur);
        if (!tc || tc->Parent == 0)
            break;
        cur = tc->Parent;
    }
    return order;
}

static void ActivateButtonEntity(EntityManager &em, EntityID id)
{
    auto *btn = em.GetComponent<HUDButtonComponent>(id);
    if (!btn || !btn->Enabled)
        return;

    btn->WasClicked = true;
    if (btn->ToggleMode)
        btn->Checked = !btn->Checked;
    if (!btn->OnClickAction.IsEmpty())
    {
        GameplayMessagePayload payload;
        payload.SetInt("EntityID", static_cast<int64>(id));
        payload.SetString("Action", btn->OnClickAction);
        payload.SetString("Label", btn->Label);
        if (btn->ToggleMode)
            payload.SetBool("Checked", btn->Checked);
        GameplayMessageBus::Get().Broadcast(btn->OnClickAction, payload);
        HUDScriptSystem::DispatchButtonClick(em, static_cast<uint64_t>(id), btn->OnClickAction);
    }
}

static bool MatchesUIActionKey(const InputStateComponent &inputState, const TEString &actionName, KeyCode key,
                               KeyCode fallbackKey)
{
    bool hasAnyBinding = false;
    for (size_t c = 0; c < inputState.MappingContexts.Num(); ++c)
    {
        const auto &ctx = inputState.MappingContexts[c].Context;
        if (!ctx)
            continue;
        for (size_t m = 0; m < ctx->Mappings.Num(); ++m)
        {
            const ActionKeyMapping &mapping = ctx->Mappings[m];
            if (mapping.BindingType != EInputBindingType::Keyboard || mapping.Action.Name != actionName)
                continue;
            hasAnyBinding = true;
            KeyCode boundKey = static_cast<KeyCode>(mapping.Code);
            if (inputState.Remapper)
                boundKey = inputState.Remapper->GetKey(ctx->ContextName, actionName, boundKey);
            if (boundKey == key)
                return true;
        }
    }
    return hasAnyBinding ? false : (key == fallbackKey);
}

static bool HandleHUDNavigationKey(TimeHUDNavRuntimeState &st, KeyCode key, bool shiftHeld)
{
    EntityManager *em = TimeHUDNav::GetActiveEntityManager();
    if (!em)
        return false;

    TEArray<EntityID> canvases;
    CollectSortedActiveCanvases(*em, canvases);

    if (MatchesUIActionKey(InputRouting::GetState(), "UI_Back", key, Key::Escape))
    {
        for (size_t i = canvases.Num(); i > 0; --i)
        {
            const EntityID hostId = canvases[i - 1];
            auto *hostCv = em->GetComponent<HUDCanvasComponent>(hostId);
            if (!hostCv)
                continue;

            const EntityID topScreen = UINavSystem::GetActiveScreen(*em, hostId);
            if (topScreen != 0)
            {
                const auto *screenCv = em->GetComponent<HUDCanvasComponent>(topScreen);
                const bool autoBack = screenCv ? screenCv->AutoHandleBackButton : hostCv->AutoHandleBackButton;
                if (autoBack)
                {
                    UINavSystem::PopScreen(*em, hostId);
                    SetHUDFocusedEntity(st, *em, 0);
                    InputRouting::ConsumeKey(key);
                    return true;
                }
            }
            else if (hostCv->IsModal && hostCv->AutoHandleBackButton)
            {
                hostCv->Visible = false;
                hostCv->Active = false;
                if (auto *rc = em->GetComponent<HUDRectComponent>(hostId))
                    rc->Visible = false;
                SetHUDFocusedEntity(st, *em, 0);
                InputRouting::ConsumeKey(key);
                return true;
            }
        }
        return false;
    }

    const EntityID scopeRoot =
        canvases.IsEmpty() ? 0 : ResolveEffectiveScreen(*em, canvases[canvases.Num() - 1]);

    struct FocusEntry
    {
        EntityID ID = 0;
        int32_t TabIndex = 0;
        UIRect Bounds{};
    };
    TEArray<FocusEntry> focusables;
    ComponentQuery<HUDNavComponent> navQuery(*em);
    navQuery.ForEach(
        [&](EntityID id, HUDNavComponent &navComp)
        {
            if (!navComp.Focusable)
                return;
            auto *rc = em->GetComponent<HUDRectComponent>(id);
            if (!rc || !rc->Visible || !IsHierarchyVisible(*em, id))
                return;
            if (auto *btn = em->GetComponent<HUDButtonComponent>(id); btn && !btn->Enabled)
                return;
            if (scopeRoot != 0 && !IsDescendantOrSelf(*em, id, scopeRoot))
                return;
            UIRect bounds = (rc->ScreenRect.W > 0.0f && rc->ScreenRect.H > 0.0f)
                                ? rc->ScreenRect
                                : UIRect{rc->Offset.x, rc->Offset.y, rc->Size.x, rc->Size.y};
            focusables.Add({id, navComp.TabIndex, bounds});
        });

    if (focusables.IsEmpty())
        return false;

    focusables.StableSortBy([](const FocusEntry &a, const FocusEntry &b) { return a.TabIndex < b.TabIndex; });

    int currentIndex = -1;
    for (size_t i = 0; i < focusables.Num(); ++i)
    {
        if (focusables[i].ID == st.FocusedEntity)
        {
            currentIndex = static_cast<int>(i);
            break;
        }
    }

    if (key == Key::Tab || key == Key::Down || key == Key::Right || key == Key::Up || key == Key::Left)
    {
        st.Nav.BeginFrame();
        for (size_t i = 0; i < focusables.Num(); ++i)
            st.Nav.RegisterFocusable(static_cast<uint64_t>(focusables[i].ID), focusables[i].Bounds);

        const bool backwards = (key == Key::Up || key == Key::Left || (key == Key::Tab && shiftHeld));
        const int count = static_cast<int>(focusables.Num());
        EntityID nextEntity = 0;

        if (currentIndex >= 0 && key != Key::Tab)
        {
            TimeHUDNavDir dir = TimeHUDNavDir::Down;
            if (key == Key::Up)
                dir = TimeHUDNavDir::Up;
            else if (key == Key::Left)
                dir = TimeHUDNavDir::Left;
            else if (key == Key::Right)
                dir = TimeHUDNavDir::Right;

            st.Nav.SetFocusedID(static_cast<uint64_t>(focusables[static_cast<size_t>(currentIndex)].ID));
            const uint64_t moved = UINavSystem::Navigate(*em, st.Nav, dir);
            if (moved != 0 && em->IsValid(moved))
                nextEntity = moved;
            else
                nextEntity = focusables[static_cast<size_t>(backwards ? (currentIndex - 1 + count) % count
                                                                      : (currentIndex + 1) % count)]
                                 .ID;
        }
        else if (currentIndex >= 0)
        {
            nextEntity = focusables[static_cast<size_t>(backwards ? (currentIndex - 1 + count) % count
                                                                  : (currentIndex + 1) % count)]
                             .ID;
        }
        else
        {
            nextEntity = focusables[static_cast<size_t>(backwards ? (count - 1) : 0)].ID;
        }

        SetHUDFocusedEntity(st, *em, nextEntity);
        InputRouting::ConsumeKey(key);
        return true;
    }

    if ((key == Key::Enter || key == Key::Space) && st.FocusedEntity != 0 && em->IsValid(st.FocusedEntity))
    {
        ActivateButtonEntity(*em, st.FocusedEntity);
        InputRouting::ConsumeKey(key);
        return true;
    }

    return false;
}

static bool HandleHUDMouseButton(TimeHUDNavRuntimeState &st, MouseCode button, const InputSurface &surface)
{
    if (!surface.IsValid())
        return false;

    EntityManager *em = TimeHUDNav::GetActiveEntityManager();
    if (!em)
        return false;

    auto [rx, ry] = Input::GetMousePosition();
    const TEVector2 rawPos(rx, ry);
    if (!surface.ContainsPoint(rawPos))
        return false;

    const TEVector2 localPos = surface.ScreenToLocal(rawPos);

    TEArray<EntityID> canvases;
    CollectSortedActiveCanvases(*em, canvases);

    // Find topmost hit interactable entity (highest canvas LayerOrder, then ZOrder)
    EntityID hitEntity = 0;
    int32_t bestLayer = -2147483647;
    int32_t bestZ = -2147483647;
    ComponentQuery<HUDRectComponent> rectQuery(*em);
    rectQuery.ForEach(
        [&](EntityID id, HUDRectComponent &rc)
        {
            if (!rc.Visible || !IsHierarchyVisible(*em, id))
                return;
            const auto *btn = em->GetComponent<HUDButtonComponent>(id);
            const auto *nav = em->GetComponent<HUDNavComponent>(id);
            const auto *cv = em->GetComponent<HUDCanvasComponent>(id);
            const bool interactable = (btn && btn->Enabled) || (nav && nav->Focusable) || (cv && cv->IsModal);
            if (!interactable)
                return;

            UIRect bounds = (rc.ScreenRect.W > 0.0f && rc.ScreenRect.H > 0.0f)
                                ? rc.ScreenRect
                                : UIRect{rc.Offset.x, rc.Offset.y, rc.Size.x, rc.Size.y};
            const int32_t layerOrder = ResolveEntityCanvasLayerOrder(*em, id);
            if ((bounds.Contains(rawPos) || bounds.Contains(localPos)) &&
                (layerOrder > bestLayer || (layerOrder == bestLayer && rc.ZOrder >= bestZ)))
            {
                bestLayer = layerOrder;
                bestZ = rc.ZOrder;
                hitEntity = id;
            }
        });

    if (hitEntity != 0)
    {
        st.HoveredEntity = hitEntity;
        if (auto *nav = em->GetComponent<HUDNavComponent>(hitEntity); nav && nav->Focusable)
            SetHUDFocusedEntity(st, *em, hitEntity);
        // Mouse click activation (ToggleMode, GameplayMessageBus, HUDScriptSystem::DispatchButtonClick)
        // runs once in UIRenderSystem::Render on mouseClicked so buttons do not double-fire.
        InputRouting::ConsumeMouseButton(button);
        return true;
    }

    // Modal canvas blocks click-through to gameplay even on empty space
    for (size_t i = canvases.Num(); i > 0; --i)
    {
        const EntityID effId = ResolveEffectiveScreen(*em, canvases[i - 1]);
        const auto *cv = em->GetComponent<HUDCanvasComponent>(effId);
        if (!cv)
            cv = em->GetComponent<HUDCanvasComponent>(canvases[i - 1]);
        if (cv && cv->IsModal)
        {
            InputRouting::ConsumeMouseButton(button);
            return true;
        }
    }

    return false;
}

InputProcessorDesc TimeHUDNav::BuildInputProcessorDesc()
{
    InputProcessorDesc desc;
    desc.Name = "TimeHUDNavigation";
    desc.Priority = static_cast<int32>(EInputPriority::ClientUI);
    desc.EnabledFn = []() { return InputRouting::GetActiveSurface().IsGameplayActive; };
    desc.PolicyFn = []() { return ResolveHUDInputPolicy(); };
    desc.HandleEventFn = [](Event &event, const InputSurface &surface) -> EInputConsumeResult
    {
        TimeHUDNavRuntimeState &st = GetHUDNavRuntimeState();
        bool handled = false;
        EventDispatcher dispatcher(event);

        dispatcher.Dispatch<KeyPressedEvent>(
            [&](KeyPressedEvent &e)
            {
                if (e.IsRepeat())
                    return false;
                const bool shiftHeld = Input::IsKeyPressed(Key::LeftShift) || Input::IsKeyPressed(Key::RightShift);
                handled = HandleHUDNavigationKey(st, e.GetKeyCode(), shiftHeld);
                return handled;
            });

        if (handled)
            return EInputConsumeResult::Consumed;

        dispatcher.Dispatch<MouseButtonPressedEvent>(
            [&](MouseButtonPressedEvent &e)
            {
                handled = HandleHUDMouseButton(st, e.GetMouseButton(), surface);
                return handled;
            });

        return handled ? EInputConsumeResult::Consumed : EInputConsumeResult::Unhandled;
    };
    return desc;
}

void TimeHUDNav::RegisterInputProcessor() { InputRouting::RegisterProcessor(BuildInputProcessorDesc()); }

void TimeHUDNav::UnregisterInputProcessor()
{
    InputRouting::UnregisterProcessor("TimeHUDNavigation");
    TimeHUDNavRuntimeState &st = GetHUDNavRuntimeState();
    st.FocusedEntity = 0;
    st.HoveredEntity = 0;
    st.ExplicitEntityManager = nullptr;
    st.Nav.Reset();
}
