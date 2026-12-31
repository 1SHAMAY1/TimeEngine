#include "PreRequisites.h"
#include "Editor/ECS/UICaptureSystem.hpp"
#include "Application.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/ECS/EditorSystems.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "EditorLayoutManager.hpp"
#include "Log.h"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

#include <cstdio>

enum class EUICaptureDriverPhase : uint8_t
{
    Idle = 0,
    Running,
    Finished
};

struct UICaptureDriverState
{
    UICaptureConfig Config;
    EUICaptureDriverPhase Phase = EUICaptureDriverPhase::Idle;
    bool Initialized = false;
    bool AssetHostOnly = false;
    TEArray<UICaptureCatalogEntry> Queue;
    size_t CurrentIndex = 0u;
    uint32_t FrameInStep = 0u;
    bool CurrentPrepared = false;
    bool CurrentSupportsAudit = false;
    bool CurrentAuditChecked = false;
    bool CurrentAuditPassed = true;
    TEString CurrentAuditNote;
    bool AuditProbeInjected = false;
    TEVector2 AuditProbePos = TEVector2(0.0f, 0.0f);
    UIRect AuditTargetRect{0.0f, 0.0f, 0.0f, 0.0f};
    bool WaitingScreenshotFlush = false;
    TEArray<TEFunction<void()>> ActiveRestores;
    TEArray<TEString> TempFixtureFiles;
    TEArray<UICaptureManifestEntry> Manifest;
    int32_t AuditFailures = 0;
    int32_t SavedCount = 0;
};

static UICaptureDriverState &GetCaptureState()
{
    static UICaptureDriverState s_State;
    return s_State;
}

