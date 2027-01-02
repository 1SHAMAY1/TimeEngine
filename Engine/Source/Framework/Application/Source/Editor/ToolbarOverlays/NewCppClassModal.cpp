#include "PreRequisites.h"
#include "Editor/ToolbarOverlays/NewCppClassModal.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/ToolbarOverlays/LiveCompileToolbarOverlay.hpp"
#include "Layers/EditorLayer.hpp"
#include "Log.h"
#include "Plugin/CppClassScaffolder.hpp"
#include "Plugin/PluginManager.hpp"
#include "Project/Project.hpp"
#include "Reflection/TEReflection.hpp"
#include "TimeGUI.hpp"
#include "TimeGUIScopes.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
struct ModuleTarget
{
    TEString Label;
    TEString ModuleName;
    TEString RootDir;
    TEString TeprojPath;
    bool IsGameModule = false;
};

struct NewCppClassState
{
    bool Open = false;
    int KindIdx = 0;
    int TargetModuleIdx = 0;
    bool ShowAllClasses = false;
    bool PublicLayout = false;
    bool RefreshProjectFiles = true;
    bool TriggerLiveCompile = true;
    TEString ClassName = "NewGameplayComponent";
    TEString ParentClassOverride;
    TEString SubFolder;
    TEString StatusMessage;
    bool StatusIsError = false;
    TEArray<ModuleTarget> Modules;
    TEArray<TEString> ReflectedClassNames;
};

static NewCppClassState s_State;

static const char *const kKindLabels[] = {"Component (Pure ECS)", "DataAsset",          "ViewModel (ViewModelAsset)",
                                          "Plugin (IPlugin)",     "Struct (TE_STRUCT)", "Enum (TE_ENUM)",
                                          "Plain C++ Class"};
static constexpr int kKindCount = 7;

static bool KindSupportsParentOverride(ECppClassKind kind)
{
    return kind == ECppClassKind::DataAsset || kind == ECppClassKind::ViewModel || kind == ECppClassKind::PlainClass;
}

static bool KindIsHeaderOnly(ECppClassKind kind)
{
    return kind == ECppClassKind::Struct || kind == ECppClassKind::Enum;
}

static void RefreshModuleTargets()
{
    s_State.Modules.Clear();
    TEString projectDir;

    if (Project::GetActive())
    {
        projectDir = Project::GetProjectDirectory();
        TEString projectName = Project::GetActiveConfig().Name;
        if (projectName.IsEmpty())
            projectName = projectDir.GetFilename();

        ModuleTarget gameMod;
        gameMod.Label = projectName + " (Game Module)";
        gameMod.ModuleName = projectName;
        gameMod.RootDir = projectDir;
        gameMod.TeprojPath = Project::GetProjectFilePath();
        if (gameMod.TeprojPath.IsEmpty() && !projectName.IsEmpty())
            gameMod.TeprojPath = projectDir / (projectName + ".teproj");
        gameMod.IsGameModule = true;
        s_State.Modules.Add(gameMod);
    }

    const TEString normProj = projectDir.Replace("\\", "/");
    const auto &discovered = PluginManager::GetDiscoveredPlugins();
    for (size_t i = 0; i < discovered.Num(); ++i)
    {
        const PluginInfo &info = discovered[i];
        const bool isNativeType =
            info.Type.Equals("Native", ESearchCase::IgnoreCase) || info.Type.Equals("Hybrid", ESearchCase::IgnoreCase);
        if (!isNativeType)
            continue;

        const TEString normPath = info.Path.Replace("\\", "/");
        const bool inProject = info.Category.Equals("Project", ESearchCase::IgnoreCase) ||
                               (!normProj.IsEmpty() && normPath.StartsWith(normProj, ESearchCase::IgnoreCase));
        if (!inProject)
            continue;

        ModuleTarget plugMod;
        plugMod.Label = info.Name + " (" + info.Type + " Plugin)";
        plugMod.ModuleName = info.Name;
        plugMod.RootDir = info.Path.GetParentPath();
        plugMod.IsGameModule = false;
        s_State.Modules.Add(plugMod);
    }

    if (s_State.TargetModuleIdx >= static_cast<int>(s_State.Modules.Num()))
        s_State.TargetModuleIdx = 0;
}

