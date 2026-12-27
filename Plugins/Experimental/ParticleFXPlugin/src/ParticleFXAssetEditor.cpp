#include "PreRequisites.h"
#include "ParticleFXAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "TimeGUI.hpp"

ParticleFXAssetEditor::ParticleFXAssetEditor()
{
    ParticleEmitterConfig cfg;
    cfg.Name = "FX_SampleSparks";
    cfg.SpawnRate = 60.0f;
    cfg.LifetimeMin = 0.8f;
    cfg.LifetimeMax = 1.6f;
    cfg.InitialVelocity = TEVector2(0.0f, 120.0f);
    cfg.VelocitySpread = 45.0f;
    cfg.Gravity = TEVector2(0.0f, -98.0f);
    cfg.SizeStart = 12.0f;
    cfg.SizeEnd = 2.0f;
    cfg.ColorStart = TEColor(1.0f, 0.6f, 0.1f, 1.0f);
    cfg.ColorEnd = TEColor(1.0f, 0.1f, 0.1f, 0.0f);
    m_Emitter.Configure(cfg);
}

TEString ParticleFXAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "ParticleFX: " + name +
           "\n"
           "MaxParticles: 512\n"
           "SpawnRate: 60.0\n"
           "LifetimeMin: 0.8\n"
           "LifetimeMax: 1.6\n"
           "SizeStart: 12.0\n"
           "SizeEnd: 2.0\n"
           "Gravity: 0.0 -98.0\n"
           "InitialVelocity: 0.0 120.0\n"
           "VelocitySpread: 45.0\n"
           "---TSCRIPT---\n"
           "// ParticleFX TScript\n"
           "on_ready() {\n"
           "}\n";
}

void ParticleFXAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(min, max, 0xFF2E120A, 4.0f);
    dl.AddRect(min, max, 0xFFFF7675, 4.0f, 1.0f);
    TEVector2 c((min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f);
    dl.AddCircleFilled(c, 4.0f, 0xFFFFEAA7, 12);
}

void ParticleFXAssetEditor::EnsureLoaded(EditorTab &tab)
{
    if (!tab.AssetPath.IsEmpty() && m_LoadedPath != tab.AssetPath)
    {
        m_LoadedPath = tab.AssetPath;
        m_Emitter.LoadFromFile(tab.AssetPath);
    }
}

void ParticleFXAssetEditor::OnDrawToolbar(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);

    if (TimeGUI::Button(m_SimPlaying ? "Pause" : "Play"))
        m_SimPlaying = !m_SimPlaying;

    TimeGUI::SameLine();
    if (TimeGUI::Button("Burst (+32)"))
        m_Emitter.EmitBurst(32, TEVector2(0.0f, 0.0f));

    TimeGUI::SameLine();
    if (TimeGUI::Button("Reset"))
        m_Emitter.Reset();

    TimeGUI::SameLine();
    const char *qualItems[] = {"Low (Potato)", "Medium", "High", "Ultra", "Auto"};
    TimeGUI::SetNextItemWidth(115.0f);
    if (TimeGUI::Combo("##PfxQual", &m_QualityIdx, qualItems, 5))
        ParticleEmitter::SetGlobalQualityTier(static_cast<EParticleQualityTier>(m_QualityIdx));

    TimeGUI::SameLine();
    const char *simItems[] = {"Auto", "CPU", "GPU", "Hybrid"};
    TimeGUI::SetNextItemWidth(85.0f);
    if (TimeGUI::Combo("##PfxSim", &m_SimModeIdx, simItems, 4))
        m_Emitter.GetConfig().SimMode = static_cast<EParticleSimMode>(m_SimModeIdx);
}

