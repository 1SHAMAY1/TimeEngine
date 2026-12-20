#include "PreRequisites.h"
#include "PlayerAssetEditor.hpp"
#include "MovementModeAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "FlipBookAnimation.hpp"
#include "Project/Project.hpp"
#include "Sprite.hpp"
#include "SpriteSerializer.hpp"
#include "SpriteSheet.hpp"
#include "TScriptParser.hpp"
#include "Texture.hpp"
#include "TextureSerializer.hpp"
#include "Utils/PlatformUtils.hpp"
#include "Utils/TEFileSystem.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(PlayerAssetEditor)
TE_REGISTER_ASSET_EDITOR(MovementModeAssetEditor)

PlayerAssetEditor::PlayerAssetEditor() : DualViewAssetEditor(/*hasViewport=*/true)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);
    auto &palette = m_Canvas.GetPalette();

    palette.RegisterNode("Event (OnReady)", "Events", "EventNode", "Lifecycle ready event entry point",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "OnReady";
            node->NodeType = "EventNode";
            node->Category = "Events";
            node->HeaderColor = TEColor(0.2f, 0.7f, 0.4f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            node->OutputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Handle Movement", "Physics", "MovementNode", "Applies acceleration and friction movement",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "HandleMovement";
            node->NodeType = "MovementNode";
            node->Category = "Physics";
            node->HeaderColor = TEColor(0.3f, 0.5f, 0.85f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            node->InputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Input));
            return node;
        });

    palette.RegisterNode("Jump Action", "Physics", "JumpNode", "Executes jump impulse",
        []() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Jump";
            node->NodeType = "JumpNode";
            node->Category = "Physics";
            node->HeaderColor = TEColor(0.85f, 0.6f, 0.2f, 1.0f);
            GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
            node->InputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Input));
            return node;
        });
}

void PlayerAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/PlayerIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Card background in Emerald / Cyan
    dl.AddRectFilled(min, max, TIMEGUI_COL32(35, 185, 135, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(20, 32, 28, 255), 2.0f);

    // Character Silhouette (Head + Shoulders)
    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;

    // Head circle
    dl.AddCircleFilled(TEVector2(cx, cy - 5.0f), 6.0f, TIMEGUI_COL32(75, 225, 175, 255));

    // Torso / Shoulders
    dl.AddRectFilled(TEVector2(cx - 10.0f, cy + 3.0f), TEVector2(cx + 10.0f, cy + 10.0f), TIMEGUI_COL32(50, 195, 150, 255),
                     3.5f);
    */
}

TEString PlayerAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    TEString className = name.IsEmpty() ? "PlayerController" : name;
    return "---BeginTScript---\n"
           "class " + className + " : TComponent\n\n"
           "    on_ready() {\n"
           "        TE_CORE_INFO(\"Player ready.\");\n"
           "    }\n\n"
           "    on_update(float dt) {\n"
           "    }\n"
           "---EndTScript---\n\n"
           "MovementMode: TopDown\n"
           "MaxSpeed: 8.0\n"
           "Acceleration: 30.0\n"
           "Friction: 12.0\n"
           "JumpForce: 10.0\n"
           "ColliderSize: 1.0 1.0\n";
}

bool PlayerAssetEditor::OnLoadTab(EditorTab &tab, TEString &outScript, Graph &outGraph)
{
    m_CachedSpritePath.Clear();
    m_CachedSpriteTex.Reset();
    m_CachedFlipBook.Reset();
    m_CachedFlipBookTexPath.Clear();
    m_LastAppearanceSyncPath.Clear();
    m_PreviewAnimTime = 0.0f;

    auto playerAsset = DynamicCastRef<PlayerAsset>(tab.LoadedAsset);
    if (!playerAsset)
    {
        playerAsset = CreateRef<PlayerAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            playerAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = playerAsset;
    }

    outScript = playerAsset->GetSourceText();
    if (outScript.IsEmpty())
        OnGraphToScript(outGraph, outScript);
    return true;
}

bool PlayerAssetEditor::OnSaveTab(EditorTab &tab, const TEString &inScript, const Graph &inGraph)
{
    auto playerAsset = DynamicCastRef<PlayerAsset>(tab.LoadedAsset);
    if (!playerAsset)
    {
        playerAsset = CreateRef<PlayerAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            playerAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = playerAsset;
    }

    playerAsset->SetSourceText(inScript);
    return playerAsset->SaveToFile(tab.AssetPath);
}