static void RefreshReflectedClassList()
{
    s_State.ReflectedClassNames.Clear();
    const auto &allClasses = TEReflectionRegistry::Get().GetAllClasses();
    for (const auto &[name, cls] : allClasses)
    {
        (void)cls;
        if (!name.IsEmpty())
            s_State.ReflectedClassNames.Add(name);
    }
    s_State.ReflectedClassNames.StableSortBy([](const TEString &a, const TEString &b) { return a < b; });
}

static void ComputePreviewPaths(const ModuleTarget &mod, ECppClassKind kind, const TEString &className,
                                const TEString &subFolder, bool publicLayout, TEString &outHeader, TEString &outSource)
{
    const TEString cleanSub = subFolder.Trim().Replace("\\", "/");
    const TEString safeName = className.IsEmpty() ? TEString("<ClassName>") : className;
    if (publicLayout && !KindIsHeaderOnly(kind))
    {
        TEString incDir = mod.RootDir / "Include";
        TEString srcDir = mod.RootDir / "Source";
        if (!cleanSub.IsEmpty())
        {
            incDir = incDir / cleanSub;
            srcDir = srcDir / cleanSub;
        }
        outHeader = incDir / (safeName + ".hpp");
        outSource = srcDir / (safeName + ".cpp");
    }
    else
    {
        TEString srcDir = mod.RootDir / "Source";
        if (!cleanSub.IsEmpty())
            srcDir = srcDir / cleanSub;
        outHeader = srcDir / (safeName + ".hpp");
        outSource = KindIsHeaderOnly(kind) ? TEString("") : (srcDir / (safeName + ".cpp"));
    }
}