void ParticleFXAssetEditor::OnDrawPreview(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);

    if (m_SimPlaying)
        m_Emitter.Tick(1.0f / 60.0f, TEVector2(0.0f, 0.0f));

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float32 w = avail.x > 64.0f ? avail.x : 256.0f;
    float32 h = (avail.y - 22.0f) > 64.0f ? (avail.y - 22.0f) : 140.0f;

    TEVector2 pos = TimeGUI::GetCursorScreenPos();
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();

    // Dark warm studio backdrop matching previous ParticleAssetEditor
    dl.AddRectFilled(pos, TEVector2(pos.x + w, pos.y + h),
                     TimeGUI::ColorConvertFloat4ToU32(TEVector4(0.08f, 0.06f, 0.07f, 1.0f)), 4.0f);

    TimeGUI::Dummy(TEVector2(w, h));
    if (TimeGUI::IsItemHovered())
    {
        float32 wheel = TimeGUI::GetIO().MouseWheel;
        if (wheel != 0.0f)
        {
            m_PreviewZoom *= (wheel > 0.0f) ? 1.12f : (1.0f / 1.12f);
            if (m_PreviewZoom < 0.2f)
                m_PreviewZoom = 0.2f;
            if (m_PreviewZoom > 4.0f)
                m_PreviewZoom = 4.0f;
        }
    }

    dl.PushClipRect(pos, TEVector2(pos.x + w, pos.y + h), true);

    TEVector2 origin(pos.x + w * 0.5f, pos.y + h * 0.78f);
    const auto &pool = m_Emitter.GetParticles();
    uint32 count = pool.GetCount();
    for (uint32 i = 0; i < count; ++i)
    {
        TEVector2 p(origin.x + pool.PosX[i] * m_PreviewZoom, origin.y - pool.PosY[i] * m_PreviewZoom);
        float32 rad = pool.Size[i] * 0.5f * m_PreviewZoom;
        if (rad < 1.0f)
            rad = 1.0f;

        float32 r = pool.ColorR[i];
        float32 g = pool.ColorG[i];
        float32 b = pool.ColorB[i];
        float32 a = pool.ColorA[i];

        // 1. Soft outer glow halo
        uint32 haloCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(r, g * 0.85f, b * 0.6f, a * 0.20f));
        dl.AddCircleFilled(p, rad * 1.48f, haloCol, 20);

        // 2. Mid flame body
        uint32 bodyCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(r, g, b, a * 0.62f));
        dl.AddCircleFilled(p, rad, bodyCol, 20);

        // 3. Hot luminous inner core
        float32 cr = r + (1.0f - r) * 0.55f;
        float32 cg = g + (1.0f - g) * 0.45f;
        float32 cb = b + (1.0f - b) * 0.35f;
        uint32 coreCol = TimeGUI::ColorConvertFloat4ToU32(TEVector4(cr, cg, cb, a * 0.85f));
        dl.AddCircleFilled(p, rad * 0.52f, coreCol, 16);
    }

    // Emitter nozzle marker
    dl.AddCircle(origin, 5.0f * m_PreviewZoom, 0xFFFF7675, 16, 1.5f);
    dl.PopClipRect();

    TEString stats = "Active Particles: " + TEString::FromInt(static_cast<int32>(count)) + " / " +
                     TEString::FromInt(static_cast<int32>(pool.GetCapacity())) + "   |   Zoom: " +
                     TEString::FromFloat(m_PreviewZoom) + "x (Scroll)";
    TimeGUI::Text(stats.c_str());
}

void ParticleFXAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    DrawVariableContainer(tab, state);
    TimeGUI::Separator();
    if (TimeGUI::CollapsingHeader("Emitter Parameters"))
    {
        OnDrawInspector(tab, state);
    }
}