void PlayerAssetEditor::OnSyncScriptToAsset(EditorTab &tab, const TEString &inScript)
{
    if (auto playerAsset = DynamicCastRef<PlayerAsset>(tab.LoadedAsset))
        playerAsset->SetSourceText(inScript);
}

void PlayerAssetEditor::OnDrawViewport(EditorTab &tab, const TEVector2 &size)
{
    auto playerAsset = DynamicCastRef<PlayerAsset>(tab.LoadedAsset);
    if (!playerAsset)
    {
        playerAsset = CreateRef<PlayerAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            playerAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = playerAsset;
    }

    TimeGUI::BeginChild("PlayerViewportBox", size, true);
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "[ Player Character Viewport ]");

    if (playerAsset)
    {
        const TEString &modeName = playerAsset->GetDefaultMovementMode();
        const bool isPlatformer = (modeName == "Walk" || modeName == "Run" || modeName == "Fall");
        TEVector2 colSize = playerAsset->GetColliderSize();
        if (isPlatformer)
            TimeGUI::TextDisabled("%s | Spd: %.1f | Jmp: %.1f", modeName.c_str(), playerAsset->GetMaxSpeed(),
                                  playerAsset->GetJumpForce());
        else
            TimeGUI::TextDisabled("%s | Spd: %.1f | Col: %.1fx%.1f", modeName.c_str(), playerAsset->GetMaxSpeed(),
                                  colSize.x, colSize.y);

        TEString spritePath = playerAsset->GetSpritePath();
        if (spritePath != m_CachedSpritePath)
        {
            m_CachedSpritePath = spritePath;
            m_CachedSpriteTex.Reset();
            m_CachedFlipBook.Reset();
            m_CachedFlipBookTexPath.Clear();
            m_CachedUVMin = TEVector2(0.0f, 0.0f);
            m_CachedUVMax = TEVector2(1.0f, 1.0f);

            if (!spritePath.IsEmpty())
            {
                TEString resolved = spritePath;
                if (!TEFileSystem::Exists(resolved))
                {
                    TEString assetDir = Project::GetAssetDirectory();
                    if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir / resolved))
                        resolved = assetDir / resolved;
                    else if (TEFileSystem::Exists(tab.AssetPath.GetParentPath() / resolved))
                        resolved = tab.AssetPath.GetParentPath() / resolved;
                    else
                    {
                        TEString rootDir = PlatformUtils::GetEngineRootDirectory();
                        if (!rootDir.IsEmpty() && TEFileSystem::Exists(rootDir / resolved))
                            resolved = rootDir / resolved;
                    }
                }

                if (TEFileSystem::Exists(resolved))
                {
                    if (resolved.EndsWith(".tesprite", ESearchCase::IgnoreCase))
                    {
                        auto spr = CreateRef<Sprite>();
                        SpriteSerializer ser(spr);
                        if (ser.Deserialize(resolved) && spr->GetTexture() && spr->GetTexture()->GetRendererID() != 0)
                        {
                            m_CachedSpriteTex = spr->GetTexture();
                            spr->GetUVs(m_CachedUVMin.x, m_CachedUVMin.y, m_CachedUVMax.x, m_CachedUVMax.y);
                        }
                    }
                    else if (resolved.EndsWith(".teflipbook", ESearchCase::IgnoreCase))
                    {
                        auto fb = CreateRef<FlipBookAnimation>();
                        if (fb->LoadFromFile(resolved) && fb->GetFrameCount() > 0)
                            m_CachedFlipBook = fb;
                    }
                    else if (resolved.EndsWith(".tespritesheet", ESearchCase::IgnoreCase) ||
                             resolved.EndsWith(".tesheet", ESearchCase::IgnoreCase))
                    {
                        auto sheet = CreateRef<SpriteSheet>();
                        if (sheet->LoadFromFile(resolved))
                        {
                            if (sheet->GetSubFrames().IsEmpty())
                                sheet->SliceGrid();
                            if (sheet->GetTexture() && sheet->GetTexture()->GetRendererID() != 0)
                            {
                                m_CachedSpriteTex = sheet->GetTexture();
                                if (!sheet->GetSubFrames().IsEmpty())
                                {
                                    const auto &sf = sheet->GetSubFrames()[0];
                                    m_CachedUVMin = TEVector2(sf.U0, sf.V0);
                                    m_CachedUVMax = TEVector2(sf.U1, sf.V1);
                                }
                            }
                        }
                    }
                    else if (resolved.EndsWith(".tetexture", ESearchCase::IgnoreCase))
                    {
                        auto tex = CreateRef<Texture>();
                        TextureSerializer ser(tex);
                        if (ser.Deserialize(resolved) && tex->GetRendererID() != 0)
                            m_CachedSpriteTex = tex;
                    }
                    else
                    {
                        auto tex = CreateRef<Texture>(resolved);
                        if (tex && tex->GetRendererID() != 0)
                            m_CachedSpriteTex = tex;
                    }
                }
            }
        }

        // Advance live FlipBook preview if assigned
        if (m_CachedFlipBook && m_CachedFlipBook->GetFrameCount() > 0)
        {
            float dt = TimeGUI::GetIO().DeltaTime;
            m_PreviewAnimTime += (dt > 0.0f && dt < 0.25f) ? dt : 0.016f;
            const FlipBookFrame *fr = m_CachedFlipBook->GetFrameAtTime(m_PreviewAnimTime);
            if (fr)
            {
                m_CachedUVMin = TEVector2(fr->UVRect.x, fr->UVRect.y);
                m_CachedUVMax = TEVector2(fr->UVRect.z, fr->UVRect.w);
                if (!fr->TexturePath.IsEmpty() && fr->TexturePath != m_CachedFlipBookTexPath &&
                    TEFileSystem::Exists(fr->TexturePath))
                {
                    m_CachedFlipBookTexPath = fr->TexturePath;
                    if (fr->TexturePath.EndsWith(".tetexture", ESearchCase::IgnoreCase))
                    {
                        auto tex = CreateRef<Texture>();
                        TextureSerializer ser(tex);
                        m_CachedSpriteTex = (ser.Deserialize(fr->TexturePath) && tex->GetRendererID() != 0) ? tex : nullptr;
                    }
                    else
                    {
                        auto tex = CreateRef<Texture>(fr->TexturePath);
                        m_CachedSpriteTex = (tex && tex->GetRendererID() != 0) ? tex : nullptr;
                    }
                }
            }
        }

        TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 avail = TimeGUI::GetContentRegionAvail();
        TEVector2 cpMin = TimeGUI::GetCursorScreenPos();
        TEVector2 center(cpMin.x + avail.x * 0.5f, cpMin.y + avail.y * 0.5f);

        float ppu = 42.0f;
        float colHalfW = Max(10.0f, Min(avail.x * 0.4f, colSize.x * ppu * 0.5f));
        float colHalfH = Max(10.0f, Min(avail.y * 0.4f, colSize.y * ppu * 0.5f));

        // Movement-mode gizmo
        if (isPlatformer)
        {
            float groundY = center.y + colHalfH + 6.0f;
            dl.AddLine(TEVector2(cpMin.x + 12.0f, groundY), TEVector2(cpMin.x + avail.x - 12.0f, groundY),
                       TIMEGUI_COL32(110, 120, 135, 255), 2.0f);
            // Jump arc indicator
            dl.AddLine(TEVector2(center.x, center.y - colHalfH), TEVector2(center.x, center.y - colHalfH - 22.0f),
                       TIMEGUI_COL32(255, 195, 70, 220), 2.0f);
            dl.AddTriangleFilled(TEVector2(center.x, center.y - colHalfH - 28.0f),
                                 TEVector2(center.x - 5.0f, center.y - colHalfH - 20.0f),
                                 TEVector2(center.x + 5.0f, center.y - colHalfH - 20.0f),
                                 TIMEGUI_COL32(255, 195, 70, 220));
        }
        else
        {
            // TopDown 4-way movement axes
            float axisLen = Max(colHalfW, colHalfH) + 22.0f;
            dl.AddLine(TEVector2(center.x - axisLen, center.y), TEVector2(center.x + axisLen, center.y),
                       TIMEGUI_COL32(100, 175, 255, 140), 1.5f);
            dl.AddLine(TEVector2(center.x, center.y - axisLen), TEVector2(center.x, center.y + axisLen),
                       TIMEGUI_COL32(100, 175, 255, 140), 1.5f);
        }

        // Render sprite or proportional fallback silhouette
        TEVector2 colMin(center.x - colHalfW, center.y - colHalfH);
        TEVector2 colMax(center.x + colHalfW, center.y + colHalfH);
        if (m_CachedSpriteTex && m_CachedSpriteTex->GetRendererID() != 0)
        {
            TimeGUITextureID texId = (TimeGUITextureID)(intptr_t)m_CachedSpriteTex->GetRendererID();
            dl.AddImage(texId, colMin, colMax, m_CachedUVMin, m_CachedUVMax, TIMEGUI_COL32(255, 255, 255, 255));
        }
        else
        {
            dl.AddRectFilled(colMin, colMax, TIMEGUI_COL32(35, 185, 135, 110), 4.0f);
            dl.AddCircleFilled(TEVector2(center.x, center.y - colHalfH * 0.35f), Min(colHalfW, colHalfH) * 0.35f,
                               TIMEGUI_COL32(75, 225, 175, 220));
        }

        // Proportional ColliderSize wireframe
        dl.AddRect(colMin, colMax, TIMEGUI_COL32(75, 255, 175, 255), 2.0f, 0, 1.5f);
    }

    TimeGUI::EndChild();
}

void PlayerAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    auto playerAsset = DynamicCastRef<PlayerAsset>(tab.LoadedAsset);
    if (!playerAsset)
    {
        playerAsset = CreateRef<PlayerAsset>();
        playerAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = playerAsset;
    }
    if (!playerAsset)
        return;

    TimeGUI::PushItemWidth(Max(80.0f, TimeGUI::GetContentRegionAvail().x * 0.52f));
    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Appearance & Sprite");

    TEString currentSprite = playerAsset->GetSpritePath();
    if (m_LastAppearanceSyncPath != currentSprite)
    {
        m_LastAppearanceSyncPath = currentSprite;
        if (currentSprite.EndsWith(".teflipbook", ESearchCase::IgnoreCase))
            m_AppearanceKindIdx = 2;
        else if (currentSprite.EndsWith(".tespritesheet", ESearchCase::IgnoreCase) ||
                 currentSprite.EndsWith(".tesheet", ESearchCase::IgnoreCase))
            m_AppearanceKindIdx = 3;
        else if (currentSprite.EndsWith(".tetexture", ESearchCase::IgnoreCase) ||
                 currentSprite.EndsWith(".png", ESearchCase::IgnoreCase) ||
                 currentSprite.EndsWith(".jpg", ESearchCase::IgnoreCase))
            m_AppearanceKindIdx = 1;
        else
            m_AppearanceKindIdx = 0;
    }

    const char *appearanceKinds[] = {"Sprite", "Texture", "FlipBook", "SpriteSheet"};
    if (TimeGUI::Combo("Visual Type", &m_AppearanceKindIdx, appearanceKinds, 4))
    {
        playerAsset->SetSpritePath("");
        currentSprite = "";
        m_LastAppearanceSyncPath = "";
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    const char *pickerType = appearanceKinds[m_AppearanceKindIdx];
    if (EditorUtils::DrawAssetPathPicker("Appearance", currentSprite, pickerType))
    {
        playerAsset->SetSpritePath(currentSprite);
        m_LastAppearanceSyncPath = currentSprite;
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Separator();
    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Movement Physics");

    const char *modeNames[] = {"Walk", "Run", "Fall", "Fly", "TopDown"};
    const TEString &curMode = playerAsset->GetDefaultMovementMode();
    int modeIdx = 0;
    if (curMode == "Run") modeIdx = 1;
    else if (curMode == "Fall") modeIdx = 2;
    else if (curMode == "Fly") modeIdx = 3;
    else if (curMode == "TopDown") modeIdx = 4;

    if (TimeGUI::Combo("Default Mode", &modeIdx, modeNames, 5))
    {
        playerAsset->SetDefaultMovementMode(modeNames[modeIdx]);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    float maxSpeed = playerAsset->GetMaxSpeed();
    if (TimeGUI::SliderFloat("Max Speed", &maxSpeed, 1.0f, 50.0f, "%.1f u/s"))
    {
        playerAsset->SetMaxSpeed(maxSpeed);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    float acceleration = playerAsset->GetAcceleration();
    if (TimeGUI::SliderFloat("Acceleration", &acceleration, 1.0f, 100.0f, "%.1f"))
    {
        playerAsset->SetAcceleration(acceleration);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    float friction = playerAsset->GetFriction();
    if (TimeGUI::SliderFloat("Friction", &friction, 0.0f, 50.0f, "%.1f"))
    {
        playerAsset->SetFriction(friction);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    const TEString &activeMode = playerAsset->GetDefaultMovementMode();
    if (activeMode == "Walk" || activeMode == "Run" || activeMode == "Fall")
    {
        float jumpForce = playerAsset->GetJumpForce();
        if (TimeGUI::SliderFloat("Jump Force", &jumpForce, 1.0f, 50.0f, "%.1f"))
        {
            playerAsset->SetJumpForce(jumpForce);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
    }

    TEVector2 colliderSize = playerAsset->GetColliderSize();
    if (TimeGUI::DragFloat2("Collider Size", &colliderSize.x, 0.05f, 0.1f, 10.0f))
    {
        playerAsset->SetColliderSize(colliderSize);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
    TimeGUI::PopItemWidth();
}

void PlayerAssetEditor::OnDrawHierarchyPanel(EditorTab &tab)
{
    auto playerAsset = DynamicCastRef<PlayerAsset>(tab.LoadedAsset);
    if (!playerAsset)
    {
        playerAsset = CreateRef<PlayerAsset>();
        playerAsset->LoadFromFile(tab.AssetPath);
        tab.LoadedAsset = playerAsset;
    }
    if (!playerAsset)
        return;

    static const TEArray<TEString> s_PlayerAllowedComponents = {
        "TransformComponent", "TagComponent", "SpriteComponent", "AnimatedSpriteComponent",
        "FlipBookComponent", "AnimationStateMachine2DComponent", "ProceduralSpriteComponent",
        "BoxColliderComponent", "CircleColliderComponent", "CapsuleColliderComponent",
        "PolygonColliderComponent", "TriangleColliderComponent", "RigidBody2DComponent",
        "StaticBody2DComponent", "CharacterBody2DComponent", "Area2DComponent",
        "PlayerMovementComponent2D", "PlayerCameraComponent", "AudioSource2DComponent",
        "AudioListenerComponent", "InputComponent", "ScriptComponent",
        "StateTreeComponent", "TimerComponent", "VisibilityNotifierComponent"
    };
    if (m_ECSHierarchyPanel.Draw(playerAsset->GetComponents(), "PlayerAddCompPopup", s_PlayerAllowedComponents))
    {
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

void PlayerAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    // Auto-generate player script template if empty
    if (outScript.IsEmpty())
    {
        outScript = "class PlayerController : TComponent\n\n"
                    "    on_ready() {\n"
                    "        TE_CORE_INFO(\"Player ready.\");\n"
                    "    }\n"
                    "\n"
                    "    on_update(float dt) {\n"
                    "    }\n";
    }
}

bool PlayerAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    TScriptDiagnostic diag;
    if (!TScriptParser::ValidateSource(inScript, &diag))
    {
        outError = diag.message;
        return false;
    }

    if (outGraph.GetNodes().IsEmpty())
    {
        auto eventNode = CreateRef<GraphNode>();
        eventNode->ID = 1;
        eventNode->Title = "OnReady";
        eventNode->NodeType = "EventNode";
        eventNode->Position = TEVector2(80.0f, 120.0f);

        GraphPinType flowPinType(GraphPinKind::Flow, "Exec", TEColor(1.0f, 1.0f, 1.0f, 1.0f));
        eventNode->OutputPins.Add(GraphPin(101, 1, "Exec", flowPinType, PinDirection::Output));

        auto moveNode = CreateRef<GraphNode>();
        moveNode->ID = 2;
        moveNode->Title = "HandleMovement";
        moveNode->NodeType = "MovementNode";
        moveNode->Position = TEVector2(360.0f, 120.0f);
        moveNode->InputPins.Add(GraphPin(201, 2, "Exec", flowPinType, PinDirection::Input));

        outGraph.GetNodes().Add(eventNode);
        outGraph.GetNodes().Add(moveNode);
        outGraph.GetConnections().Add(GraphConnection(1, 1, 101, 2, 201));
    }
    return true;
}