static void DrawNewCppClassModal()
{
    if (!s_State.Open)
        return;

    if (TimeGUI::BeginModal("New C++ Class", &s_State.Open, TEVector2(690.0f, 590.0f)))
    {
        const UITheme theme = TimeGUI::GetTheme();
        TimeGUI::TextColored(theme.Accent, "C++ Class & Module Scaffolder");
        TimeGUI::TextMuted("Generates TimeEngine-compliant headers/sources from editable templates under "
                           "Resources/Templates/CppClasses.");
        TimeGUI::Separator();

        if (s_State.Modules.IsEmpty())
        {
            TimeGUI::TextColored(theme.Error, "No active project loaded. Open a project before creating C++ classes.");
            TimeGUI::Separator();
            if (TimeGUI::Button("Close", TEVector2(100.0f, 32.0f)))
                s_State.Open = false;
            TimeGUI::EndModal();
            return;
        }

        const ECppClassKind kind = static_cast<ECppClassKind>(s_State.KindIdx);
        const ModuleTarget &mod = s_State.Modules[static_cast<size_t>(s_State.TargetModuleIdx)];
        const bool needsBootstrap = mod.IsGameModule && !TEFileSystem::Exists(mod.RootDir / "Source");
        const bool headerOnly = KindIsHeaderOnly(kind);
        const bool canOverrideParent = KindSupportsParentOverride(kind);

        // ── Section 1: Class Kind & Parent Class ─────────────────────────
        if (ScopedPanel kindCard{"##CppClassKindCard", TEVector2(0.0f, 145.0f), true})
        {
            TimeGUI::Text("1. Class Kind & Parent");
            TimeGUI::Separator();

            const TEString kindPreview = (s_State.KindIdx >= 0 && s_State.KindIdx < kKindCount)
                                             ? TEString(kKindLabels[s_State.KindIdx])
                                             : TEString(kKindLabels[0]);
            if (TimeGUI::BeginCombo("Class Kind", kindPreview))
            {
                for (int i = 0; i < kKindCount; ++i)
                {
                    if (TimeGUI::Selectable(kKindLabels[i], s_State.KindIdx == i))
                    {
                        s_State.KindIdx = i;
                        s_State.ParentClassOverride = "";
                        s_State.StatusMessage = "";
                    }
                }
                TimeGUI::EndCombo();
            }

            if (canOverrideParent)
            {
                TimeGUI::Checkbox("Show All Reflected Classes (Engine / Plugin / Project)", &s_State.ShowAllClasses);
                if (s_State.ShowAllClasses)
                {
                    if (s_State.ReflectedClassNames.IsEmpty())
                        RefreshReflectedClassList();

                    const TEString defaultParent = CppClassScaffolder::GetDefaultParentClass(kind);
                    const TEString parentPreview =
                        s_State.ParentClassOverride.IsEmpty()
                            ? (defaultParent.IsEmpty() ? TEString("(None)") : (defaultParent + " (Default)"))
                            : s_State.ParentClassOverride;
                    if (TimeGUI::BeginCombo("Parent Class", parentPreview))
                    {
                        if (TimeGUI::Selectable("(Default)", s_State.ParentClassOverride.IsEmpty()))
                            s_State.ParentClassOverride = "";
                        for (size_t i = 0; i < s_State.ReflectedClassNames.Num(); ++i)
                        {
                            const TEString &clsName = s_State.ReflectedClassNames[i];
                            if (TimeGUI::Selectable(clsName, s_State.ParentClassOverride == clsName))
                                s_State.ParentClassOverride = clsName;
                        }
                        TimeGUI::EndCombo();
                    }
                }
            }
        }

        // ── Section 2: Module, Name & Layout ─────────────────────────────
        if (ScopedPanel cfgCard{"##CppClassCfgCard", TEVector2(0.0f, 235.0f), true})
        {
            TimeGUI::Text("2. Target Module, Name & Layout");
            TimeGUI::Separator();

            if (TimeGUI::BeginCombo("Target Module", mod.Label))
            {
                for (size_t i = 0; i < s_State.Modules.Num(); ++i)
                {
                    if (TimeGUI::Selectable(s_State.Modules[i].Label, static_cast<int>(i) == s_State.TargetModuleIdx))
                        s_State.TargetModuleIdx = static_cast<int>(i);
                }
                TimeGUI::EndCombo();
            }

            if (needsBootstrap)
            {
                TimeGUI::TextColored(
                    theme.Warning,
                    "Pure TScript project: Source/" + mod.ModuleName +
                        "Module.{hpp,cpp} will be bootstrapped and SourceModule: true added to .teproj.");
            }

            const float availW = Max(200.0f, TimeGUI::GetAvailableRegion().x);
            TimeGUI::BeginRow(8.0f, 28.0f, UIAlign::Center);
            TimeGUI::Text("Class Name:");
            TimeGUI::InputText("##CppClassName", s_State.ClassName, UIDimension::Px(Max(160.0f, availW - 110.0f)));
            TimeGUI::EndRow();

            const bool validName = CppClassScaffolder::IsValidIdentifier(s_State.ClassName);
            if (!validName)
                TimeGUI::TextColored(theme.Error,
                                     "Enter a valid C++ identifier (letters/digits/underscore, not a keyword).");

            if (!headerOnly)
                TimeGUI::Checkbox("Public Layout (Include/ + Source/)", &s_State.PublicLayout);

            TimeGUI::BeginRow(8.0f, 28.0f, UIAlign::Center);
            TimeGUI::Text("Subfolder:  ");
            TimeGUI::InputText("##CppSubFolder", s_State.SubFolder, UIDimension::Px(Max(160.0f, availW - 110.0f)));
            TimeGUI::EndRow();

            TEString previewHdr, previewSrc;
            ComputePreviewPaths(mod, kind, s_State.ClassName, s_State.SubFolder, s_State.PublicLayout, previewHdr,
                                previewSrc);
            TimeGUI::TextMuted("Header: " + previewHdr);
            if (!previewSrc.IsEmpty())
                TimeGUI::TextMuted("Source: " + previewSrc);
        }

        // ── Section 3: Post-Create Options ───────────────────────────────
        TimeGUI::BeginRow(18.0f);
        TimeGUI::Checkbox("Refresh Project Files (Premake)", &s_State.RefreshProjectFiles);
        TimeGUI::Checkbox("Trigger Live Compile", &s_State.TriggerLiveCompile);
        TimeGUI::EndRow();

        if (!s_State.StatusMessage.IsEmpty())
            TimeGUI::TextColored(s_State.StatusIsError ? theme.Error : theme.Success, s_State.StatusMessage);

        TimeGUI::Separator();
        TimeGUI::BeginRow(10.0f);
        const bool validName = CppClassScaffolder::IsValidIdentifier(s_State.ClassName);
        if (!validName)
            TimeGUI::BeginDisabled(true);

        if (TimeGUI::Button("Create Class", TEVector2(150.0f, 32.0f)) && validName)
        {
            CppClassScaffoldRequest req;
            req.TargetRootDir = mod.RootDir;
            req.ModuleName = mod.ModuleName;
            req.ClassName = s_State.ClassName.Trim();
            req.ParentClass = canOverrideParent ? s_State.ParentClassOverride : TEString("");
            req.SubFolder = s_State.SubFolder.Trim();
            req.TeprojPath = mod.TeprojPath;
            req.Kind = kind;
            req.PublicLayout = s_State.PublicLayout;
            req.BootstrapGameModule = mod.IsGameModule;

            CppClassScaffoldResult res;
            if (CppClassScaffolder::Scaffold(req, res) && res.Success)
            {
                s_State.StatusIsError = false;
                s_State.StatusMessage = "Created: " + res.HeaderPath;
                TE_CORE_INFO("[NewCppClass] Created header: {0}", res.HeaderPath);
                if (!res.SourcePath.IsEmpty())
                    TE_CORE_INFO("[NewCppClass] Created source: {0}", res.SourcePath);

                const bool doRefresh = s_State.RefreshProjectFiles || res.BootstrappedModule;
                const bool doCompile = s_State.TriggerLiveCompile;
                s_State.Open = false;
                if (doCompile)
                    LiveCompileToolbarOverlay::StartLiveCompile(doRefresh);
                else if (doRefresh)
                    LiveCompileToolbarOverlay::RefreshProjectFiles();
            }
            else
            {
                s_State.StatusIsError = true;
                s_State.StatusMessage =
                    res.ErrorMessage.IsEmpty() ? TEString("Failed to scaffold C++ class.") : res.ErrorMessage;
            }
        }

        if (!validName)
            TimeGUI::EndDisabled();

        if (TimeGUI::Button("Cancel", TEVector2(100.0f, 32.0f)))
            s_State.Open = false;
        TimeGUI::EndRow();

        TimeGUI::EndModal();
    }
}

