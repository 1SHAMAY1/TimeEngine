#pragma once
#include "PreRequisites.h"
#include "CLI/CLIRegistry.hpp"
#include "Editor/ECS/EditorComponents.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEString.hpp"

TE_ENUM()
enum class EUICaptureRegion : uint8_t
{
    Full = 0,
    ActiveWindow,
    ActiveModal,
    Viewport
};

struct TE_API UICaptureConfig
{
    bool ListOnly = false;
    bool CaptureAll = false;
    bool InputAudit = false;
    TEString SingleTarget;
    TEString TargetGlobs;
    TEString OutputPath;
    TEString OutputDir = "Artifacts/EditorScreenshots";
    EUICaptureRegion Region = EUICaptureRegion::Full;
    uint32_t WarmupFrames = 4u;

    bool HasCaptureRequest() const
    {
        return ListOnly || CaptureAll || !SingleTarget.IsEmpty() || !TargetGlobs.IsEmpty();
    }
};

struct TE_API UICaptureCatalogEntry
{
    TEString Id;
    EUICaptureCategory Category = EUICaptureCategory::Screen;
    TEString Description;
    bool SupportsInputAudit = false;
    bool IsDefaultSubView = false;
};

struct TE_API UICaptureManifestEntry
{
    TEString TargetId;
    TEString Category;
    TEString OutputFile;
    TEString Region;
    bool AuditChecked = false;
    bool AuditPassed = true;
    TEString AuditNote;
};

/// Decentralized Pure-ECS Universal UI Screenshot Capture & Input-Audit System.
/// Synthesizes all capture targets dynamically from EditorWorld descriptors (zero hardcoded lists)
/// and drives deterministic Prepare -> Warmup -> OptionalInputAudit -> Capture -> Restore execution
/// identically across TimeEditor.exe and AssetEditorHost.exe.
class TE_API UICaptureSystem
{
public:
    static void RegisterCLIFlags();
    static UICaptureConfig ParseConfig(const CLIParsedArgs &args);
    static void SetActiveConfig(const UICaptureConfig &cfg);
    static const UICaptureConfig &GetActiveConfig();
    static bool HasActiveCaptureSession();
    static void ResetSession();

    static TEString CategoryToString(EUICaptureCategory cat);
    static TEString RegionToString(EUICaptureRegion region);
    static EUICaptureRegion ParseRegion(const TEString &str);

    // Pure-ECS dynamic catalog synthesis (reads EditorWorld panels, modes, modals, settings, asset editors, targets)
    static TEArray<UICaptureCatalogEntry> SynthesizeCatalog(bool assetHostOnly = false);
    static TEString FormatCatalogListing(bool assetHostOnly = false);

    // Wildcard matcher ('*' and '?', case-insensitive) and target expansion (supports '+' stacking)
    static bool MatchesGlob(const TEString &pattern, const TEString &text);
    static TEArray<UICaptureCatalogEntry> ResolveRequestedTargets(const UICaptureConfig &cfg,
                                                                  bool assetHostOnly = false);

    // Reusable per-frame driver invoked from EditorLayer, ProjectHubLayer, and AssetEditorHostLayer
    static bool TickDriver(bool assetHostOnly = false);

    // Exposed for headless unit testing of prepare/restore & audit logic
    static bool PrepareTargetSpec(const TEString &spec, bool &outSupportsAudit,
                                  TEArray<TEFunction<void()>> &outRestores);
    static void RestoreTargetStack(TEArray<TEFunction<void()>> &restores);
    static int32_t GetLastAuditFailureCount();
    static const TEArray<UICaptureManifestEntry> &GetLastManifestEntries();
};