static char ToLowerAscii(char c)
{
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

static TEString StripSpacesLower(const TEString &s)
{
    TEString out;
    for (size_t i = 0; i < s.Length(); ++i)
    {
        const char c = s[i];
        if (c == ' ' || c == '_' || c == '-')
            continue;
        out.Append(ToLowerAscii(c));
    }
    return out;
}

static bool EqualsFlexibleId(const TEString &a, const TEString &b)
{
    if (a.Equals(b, ESearchCase::IgnoreCase))
        return true;
    return StripSpacesLower(a) == StripSpacesLower(b);
}

static TEString SanitizeFilenamePart(const TEString &raw)
{
    TEString out;
    for (size_t i = 0; i < raw.Length(); ++i)
    {
        const char c = raw[i];
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_')
            out.Append(c);
        else if (c == '/' || c == '\\' || c == '+' || c == ' ' || c == ':')
            out.Append('_');
    }
    if (out.IsEmpty())
        out = "target";
    return out;
}

static TEString EscapeJsonString(const TEString &s)
{
    TEString out;
    for (size_t i = 0; i < s.Length(); ++i)
    {
        const char c = s[i];
        if (c == '\\')
            out += "\\\\";
        else if (c == '"')
            out += "\\\"";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        else
            out.Append(c);
    }
    return out;
}

static TEString ScopeToSettingsPrefix(ESettingsScope scope)
{
    switch (scope)
    {
    case ESettingsScope::Editor:
        return "Editor";
    case ESettingsScope::Project:
        return "Project";
    case ESettingsScope::User:
        return "User";
    case ESettingsScope::Plugin:
        return "Plugin";
    }
    return "Editor";
}

void UICaptureSystem::RegisterCLIFlags()
{
    const uint32 mask = TECast<uint32>(ECLITargetApp::Editor) | TECast<uint32>(ECLITargetApp::AssetHost);
    CLIRegistry &cli = CLIRegistry::Get();
    cli.RegisterFlag({"capture-list", "", "List all synthesized UI capture targets and sub-states, then exit", "false",
                      ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"capture-target", "",
                      "Capture a single target or '+' stacked targets (e.g. mode/TilemapPainter+modal/save)", "",
                      ECLIFlagType::String, mask});
    cli.RegisterFlag({"capture-targets", "",
                      "Capture all targets matching comma-separated globs (e.g. modal/*,mode/*,floating/*)", "",
                      ECLIFlagType::String, mask});
    cli.RegisterFlag({"capture-all", "", "Capture all discovered UI / Asset Editor targets into --capture-dir", "false",
                      ECLIFlagType::Bool, mask});
    cli.RegisterFlag({"capture-dir", "", "Output directory for batch screenshot captures and capture_manifest.json",
                      "Artifacts/EditorScreenshots", ECLIFlagType::String, mask});
    cli.RegisterFlag({"capture-region", "", "Screenshot region: full | active-window | active-modal | viewport", "full",
                      ECLIFlagType::String, mask});
    cli.RegisterFlag({"capture-frames", "", "Warmup frames before capturing each target", "4", ECLIFlagType::Int, mask});
    cli.RegisterFlag({"capture-input-audit", "",
                      "Run deterministic input-leak audit probes on captured modals/floating targets", "false",
                      ECLIFlagType::Bool, mask});
}

EUICaptureRegion UICaptureSystem::ParseRegion(const TEString &str)
{
    const TEString lower = str.Trim().ToLower();
    if (lower == "active-window" || lower == "activewindow" || lower == "window")
        return EUICaptureRegion::ActiveWindow;
    if (lower == "active-modal" || lower == "activemodal" || lower == "modal")
        return EUICaptureRegion::ActiveModal;
    if (lower == "viewport" || lower == "scene-viewport" || lower == "scene")
        return EUICaptureRegion::Viewport;
    return EUICaptureRegion::Full;
}

TEString UICaptureSystem::RegionToString(EUICaptureRegion region)
{
    switch (region)
    {
    case EUICaptureRegion::ActiveWindow:
        return "active-window";
    case EUICaptureRegion::ActiveModal:
        return "active-modal";
    case EUICaptureRegion::Viewport:
        return "viewport";
    case EUICaptureRegion::Full:
    default:
        return "full";
    }
}

TEString UICaptureSystem::CategoryToString(EUICaptureCategory cat)
{
    switch (cat)
    {
    case EUICaptureCategory::Screen:
        return "screen";
    case EUICaptureCategory::Panel:
        return "panel";
    case EUICaptureCategory::FloatingPanel:
        return "floating";
    case EUICaptureCategory::SettingsPage:
        return "settings";
    case EUICaptureCategory::Modal:
        return "modal";
    case EUICaptureCategory::Mode:
        return "mode";
    case EUICaptureCategory::SubMode:
        return "mode";
    case EUICaptureCategory::AssetEditor:
        return "editor";
    case EUICaptureCategory::Popup:
        return "popup";
    }
    return "screen";
}

UICaptureConfig UICaptureSystem::ParseConfig(const CLIParsedArgs &args)
{
    UICaptureConfig cfg;
    cfg.ListOnly = args.GetBool("capture-list", false);
    cfg.CaptureAll = args.GetBool("capture-all", false);
    cfg.InputAudit = args.GetBool("capture-input-audit", false);
    cfg.SingleTarget = args.GetString("capture-target").Trim();
    cfg.TargetGlobs = args.GetString("capture-targets").Trim();
    cfg.OutputPath = args.GetString("capture-ui").Trim();
    cfg.OutputDir = args.GetString("capture-dir", "Artifacts/EditorScreenshots").Trim();
    if (cfg.OutputDir.IsEmpty())
        cfg.OutputDir = "Artifacts/EditorScreenshots";
    cfg.Region = ParseRegion(args.GetString("capture-region", "full"));
    const int frames = args.GetInt("capture-frames", 4);
    cfg.WarmupFrames = (frames > 0) ? static_cast<uint32_t>(frames) : 4u;
    return cfg;
}

void UICaptureSystem::SetActiveConfig(const UICaptureConfig &cfg)
{
    auto &st = GetCaptureState();
    ResetSession();
    st.Config = cfg;
    if (cfg.HasCaptureRequest())
        st.Phase = EUICaptureDriverPhase::Running;
}

const UICaptureConfig &UICaptureSystem::GetActiveConfig() { return GetCaptureState().Config; }

bool UICaptureSystem::HasActiveCaptureSession()
{
    const auto &st = GetCaptureState();
    return st.Phase == EUICaptureDriverPhase::Running && st.Config.HasCaptureRequest();
}

void UICaptureSystem::ResetSession()
{
    auto &st = GetCaptureState();
    RestoreTargetStack(st.ActiveRestores);
    TimeGUI::ClearAuditPointer();
    st.Config = UICaptureConfig();
    st.Phase = EUICaptureDriverPhase::Idle;
    st.Initialized = false;
    st.AssetHostOnly = false;
    st.Queue.Clear();
    st.CurrentIndex = 0u;
    st.FrameInStep = 0u;
    st.CurrentPrepared = false;
    st.CurrentSupportsAudit = false;
    st.CurrentAuditChecked = false;
    st.CurrentAuditPassed = true;
    st.CurrentAuditNote.Clear();
    st.AuditProbeInjected = false;
    st.WaitingScreenshotFlush = false;
    st.Manifest.Clear();
    st.AuditFailures = 0;
    st.SavedCount = 0;
}

static void AppendUniqueCatalogEntry(TEArray<UICaptureCatalogEntry> &out, const UICaptureCatalogEntry &entry)
{
    for (size_t i = 0; i < out.Num(); ++i)
    {
        if (out[i].Id.Equals(entry.Id, ESearchCase::IgnoreCase))
            return;
    }
    out.Add(entry);
}

TEArray<UICaptureCatalogEntry> UICaptureSystem::SynthesizeCatalog(bool assetHostOnly)
{
    EditorWorld::EnsureTier0AssetEditors();

    TEArray<UICaptureCatalogEntry> out;

    // 1. Explicit decentralized capture targets (ProjectHub screens, popups, plugin custom surfaces)
    const auto &customTargets = EditorWorld::GetCaptureTargets();
    for (size_t i = 0; i < customTargets.Num(); ++i)
    {
        const auto &t = customTargets[i];
        if (t.TargetId.IsEmpty())
            continue;
        AppendUniqueCatalogEntry(out, {t.TargetId, t.Category, t.Description, t.SupportsInputAudit, false});
        if (t.EnumerateSubStatesFn)
        {
            const TEArray<TEString> subs = t.EnumerateSubStatesFn();
            for (size_t s = 0; s < subs.Num(); ++s)
            {
                if (!subs[s].IsEmpty())
                {
                    AppendUniqueCatalogEntry(
                        out, {t.TargetId + "/" + subs[s], t.Category, t.Description, t.SupportsInputAudit, false});
                }
            }
        }
    }

    if (!assetHostOnly)
    {
        // 2. Panels (docked + floating + internal sub-states)
        const auto &panels = EditorWorld::GetPanels();
        for (size_t i = 0; i < panels.Num(); ++i)
        {
            const auto &p = panels[i];
            if (p.PanelId.IsEmpty())
                continue;
            const TEString dockedId = "panel/" + p.PanelId;
            const TEString floatId = "floating/" + p.PanelId;
            AppendUniqueCatalogEntry(out, {dockedId, EUICaptureCategory::Panel, p.Title, false, false});
            AppendUniqueCatalogEntry(out, {floatId, EUICaptureCategory::FloatingPanel, p.Title + " (Floating)", true,
                                           false});

            if (p.EnumerateSubStatesFn)
            {
                const TEArray<TEString> subs = p.EnumerateSubStatesFn();
                for (size_t s = 0; s < subs.Num(); ++s)
                {
                    if (subs[s].IsEmpty())
                        continue;
                    AppendUniqueCatalogEntry(
                        out, {dockedId + "/" + subs[s], EUICaptureCategory::Panel, p.Title + " > " + subs[s], false,
                              false});
                    AppendUniqueCatalogEntry(out, {floatId + "/" + subs[s], EUICaptureCategory::FloatingPanel,
                                                   p.Title + " > " + subs[s] + " (Floating)", true, false});
                }
            }
        }

        // 3. Settings Pages (Editor | Project | User | Plugin)
        const auto &pages = EditorWorld::GetSettingsPages();
        for (size_t i = 0; i < pages.Num(); ++i)
        {
            const auto &pg = pages[i];
            if (pg.PageId.IsEmpty())
                continue;
            const TEString id = "settings/" + ScopeToSettingsPrefix(pg.Scope) + "/" + pg.PageId;
            AppendUniqueCatalogEntry(out, {id, EUICaptureCategory::SettingsPage, pg.DisplayName, true, false});
        }

        // 4. Editor Modes + SubModes
        const auto &modes = EditorWorld::GetModes();
        for (size_t i = 0; i < modes.Num(); ++i)
        {
            const auto &m = modes[i];
            if (m.ModeId.IsEmpty())
                continue;
            const TEString modeId = "mode/" + m.ModeId;
            AppendUniqueCatalogEntry(out, {modeId, EUICaptureCategory::Mode, m.Name, false, false});
            if (m.EnumerateSubModesFn)
            {
                const TEArray<TEString> subs = m.EnumerateSubModesFn();
                for (size_t s = 0; s < subs.Num(); ++s)
                {
                    if (!subs[s].IsEmpty())
                    {
                        AppendUniqueCatalogEntry(
                            out, {modeId + "/" + subs[s], EUICaptureCategory::SubMode, m.Name + " > " + subs[s], false,
                                  false});
                    }
                }
            }
        }
    }

    // 5. Top-Most Modals + Sub-Tabs (available in both TimeEditor and AssetEditorHost)
    const auto &modals = EditorWorld::GetModals();
    for (size_t i = 0; i < modals.Num(); ++i)
    {
        const auto &m = modals[i];
        if (m.ModalId.IsEmpty() || !m.OpenForCaptureFn)
            continue;
        const TEString baseId = "modal/" + m.ModalId;
        AppendUniqueCatalogEntry(out, {baseId, EUICaptureCategory::Modal, m.Title, true, false});
        if (m.EnumerateSubStatesFn)
        {
            const TEArray<TEString> subs = m.EnumerateSubStatesFn();
            for (size_t s = 0; s < subs.Num(); ++s)
            {
                if (!subs[s].IsEmpty())
                {
                    AppendUniqueCatalogEntry(
                        out, {baseId + "/" + subs[s], EUICaptureCategory::Modal, m.Title + " > " + subs[s], true,
                              false});
                }
            }
        }
    }

    // 6. Asset Editors + Internal View States (Code / Graph / Inspector Sub-Tabs)
    const auto &editors = EditorWorld::GetAssetEditors();
    for (size_t i = 0; i < editors.Num(); ++i)
    {
        const auto &ed = editors[i];
        if (ed.AssetType.IsEmpty())
            continue;
        const TEString baseId = "editor/" + ed.AssetType;
        AppendUniqueCatalogEntry(out, {baseId, EUICaptureCategory::AssetEditor, ed.Description, false, false});
        if (ed.EnumerateViewStatesFn)
        {
            const TEArray<TEString> states = ed.EnumerateViewStatesFn();
            for (size_t s = 0; s < states.Num(); ++s)
            {
                if (states[s].IsEmpty())
                    continue;
                const bool isDefault = states[s].Equals("code", ESearchCase::IgnoreCase);
                AppendUniqueCatalogEntry(out, {baseId + "/" + states[s], EUICaptureCategory::AssetEditor,
                                               ed.AssetType + " (" + states[s] + ")", false, isDefault});
            }
        }
        else if (ed.SupportsGraphView && ed.SetGraphViewModeFn)
        {
            AppendUniqueCatalogEntry(
                out, {baseId + "/graph", EUICaptureCategory::AssetEditor, ed.AssetType + " (Graph)", false, false});
        }
    }

    return out;
}

TEString UICaptureSystem::FormatCatalogListing(bool assetHostOnly)
{
    const TEArray<UICaptureCatalogEntry> catalog = SynthesizeCatalog(assetHostOnly);
    TEString out = TEString::Format("=== TimeEngine Synthesized UI Capture Targets (%zu) ===\n", catalog.Num());
    for (size_t i = 0; i < catalog.Num(); ++i)
    {
        const auto &e = catalog[i];
        out += "  [" + CategoryToString(e.Category) + "] " + e.Id;
        if (e.SupportsInputAudit)
            out += "  (audit)";
        if (!e.Description.IsEmpty())
            out += "  -- " + e.Description;
        out += "\n";
    }
    return out;
}

bool UICaptureSystem::MatchesGlob(const TEString &pattern, const TEString &text)
{
    const size_t pLen = pattern.Length();
    const size_t tLen = text.Length();
    size_t p = 0u;
    size_t t = 0u;
    size_t starIdx = TEString::npos;
    size_t matchIdx = 0u;

    while (t < tLen)
    {
        if (p < pLen && (pattern[p] == '?' || ToLowerAscii(pattern[p]) == ToLowerAscii(text[t])))
        {
            ++p;
            ++t;
        }
        else if (p < pLen && pattern[p] == '*')
        {
            starIdx = p++;
            matchIdx = t;
        }
        else if (starIdx != TEString::npos)
        {
            p = starIdx + 1u;
            t = ++matchIdx;
        }
        else
        {
            return false;
        }
    }

    while (p < pLen && pattern[p] == '*')
        ++p;

    return p == pLen;
}

static bool MatchesPatternFlexible(const TEString &pattern, const TEString &targetId)
{
    if (UICaptureSystem::MatchesGlob(pattern, targetId))
        return true;
    // Allow space-stripped mode aliases such as "mode/TilemapPainter/*" matching "mode/Tilemap Painter/*"
    return UICaptureSystem::MatchesGlob(StripSpacesLower(pattern), StripSpacesLower(targetId));
}

TEArray<UICaptureCatalogEntry> UICaptureSystem::ResolveRequestedTargets(const UICaptureConfig &cfg, bool assetHostOnly)
{
    const TEArray<UICaptureCatalogEntry> catalog = SynthesizeCatalog(assetHostOnly);
    TEArray<UICaptureCatalogEntry> resolved;

    if (!cfg.SingleTarget.IsEmpty())
    {
        const TEString spec = cfg.SingleTarget.Trim();
        // Check if exact catalog match exists; otherwise treat as direct/composite '+' spec
        bool foundExact = false;
        for (size_t i = 0; i < catalog.Num(); ++i)
        {
            if (EqualsFlexibleId(catalog[i].Id, spec))
            {
                resolved.Add(catalog[i]);
                foundExact = true;
                break;
            }
        }
        if (!foundExact)
        {
            UICaptureCatalogEntry composite;
            composite.Id = spec;
            composite.Category = EUICaptureCategory::Screen;
            composite.SupportsInputAudit = spec.Contains("modal/", ESearchCase::IgnoreCase) ||
                                           spec.Contains("floating/", ESearchCase::IgnoreCase);
            if (spec.StartsWith("modal/", ESearchCase::IgnoreCase))
                composite.Category = EUICaptureCategory::Modal;
            else if (spec.StartsWith("mode/", ESearchCase::IgnoreCase))
                composite.Category = EUICaptureCategory::Mode;
            else if (spec.StartsWith("floating/", ESearchCase::IgnoreCase))
                composite.Category = EUICaptureCategory::FloatingPanel;
            else if (spec.StartsWith("panel/", ESearchCase::IgnoreCase))
                composite.Category = EUICaptureCategory::Panel;
            else if (spec.StartsWith("settings/", ESearchCase::IgnoreCase))
                composite.Category = EUICaptureCategory::SettingsPage;
            else if (spec.StartsWith("editor/", ESearchCase::IgnoreCase))
                composite.Category = EUICaptureCategory::AssetEditor;
            resolved.Add(composite);
        }
        return resolved;
    }

    if (!cfg.TargetGlobs.IsEmpty())
    {
        TEArray<TEString> rawPatterns = cfg.TargetGlobs.Split(',');
        for (size_t pi = 0; pi < rawPatterns.Num(); ++pi)
        {
            const TEString pat = rawPatterns[pi].Trim();
            if (pat.IsEmpty())
                continue;
            if (pat.Contains("+"))
            {
                UICaptureCatalogEntry composite;
                composite.Id = pat;
                composite.Category = EUICaptureCategory::Screen;
                composite.SupportsInputAudit = pat.Contains("modal/", ESearchCase::IgnoreCase) ||
                                               pat.Contains("floating/", ESearchCase::IgnoreCase);
                AppendUniqueCatalogEntry(resolved, composite);
                continue;
            }
            for (size_t ci = 0; ci < catalog.Num(); ++ci)
            {
                if (catalog[ci].IsDefaultSubView && pat.Contains("*"))
                    continue;
                if (MatchesPatternFlexible(pat, catalog[ci].Id))
                    AppendUniqueCatalogEntry(resolved, catalog[ci]);
            }
        }
        return resolved;
    }

    if (cfg.CaptureAll)
    {
        const EUICaptureCategory kOrder[] = {
            EUICaptureCategory::Screen,
            EUICaptureCategory::Panel,
            EUICaptureCategory::AssetEditor,
            EUICaptureCategory::Mode,
            EUICaptureCategory::SubMode,
            EUICaptureCategory::Modal,
            EUICaptureCategory::Popup,
            EUICaptureCategory::SettingsPage,
            EUICaptureCategory::FloatingPanel,
        };
        for (size_t oi = 0; oi < sizeof(kOrder) / sizeof(kOrder[0]); ++oi)
        {
            for (size_t ci = 0; ci < catalog.Num(); ++ci)
            {
                if (catalog[ci].IsDefaultSubView || catalog[ci].Category != kOrder[oi])
                    continue;
                if (assetHostOnly && catalog[ci].Category != EUICaptureCategory::AssetEditor)
                    continue;
                AppendUniqueCatalogEntry(resolved, catalog[ci]);
            }
        }
    }

    return resolved;
}

static bool PrepareSingleTargetSegment(const TEString &segment, bool &outSupportsAudit,
                                       TEArray<TEFunction<void()>> &outRestores)
{
    const TEString trimmed = segment.Trim();
    if (trimmed.IsEmpty())
        return false;

    // 1. Check explicit custom capture targets (full match or prefix/subState match)
    auto &customTargets = EditorWorld::GetCaptureTargets();
    for (size_t i = 0; i < customTargets.Num(); ++i)
    {
        auto &t = customTargets[i];
        if (EqualsFlexibleId(trimmed, t.TargetId))
        {
            if (t.SupportsInputAudit)
                outSupportsAudit = true;
            const bool ok = t.PrepareFn ? t.PrepareFn("") : true;
            if (ok && t.RestoreFn)
                outRestores.Add(t.RestoreFn);
            return ok;
        }
        const TEString prefix = t.TargetId + "/";
        if (trimmed.StartsWith(prefix, ESearchCase::IgnoreCase))
        {
            const TEString sub = trimmed.Mid(prefix.Length());
            if (t.SupportsInputAudit)
                outSupportsAudit = true;
            const bool ok = t.PrepareFn ? t.PrepareFn(sub) : true;
            if (ok && t.RestoreFn)
                outRestores.Add(t.RestoreFn);
            return ok;
        }
    }

    const int32 slash1 = trimmed.Find("/");
    if (slash1 < 0)
        return false;

    const TEString kind = trimmed.Left(static_cast<size_t>(slash1)).ToLower();
    const TEString rest = trimmed.Mid(static_cast<size_t>(slash1 + 1));
    const int32 slash2 = rest.Find("/");
    const TEString name = (slash2 >= 0) ? rest.Left(static_cast<size_t>(slash2)) : rest;
    const TEString subState = (slash2 >= 0) ? rest.Mid(static_cast<size_t>(slash2 + 1)) : TEString("");

    // 2. Panel / FloatingPanel
    if (kind == "panel" || kind == "floating")
    {
        const bool wantFloating = (kind == "floating");
        auto &panels = EditorWorld::GetPanels();
        EditorPanelComponent *panel = nullptr;
        for (size_t i = 0; i < panels.Num(); ++i)
        {
            if (EqualsFlexibleId(panels[i].PanelId, name) || EqualsFlexibleId(panels[i].Title, name))
            {
                panel = &panels[i];
                break;
            }
        }
        if (!panel)
            return false;

        const TEString panelId = panel->PanelId;
        const TEString winKey = panel->Title.IsEmpty() ? panel->PanelId : panel->Title;
        const bool prevOpen = panel->IsOpenFn ? panel->IsOpenFn() : panel->Open;
        const uint32_t prevDockNode = TimeGUI::GetWindowDockNode(winKey);
        const uint64_t prevFocus = panel->LastFocusFrame;

        if (wantFloating)
        {
            outSupportsAudit = true;
            if (prevDockNode != 0u)
                TimeGUI::UndockWindow(winKey);
            panel->LastFocusFrame = prevFocus + 100000u;
        }

        panel->Open = true;
        if (panel->SetOpenFn)
            panel->SetOpenFn(true);

        if (!wantFloating)
        {
            if (!TimeGUI::ActivateDockedWindowTab(winKey))
                TimeGUI::ActivateDockedWindowTab(panelId);
        }

        if (!subState.IsEmpty() && panel->SetSubStateFn)
            panel->SetSubStateFn(subState);

        outRestores.Add(
            [panelId, winKey, prevOpen, prevDockNode, prevFocus, wantFloating]()
            {
                if (EditorPanelComponent *p = EditorWorld::FindPanel(panelId))
                {
                    p->Open = prevOpen;
                    p->LastFocusFrame = prevFocus;
                    if (p->SetOpenFn)
                        p->SetOpenFn(prevOpen);
                }
                if (wantFloating && prevDockNode != 0u)
                {
                    if (TimeGUI::GetDockNodeRect(prevDockNode).W > 10.0f)
                    {
                        TimeGUI::DockBuilderDockWindow(winKey, prevDockNode);
                    }
                    else
                    {
                        const uint32_t rootId = EditorWorld::GetDockState().RootDockSpaceId;
                        if (rootId != 0u)
                            EditorLayoutManager::Get().BuildDefaultTopology(rootId, false);
                    }
                }
            });
        return true;
    }

    // 3. Settings Pages: settings/<Scope>/<PageId>
    if (kind == "settings")
    {
        const bool isProject = name.Equals("Project", ESearchCase::IgnoreCase);
        const TEString settingsPanelId = isProject ? "ProjectSettings" : "EditorSettings";
        EditorPanelComponent *panel = EditorWorld::FindPanel(settingsPanelId);
        if (!panel)
            return false;

        const TEString winKey = panel->Title.IsEmpty() ? panel->PanelId : panel->Title;
        const bool prevOpen = panel->IsOpenFn ? panel->IsOpenFn() : panel->Open;
        const uint32_t prevDockNode = TimeGUI::GetWindowDockNode(winKey);

        outSupportsAudit = true;
        if (prevDockNode != 0u)
            TimeGUI::UndockWindow(winKey);
        panel->Open = true;
        if (panel->SetOpenFn)
            panel->SetOpenFn(true);
        if (!subState.IsEmpty() && panel->SetSubStateFn)
            panel->SetSubStateFn(subState);

        outRestores.Add(
            [settingsPanelId, winKey, prevOpen, prevDockNode]()
            {
                if (EditorPanelComponent *p = EditorWorld::FindPanel(settingsPanelId))
                {
                    p->Open = prevOpen;
                    if (p->SetOpenFn)
                        p->SetOpenFn(prevOpen);
                }
                if (prevDockNode != 0u)
                {
                    if (TimeGUI::GetDockNodeRect(prevDockNode).W > 10.0f)
                    {
                        TimeGUI::DockBuilderDockWindow(winKey, prevDockNode);
                    }
                    else
                    {
                        const uint32_t rootId = EditorWorld::GetDockState().RootDockSpaceId;
                        if (rootId != 0u)
                            EditorLayoutManager::Get().BuildDefaultTopology(rootId, false);
                    }
                }
            });
        return true;
    }

    // 4. Modes + SubModes: mode/<ModeId>[/<SubMode>]
    if (kind == "mode")
    {
        auto &modes = EditorWorld::GetModes();
        EditorModeComponent *mode = nullptr;
        for (size_t i = 0; i < modes.Num(); ++i)
        {
            if (EqualsFlexibleId(modes[i].ModeId, name) || EqualsFlexibleId(modes[i].Name, name))
            {
                mode = &modes[i];
                break;
            }
        }
        if (!mode)
            return false;

        const TEString prevModeId = EditorWorld::GetActiveModeId();
        EditorWorld::SetActiveMode(mode->ModeId);
        if (!subState.IsEmpty() && mode->SetSubModeFn)
            mode->SetSubModeFn(subState);

        outRestores.Add([prevModeId]() { EditorWorld::SetActiveMode(prevModeId); });
        return true;
    }

    // 5. Modals + Sub-Tabs: modal/<ModalId>[/<SubState>]
    if (kind == "modal")
    {
        auto &modals = EditorWorld::GetModals();
        EditorModalComponent *modal = nullptr;
        for (size_t i = 0; i < modals.Num(); ++i)
        {
            if (EqualsFlexibleId(modals[i].ModalId, name) || EqualsFlexibleId(modals[i].Title, name))
            {
                modal = &modals[i];
                break;
            }
        }
        if (!modal || !modal->OpenForCaptureFn)
            return false;

        outSupportsAudit = true;
        const TEString modalId = modal->ModalId;
        modal->OpenForCaptureFn(subState);
        outRestores.Add(
            [modalId]()
            {
                if (EditorModalComponent *m = EditorWorld::FindModal(modalId))
                {
                    if (m->CloseForCaptureFn)
                        m->CloseForCaptureFn();
                }
            });
        return true;
    }

    // 6. Asset Editors + View States: editor/<AssetType>[/<ViewState>]
    if (kind == "editor")
    {
        EditorWorld::EnsureTier0AssetEditors();
        auto &descs = EditorWorld::GetAssetEditors();
        AssetEditorDescriptorComponent *desc = nullptr;
        for (size_t i = 0; i < descs.Num(); ++i)
        {
            if (EqualsFlexibleId(descs[i].AssetType, name))
            {
                desc = &descs[i];
                break;
            }
        }
        if (!desc)
            return false;

        const TEString assetType = desc->AssetType;
        TEString capturePath = "Capture_" + assetType + desc->Extension;
        if (desc->CreateDefaultTemplateFn)
        {
            const TEString fixtureDir = TEFileSystem::GetTempDirectory() / "TimeEngineCaptureFixtures";
            const TEString fixturePath = fixtureDir / ("Capture_" + assetType + desc->Extension);
            if (!TEFileSystem::Exists(fixturePath))
            {
                TEFileSystem::CreateDirectories(fixtureDir);
                TEString content = desc->CreateDefaultTemplateFn("Capture_" + assetType);
                if (desc->Extension.Equals(".teasset", ESearchCase::IgnoreCase) && !assetType.IsEmpty())
                {
                    const TEString headerPrefix = assetType + ":";
                    if (!content.StartsWith(headerPrefix) && !content.StartsWith("// AssetType:") &&
                        !content.StartsWith("// @AssetType:"))
                    {
                        content = "// AssetType: " + assetType + "\n" + content;
                    }
                }
                if (TEFileSystem::WriteAllText(fixturePath, content))
                    GetCaptureState().TempFixtureFiles.Add(fixturePath);
            }
            if (TEFileSystem::Exists(fixturePath))
                capturePath = fixturePath;
        }
        AssetEditorRegistry::OpenAsset(capturePath, assetType);

        // Ensure newly opened tab is the active visible tab inside its dock node
        const auto &tabs = EditorWorld::GetOpenAssetTabs();
        for (size_t i = 0; i < tabs.Num(); ++i)
        {
            if (tabs[i].AssetPath == capturePath && !tabs[i].DockTitle.IsEmpty())
            {
                TimeGUI::ActivateDockedWindowTab(tabs[i].DockTitle);
                break;
            }
        }

        if (!subState.IsEmpty())
        {
            if (desc->SetViewStateFn)
                desc->SetViewStateFn(capturePath, subState);
            else if (subState.Equals("graph", ESearchCase::IgnoreCase) && desc->SetGraphViewModeFn)
                desc->SetGraphViewModeFn(capturePath, true);
        }

        outRestores.Add([capturePath]() { AssetEditorRegistry::CloseAsset(capturePath); });
        return true;
    }

    return false;
}

bool UICaptureSystem::PrepareTargetSpec(const TEString &spec, bool &outSupportsAudit,
                                        TEArray<TEFunction<void()>> &outRestores)
{
    outSupportsAudit = false;
    TEArray<TEString> parts = spec.Split('+');
    bool anyPrepared = false;
    for (size_t i = 0; i < parts.Num(); ++i)
    {
        const TEString part = parts[i].Trim();
        if (part.IsEmpty())
            continue;
        if (!PrepareSingleTargetSegment(part, outSupportsAudit, outRestores))
        {
            TE_CORE_WARN("[UICapture] Failed to prepare target segment: {0} (in '{1}')", part.c_str(), spec.c_str());
            RestoreTargetStack(outRestores);
            return false;
        }
        anyPrepared = true;
    }
    return anyPrepared;
}

void UICaptureSystem::RestoreTargetStack(TEArray<TEFunction<void()>> &restores)
{
    for (int32_t i = static_cast<int32_t>(restores.Num()) - 1; i >= 0; --i)
    {
        if (restores[static_cast<size_t>(i)])
            restores[static_cast<size_t>(i)]();
    }
    restores.Clear();
}

static TEString BuildCaptureFilePath(const UICaptureConfig &cfg, const UICaptureCatalogEntry &entry, bool assetHostOnly,
                                     size_t totalTargets)
{
    if (!cfg.OutputPath.IsEmpty() && totalTargets == 1u)
        return cfg.OutputPath;

    // Keep AssetEditorHost --capture-all filenames directly compatible with existing comparison pipelines
    if (assetHostOnly && entry.Category == EUICaptureCategory::AssetEditor &&
        entry.Id.StartsWith("editor/", ESearchCase::IgnoreCase))
    {
        const TEString rest = entry.Id.Mid(7);
        const int32 slash = rest.Find("/");
        if (slash < 0)
            return cfg.OutputDir / (SanitizeFilenamePart(rest) + ".png");
        const TEString assetType = rest.Left(static_cast<size_t>(slash));
        const TEString sub = rest.Mid(static_cast<size_t>(slash + 1));
        if (sub.Equals("graph", ESearchCase::IgnoreCase))
            return cfg.OutputDir / (SanitizeFilenamePart(assetType) + "_Graph.png");
        return cfg.OutputDir / (SanitizeFilenamePart(assetType) + "_" + SanitizeFilenamePart(sub) + ".png");
    }

    const TEString catDir = UICaptureSystem::CategoryToString(entry.Category);
    TEString tail = entry.Id;
    const TEString prefix = catDir + "/";
    if (tail.StartsWith(prefix, ESearchCase::IgnoreCase))
        tail = tail.Mid(prefix.Length());

    const TEString subDir = cfg.OutputDir / catDir;
    TEFileSystem::CreateDirectories(subDir);
    return subDir / (SanitizeFilenamePart(tail) + ".png");
}

static void WriteCaptureManifest(const UICaptureDriverState &st)
{
    TEString manifestDir = st.Config.OutputDir;
    if (!st.Config.OutputPath.IsEmpty() && st.Queue.Num() == 1u)
    {
        const TEString parent = st.Config.OutputPath.GetParentPath();
        if (!parent.IsEmpty())
            manifestDir = parent;
    }
    if (manifestDir.IsEmpty())
        return;

    TEFileSystem::CreateDirectories(manifestDir);
    const TEString manifestPath = manifestDir / "capture_manifest.json";

    TEString json = "{\n";
    json += "  \"target_count\": " + TEString::FromUInt64(st.Queue.Num()) + ",\n";
    json += "  \"saved_count\": " + TEString::FromInt(st.SavedCount) + ",\n";
    json += "  \"region\": \"" + UICaptureSystem::RegionToString(st.Config.Region) + "\",\n";
    json += "  \"audit_enabled\": " + TEString(st.Config.InputAudit ? "true" : "false") + ",\n";
    json += "  \"audit_failures\": " + TEString::FromInt(st.AuditFailures) + ",\n";
    json += "  \"captures\": [\n";
    for (size_t i = 0; i < st.Manifest.Num(); ++i)
    {
        const auto &m = st.Manifest[i];
        json += "    {\n";
        json += "      \"id\": \"" + EscapeJsonString(m.TargetId) + "\",\n";
        json += "      \"category\": \"" + EscapeJsonString(m.Category) + "\",\n";
        json += "      \"file\": \"" + EscapeJsonString(m.OutputFile) + "\",\n";
        json += "      \"region\": \"" + EscapeJsonString(m.Region) + "\",\n";
        json += "      \"audit_checked\": " + TEString(m.AuditChecked ? "true" : "false") + ",\n";
        json += "      \"audit_passed\": " + TEString(m.AuditPassed ? "true" : "false") + ",\n";
        json += "      \"audit_note\": \"" + EscapeJsonString(m.AuditNote) + "\"\n";
        json += (i + 1u < st.Manifest.Num()) ? "    },\n" : "    }\n";
    }
    json += "  ]\n}\n";

    TEFileSystem::WriteAllText(manifestPath, json);
    TE_CORE_INFO("[UICapture] Wrote capture manifest: {0} ({1} saved, {2} audit failures)", manifestPath.c_str(),
                 st.SavedCount, st.AuditFailures);
}

bool UICaptureSystem::TickDriver(bool assetHostOnly)
{
    auto &st = GetCaptureState();
    if (st.Phase != EUICaptureDriverPhase::Running || !st.Config.HasCaptureRequest())
        return false;

    TimeGUI::RequestRedraw();

    if (!st.Initialized)
    {
        st.Initialized = true;
        st.AssetHostOnly = assetHostOnly;
        st.Manifest.Clear();
        st.AuditFailures = 0;
        st.SavedCount = 0;

        if (st.Config.ListOnly)
        {
            const TEString listing = FormatCatalogListing(assetHostOnly);
            printf("%s", listing.c_str());
            fflush(stdout);
            TE_CORE_INFO("[UICapture] --capture-list printed cleanly.");
            st.Phase = EUICaptureDriverPhase::Finished;
            if (Application::HasInstance())
                Application::Get().Close();
            return true;
        }

        if (!st.Config.OutputDir.IsEmpty())
            TEFileSystem::CreateDirectories(st.Config.OutputDir);

        st.Queue = ResolveRequestedTargets(st.Config, assetHostOnly);
        st.CurrentIndex = 0u;
        st.FrameInStep = 0u;
        st.CurrentPrepared = false;
        st.WaitingScreenshotFlush = false;
        TE_CORE_INFO("[UICapture] Starting capture session: {0} target(s), dir='{1}', region='{2}', audit={3}",
                     st.Queue.Num(), st.Config.OutputDir.c_str(), RegionToString(st.Config.Region).c_str(),
                     st.Config.InputAudit ? "ON" : "OFF");
    }

    // Complete previous frame's screenshot flush before restoring and moving to next target
    if (st.WaitingScreenshotFlush)
    {
        st.WaitingScreenshotFlush = false;
        RestoreTargetStack(st.ActiveRestores);
        st.CurrentPrepared = false;
        st.AuditProbeInjected = false;
        st.FrameInStep = 0u;
        ++st.CurrentIndex;
    }

    if (st.CurrentIndex >= st.Queue.Num())
    {
        RestoreTargetStack(st.ActiveRestores);
        AssetEditorSystem::FlushPendingCloses();
        for (size_t i = 0; i < st.TempFixtureFiles.Num(); ++i)
            TEFileSystem::Remove(st.TempFixtureFiles[i]);
        st.TempFixtureFiles.Clear();
        TimeGUI::ClearAuditPointer();
        WriteCaptureManifest(st);
        if (st.Config.InputAudit && st.AuditFailures > 0)
        {
            TE_CORE_ERROR("[UICapture] Input audit FAILED with {0} violation(s).", st.AuditFailures);
            if (Application::HasInstance())
                Application::Get().SetExitCode(1);
        }
        st.Phase = EUICaptureDriverPhase::Finished;
        if (Application::HasInstance())
            Application::Get().Close();
        return true;
    }

    const UICaptureCatalogEntry &entry = st.Queue[st.CurrentIndex];

    // Step 1: Prepare target on frame 0
    if (!st.CurrentPrepared)
    {
        st.CurrentSupportsAudit = entry.SupportsInputAudit;
        st.CurrentAuditChecked = false;
        st.CurrentAuditPassed = true;
        st.CurrentAuditNote.Clear();
        st.AuditProbeInjected = false;

        bool prepSupportsAudit = false;
        if (!PrepareTargetSpec(entry.Id, prepSupportsAudit, st.ActiveRestores))
        {
            TE_CORE_WARN("[UICapture] Skipping target [{0}/{1}] '{2}' (prepare returned false).",
                         st.CurrentIndex + 1u, st.Queue.Num(), entry.Id.c_str());
            ++st.CurrentIndex;
            st.FrameInStep = 0u;
            return true;
        }
        st.CurrentSupportsAudit = st.CurrentSupportsAudit || prepSupportsAudit;
        st.CurrentPrepared = true;
        st.FrameInStep = 1u;
        TE_CORE_INFO("[UICapture] Prepared [{0}/{1}]: {2}", st.CurrentIndex + 1u, st.Queue.Num(), entry.Id.c_str());
        return true;
    }

    // Allow 2 frames after SetAuditPointer so ForgeUI latches m_prevHoveredWindowId at probePos before checking.
    const uint32_t minWarmup = (st.Config.WarmupFrames >= 5u) ? st.Config.WarmupFrames : 5u;
    const bool runAuditThisTarget = st.Config.InputAudit && st.CurrentSupportsAudit;
    const uint32_t auditInjectFrame = (minWarmup >= 4u) ? (minWarmup - 3u) : 1u;
    const uint32_t auditCheckFrame = auditInjectFrame + 2u;

    // Step 2: Optional deterministic input-leak audit during warmup
    if (runAuditThisTarget && st.FrameInStep == auditInjectFrame && !st.AuditProbeInjected)
    {
        const bool isModalTarget =
            (entry.Category == EUICaptureCategory::Modal) || entry.Id.Contains("modal/", ESearchCase::IgnoreCase);
        const TEVector2 disp = TimeGUI::GetDisplaySize();
        TEVector2 probePos(12.0f, 12.0f);
        UIRect targetRect{0.0f, 0.0f, 0.0f, 0.0f};
        if (isModalTarget)
        {
            targetRect = TimeGUI::GetLastModalRect();
            if (targetRect.W > 0.0f && targetRect.H > 0.0f && targetRect.Contains(probePos))
                probePos = TEVector2(Max(8.0f, disp.x - 12.0f), Max(8.0f, disp.y - 12.0f));
        }
        else
        {
            targetRect = TimeGUI::GetLastActiveWindowRect();
            if (targetRect.W > 12.0f && targetRect.H > 12.0f)
                probePos = TEVector2(targetRect.X + targetRect.W * 0.5f, targetRect.Y + targetRect.H * 0.5f);
            else
                probePos = TEVector2(disp.x * 0.5f, disp.y * 0.5f);
        }
        st.AuditProbePos = probePos;
        st.AuditTargetRect = targetRect;
        // Use non-destructive hover probe so modals are never accidentally dismissed and floating buttons are never
        // accidentally clicked, while still validating top-most capture and zero background window hover leakage.
        TimeGUI::SetAuditPointer(probePos, false, false, false);
        st.AuditProbeInjected = true;
        ++st.FrameInStep;
        return true;
    }

    if (runAuditThisTarget && st.AuditProbeInjected && st.FrameInStep == auditCheckFrame)
    {
        const bool isModalTarget =
            (entry.Category == EUICaptureCategory::Modal) || entry.Id.Contains("modal/", ESearchCase::IgnoreCase);
        st.CurrentAuditChecked = true;

        if (isModalTarget)
        {
            const bool modalActive = TimeGUI::IsAnyModalOrPopupOpen();
            const bool capMouse = TimeGUI::WantCaptureMouse();
            const bool capKb = TimeGUI::WantCaptureKeyboard();
            const bool bgViewportHovered = TimeGUI::IsWindowHovered("Viewport");
            st.CurrentAuditPassed = modalActive && capMouse && capKb && !bgViewportHovered;
            if (!st.CurrentAuditPassed)
            {
                st.CurrentAuditNote = TEString::Format(
                    "modal=%d wantMouse=%d wantKb=%d bgViewportHover=%d probe=(%.0f,%.0f) rect=(%.0f,%.0f,%.0f,%.0f)",
                    modalActive ? 1 : 0, capMouse ? 1 : 0, capKb ? 1 : 0, bgViewportHovered ? 1 : 0,
                    st.AuditProbePos.x, st.AuditProbePos.y, st.AuditTargetRect.X, st.AuditTargetRect.Y,
                    st.AuditTargetRect.W, st.AuditTargetRect.H);
            }
        }
        else
        {
            const bool capMouse = TimeGUI::WantCaptureMouse();
            const bool bgViewportHovered = TimeGUI::IsWindowHovered("Viewport");
            const bool isSelfViewport = entry.Id.Equals("floating/Viewport", ESearchCase::IgnoreCase) ||
                                        entry.Id.StartsWith("floating/Viewport/", ESearchCase::IgnoreCase);
            st.CurrentAuditPassed = isSelfViewport ? bgViewportHovered : (capMouse && !bgViewportHovered);
            if (!st.CurrentAuditPassed)
            {
                st.CurrentAuditNote = TEString::Format(
                    "floating wantMouse=%d bgViewportHover=%d probe=(%.0f,%.0f) rect=(%.0f,%.0f,%.0f,%.0f)",
                    capMouse ? 1 : 0, bgViewportHovered ? 1 : 0, st.AuditProbePos.x, st.AuditProbePos.y,
                    st.AuditTargetRect.X, st.AuditTargetRect.Y, st.AuditTargetRect.W, st.AuditTargetRect.H);
            }
        }

        // Clear synthetic audit pointer immediately so the screenshot renders cleanly on the next frame
        TimeGUI::ClearAuditPointer();
        st.AuditProbeInjected = false;

        if (!st.CurrentAuditPassed)
        {
            ++st.AuditFailures;
            TE_CORE_ERROR("[UICaptureAudit] FAIL on '{0}': {1}", entry.Id.c_str(), st.CurrentAuditNote.c_str());
        }
        else
        {
            TE_CORE_INFO("[UICaptureAudit] PASS on '{0}'", entry.Id.c_str());
        }
        ++st.FrameInStep;
        return true;
    }

    // Step 3: Warmup wait
    if (st.FrameInStep < minWarmup)
    {
        ++st.FrameInStep;
        return true;
    }

    // Step 4: Queue RenderThread PNG capture (with optional region crop)
    const TEString outFile = BuildCaptureFilePath(st.Config, entry, st.AssetHostOnly, st.Queue.Num());
    const TEString parentDir = outFile.GetParentPath();
    if (!parentDir.IsEmpty())
        TEFileSystem::CreateDirectories(parentDir);

    int32_t cropX = 0;
    int32_t cropY = 0;
    int32_t cropW = 0;
    int32_t cropH = 0;
    if (st.Config.Region != EUICaptureRegion::Full && Application::HasInstance() && Application::Get().HasWindow())
    {
        const UIRect logicalRect = (st.Config.Region == EUICaptureRegion::ActiveModal)
                                       ? TimeGUI::GetLastModalRect()
                                       : TimeGUI::GetLastActiveWindowRect();
        if (logicalRect.W > 4.0f && logicalRect.H > 4.0f)
        {
            const TEVector2 disp = TimeGUI::GetDisplaySize();
            const float fbW = static_cast<float>(Application::Get().GetWindow().GetWidth());
            const float fbH = static_cast<float>(Application::Get().GetWindow().GetHeight());
            const float sx = (disp.x > 1.0f) ? (fbW / disp.x) : 1.0f;
            const float sy = (disp.y > 1.0f) ? (fbH / disp.y) : 1.0f;
            cropX = static_cast<int32_t>(logicalRect.X * sx);
            cropY = static_cast<int32_t>(logicalRect.Y * sy);
            cropW = static_cast<int32_t>(logicalRect.W * sx);
            cropH = static_cast<int32_t>(logicalRect.H * sy);
        }
    }

    if (Application::HasInstance())
    {
        if (st.Config.Region == EUICaptureRegion::Viewport)
            Application::Get().RequestViewportScreenshot(outFile);
        else
            Application::Get().RequestScreenshot(outFile, cropX, cropY, cropW, cropH);
    }

    UICaptureManifestEntry rec;
    rec.TargetId = entry.Id;
    rec.Category = CategoryToString(entry.Category);
    rec.OutputFile = outFile;
    rec.Region = RegionToString(st.Config.Region);
    rec.AuditChecked = st.CurrentAuditChecked;
    rec.AuditPassed = st.CurrentAuditPassed;
    rec.AuditNote = st.CurrentAuditNote;
    st.Manifest.Add(rec);
    ++st.SavedCount;
    st.WaitingScreenshotFlush = true;

    TE_CORE_INFO("[UICapture] Captured [{0}/{1}]: {2} -> {3}", st.CurrentIndex + 1u, st.Queue.Num(), entry.Id.c_str(),
                 outFile.c_str());
    return true;
}

int32_t UICaptureSystem::GetLastAuditFailureCount() { return GetCaptureState().AuditFailures; }

const TEArray<UICaptureManifestEntry> &UICaptureSystem::GetLastManifestEntries() { return GetCaptureState().Manifest; }