static EditorSessionContributorDesc BuildNewCppClassContributor()
{
    EditorSessionContributorDesc desc;
    desc.Id = "Tools.NewCppClass";
    desc.OnAttachFn = [](TERef<EditorLayer>)
    {
        EditorCommandComponent cmd;
        cmd.ID = "Tools.NewCppClass";
        cmd.Category = "Tools";
        cmd.Label = "New C++ Class...";
        cmd.ExecuteFn = []() { NewCppClassModal::OpenModal(); };
        EditorPlacementComponent place;
        place.Slot = EEditorSlot::Menubar;
        place.Priority = 10;
        cmd.Placements.Add(place);
        EditorWorld::RegisterCommand(cmd);
    };
    return desc;
}

TE_REGISTER_EDITOR_CONTRIBUTOR(NewCppClassToolsMenu, BuildNewCppClassContributor);

static EditorModalComponent BuildNewCppClassModalDesc()
{
    EditorModalComponent m;
    m.ModalId = "new_cpp_class";
    m.Title = "New C++ Class";
    m.Priority = 126;
    m.IsOpenFn = []() { return s_State.Open; };
    m.DrawFn = DrawNewCppClassModal;
    m.OpenForCaptureFn = [](const TEString &) { NewCppClassModal::OpenModal(); };
    m.CloseForCaptureFn = []() { s_State.Open = false; };
    return m;
}

TE_REGISTER_EDITOR_MODAL(NewCppClassModal, BuildNewCppClassModalDesc);
} // namespace

void NewCppClassModal::OpenModal(const TEString &suggestedSubFolder)
{
    RefreshModuleTargets();
    RefreshReflectedClassList();
    s_State.Open = true;
    s_State.StatusMessage = "";
    s_State.StatusIsError = false;
    s_State.SubFolder = suggestedSubFolder;
}

bool NewCppClassModal::IsOpen() { return s_State.Open; }