bool ParticleFXAssetEditor::SaveSource(EditorTab &tab, const TEString &source)
{
    if (tab.AssetPath.IsEmpty())
        return false;

    EnsureLoaded(tab);
    const auto &cfg = m_Emitter.GetConfig();
    TEString name = tab.AssetPath.GetStem();
    TEString content;
    content += "ParticleFX: " + name + "\n";
    content += "BlendMode: " + TEString::FromInt(static_cast<int32>(cfg.BlendMode)) + "\n";
    content += "MaxParticles: " + TEString::FromInt(static_cast<int32>(m_Emitter.GetParticles().GetCapacity())) + "\n";
    content += "SpawnRate: " + TEString::FromFloat(cfg.SpawnRate) + "\n";
    content += "LifetimeMin: " + TEString::FromFloat(cfg.LifetimeMin) + "\n";
    content += "LifetimeMax: " + TEString::FromFloat(cfg.LifetimeMax) + "\n";
    content += "SizeStart: " + TEString::FromFloat(cfg.SizeStart) + "\n";
    content += "SizeEnd: " + TEString::FromFloat(cfg.SizeEnd) + "\n";
    content += "Gravity: " + TEString::FromFloat(cfg.Gravity.x) + " " + TEString::FromFloat(cfg.Gravity.y) + "\n";
    content += "InitialVelocity: " + TEString::FromFloat(cfg.InitialVelocity.x) + " " +
               TEString::FromFloat(cfg.InitialVelocity.y) + "\n";
    content += "VelocitySpread: " + TEString::FromFloat(cfg.VelocitySpread) + "\n";
    content += "Drag: " + TEString::FromFloat(cfg.Drag) + "\n";
    auto cs = cfg.ColorStart.GetValue();
    auto ce = cfg.ColorEnd.GetValue();
    content += "ColorStart: " + TEString::FromFloat(cs.r) + " " + TEString::FromFloat(cs.g) + " " +
               TEString::FromFloat(cs.b) + " " + TEString::FromFloat(cs.a) + "\n";
    content += "ColorEnd: " + TEString::FromFloat(ce.r) + " " + TEString::FromFloat(ce.g) + " " +
               TEString::FromFloat(ce.b) + " " + TEString::FromFloat(ce.a) + "\n";
    for (size_t i = 0; i < cfg.ModulePaths.Num(); ++i)
        content += "Module: " + cfg.ModulePaths[i] + "\n";
    if (!cfg.ParamCollectionPath.IsEmpty())
        content += "ParamCollection: " + cfg.ParamCollectionPath + "\n";
    if (!cfg.SubEmitterOnDeathPath.IsEmpty())
    {
        content += "SubEmitterOnDeath: " + cfg.SubEmitterOnDeathPath + "\n";
        content += "SubEmitterOnDeathBurst: " + TEString::FromInt(cfg.SubEmitterOnDeathBurst) + "\n";
    }
    if (!cfg.SubEmitterOnCollisionPath.IsEmpty())
    {
        content += "SubEmitterOnCollision: " + cfg.SubEmitterOnCollisionPath + "\n";
        content += "SubEmitterOnCollisionBurst: " + TEString::FromInt(cfg.SubEmitterOnCollisionBurst) + "\n";
    }
    content += "---TSCRIPT---\n";
    content += source;
    m_Emitter.GetConfig().TScriptSource = source;
    m_Emitter.CompileScripts();
    return TEFileSystem::WriteAllText(tab.AssetPath, content);
}

void ParticleFXAssetEditor::OnDrawInspector(EditorTab &tab, DualViewTabState &state)
{
    (void)state;
    EnsureLoaded(tab);

    auto &cfg = m_Emitter.GetConfig();
    TimeGUI::Text("Emitter Parameters");
    TimeGUI::Separator();

    const char *blendModes[] = {"Alpha", "Additive", "Multiply", "Premultiplied"};
    int blendIdx = static_cast<int>(cfg.BlendMode);
    if (TimeGUI::Combo("Blend Mode", &blendIdx, blendModes, 4))
        cfg.BlendMode = static_cast<EParticleBlendMode>(blendIdx);

    TimeGUI::DragFloat("Spawn Rate", &cfg.SpawnRate, 1.0f, 0.0f, 2000.0f);
    TimeGUI::DragFloat("Lifetime Min", &cfg.LifetimeMin, 0.05f, 0.05f, 10.0f);
    TimeGUI::DragFloat("Lifetime Max", &cfg.LifetimeMax, 0.05f, 0.05f, 10.0f);
    TimeGUI::DragFloat("Velocity Spread", &cfg.VelocitySpread, 1.0f, 0.0f, 500.0f);
    TimeGUI::DragFloat("Size Start", &cfg.SizeStart, 0.25f, 1.0f, 128.0f);
    TimeGUI::DragFloat("Size End", &cfg.SizeEnd, 0.25f, 0.0f, 128.0f);
    TimeGUI::DragFloat("Drag", &cfg.Drag, 0.01f, 0.0f, 5.0f);

    float32 vel[2] = {cfg.InitialVelocity.x, cfg.InitialVelocity.y};
    if (TimeGUI::DragFloat2("Initial Velocity", vel, 1.0f))
        cfg.InitialVelocity = TEVector2(vel[0], vel[1]);

    float32 grav[2] = {cfg.Gravity.x, cfg.Gravity.y};
    if (TimeGUI::DragFloat2("Gravity", grav, 1.0f))
        cfg.Gravity = TEVector2(grav[0], grav[1]);

    auto cs = cfg.ColorStart.GetValue();
    float32 csArr[4] = {cs.r, cs.g, cs.b, cs.a};
    if (TimeGUI::ColorEdit4("Color Start", csArr))
        cfg.ColorStart = TEColor(csArr[0], csArr[1], csArr[2], csArr[3]);

    auto ce = cfg.ColorEnd.GetValue();
    float32 ceArr[4] = {ce.r, ce.g, ce.b, ce.a};
    if (TimeGUI::ColorEdit4("Color End", ceArr))
        cfg.ColorEnd = TEColor(ceArr[0], ceArr[1], ceArr[2], ceArr[3]);

    TimeGUI::Separator();
    TimeGUI::Checkbox("Floor Collision", &cfg.EnableCollision);
    if (cfg.EnableCollision)
    {
        TimeGUI::DragFloat("Floor Y", &cfg.CollisionFloorY, 1.0f);
        TimeGUI::SliderFloat("Restitution", &cfg.Restitution, 0.0f, 1.0f);
    }

    TimeGUI::Separator();
    TimeGUI::Text("Modules & Chaining");

    bool depsChanged = false;
    auto drawAssetPicker = [&](const char *label, const char *assetType, TEString &targetPath)
    {
        auto items = AssetRegistry::GetAssetsByType(assetType);
        TEString preview = targetPath.IsEmpty() ? "(None)" : targetPath.GetFilename();
        if (TimeGUI::BeginCombo(label, preview.c_str()))
        {
            if (TimeGUI::Selectable("(None)", targetPath.IsEmpty()))
            {
                targetPath = "";
                depsChanged = true;
            }
            for (size_t i = 0; i < items.Num(); ++i)
            {
                const TEString &fullPath = items[i].Value;
                const TEString name = fullPath.GetFilename();
                const bool selected = (targetPath == fullPath || targetPath == name);
                if (TimeGUI::Selectable(name.c_str(), selected))
                {
                    targetPath = name;
                    depsChanged = true;
                }
            }
            TimeGUI::EndCombo();
        }
    };

    drawAssetPicker("Param Collection", "ParticleParamCollection", cfg.ParamCollectionPath);

    TimeGUI::Spacing();
    TimeGUI::Text("Modules");
    int32 removeModIdx = -1;
    for (size_t i = 0; i < cfg.ModulePaths.Num(); ++i)
    {
        TimeGUI::PushID(static_cast<int>(i));
        TEString modLabel = "Module " + TEString::FromInt(static_cast<int32>(i + 1));
        drawAssetPicker(modLabel.c_str(), "ParticleModule", cfg.ModulePaths[i]);
        TimeGUI::SameLine();
        if (TimeGUI::Button("X"))
            removeModIdx = static_cast<int32>(i);
        TimeGUI::PopID();
    }
    if (removeModIdx >= 0)
    {
        cfg.ModulePaths.RemoveAt(static_cast<size_t>(removeModIdx));
        depsChanged = true;
    }
    if (TimeGUI::Button("+ Add Module"))
    {
        cfg.ModulePaths.Add("");
    }

    TimeGUI::Spacing();
    drawAssetPicker("OnDeath SubEmitter", "ParticleFX", cfg.SubEmitterOnDeathPath);
    if (!cfg.SubEmitterOnDeathPath.IsEmpty())
    {
        if (TimeGUI::DragInt("OnDeath Burst", &cfg.SubEmitterOnDeathBurst, 1, 0, 32))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    drawAssetPicker("OnCollision SubEmitter", "ParticleFX", cfg.SubEmitterOnCollisionPath);
    if (!cfg.SubEmitterOnCollisionPath.IsEmpty())
    {
        if (TimeGUI::DragInt("OnCollision Burst", &cfg.SubEmitterOnCollisionBurst, 1, 0, 32))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    if (depsChanged)
    {
        m_Emitter.ReloadDependencies();
        m_Emitter.CompileScripts();
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

TEString ParticleModuleAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "ParticleModule: " + name +
           "\n"
           "Param: Strength|float|1.0\n"
           "---TSCRIPT---\n"
           "// Reusable ParticleModule TScript\n"
           "on_update(float dt) {\n"
           "}\n";
}

void ParticleModuleAssetEditor::OnDrawBottomRight(EditorTab &tab, DualViewTabState &state)
{
    TimeGUI::TextColored(TEColor(1.0f, 0.72f, 0.35f, 1.0f), "Particle Module");
    const char *stages[] = {"Spawn", "Update", "Collision", "Render"};
    TimeGUI::SetNextItemWidth(160.0f);
    TimeGUI::Combo("Stage", &m_StageIdx, stages, 4);
    TimeGUI::Separator();
    DrawVariableContainer(tab, state);
}

void ParticleModuleAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    dl.AddRectFilled(min, max, 0xFF2E120A, 4.0f);
    dl.AddRect(min, max, 0xFFFDCB6E, 4.0f, 1.0f);
}
