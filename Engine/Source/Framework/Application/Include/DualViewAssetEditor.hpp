#pragma once

#include "AssetEditor.hpp"
#include "DataAsset.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TESet.hpp"
#include "EngineTypes/TEString.hpp"
#include "Renderer2D.hpp"
#include "Scene.hpp"
#include "TEViewportContext.hpp"
#include "TScriptGraphModel.hpp"
#include "Widgets/UICodeEdit.hpp"
#include "Widgets/UINodeGraph.hpp"

enum class EDualViewMode : uint8
{
    Code = 0,
    Graph = 1
};

struct DualViewVariable
{
    TEString Name;
    TEString TypeName = "float";
    DataPropertyValue Value = DataPropertyValue::CreateDefaultForType("float");
    TEString Category = "Default";
    TEMemberModifiers Modifiers = TEMemberModifiers::Public();
    TEScope<TEPropertySpec> RareSpec; // Lazy 8-byte cold metadata (nullptr until designer customizes)

    DualViewVariable() = default;
    DualViewVariable(const DualViewVariable &other)
        : Name(other.Name), TypeName(other.TypeName), Value(other.Value), Category(other.Category),
          Modifiers(other.Modifiers)
    {
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
    }
    DualViewVariable &operator=(const DualViewVariable &other)
    {
        if (this == &other)
            return *this;
        Name = other.Name;
        TypeName = other.TypeName;
        Value = other.Value;
        Category = other.Category;
        Modifiers = other.Modifiers;
        if (other.RareSpec)
            RareSpec = CreateScope<TEPropertySpec>(*other.RareSpec);
        else
            RareSpec.Reset();
        return *this;
    }
    DualViewVariable(DualViewVariable &&) noexcept = default;
    DualViewVariable &operator=(DualViewVariable &&) noexcept = default;

    TEPropertySpec &EnsureSpec()
    {
        if (!RareSpec)
        {
            RareSpec = CreateScope<TEPropertySpec>();
            if (Category != "Default")
                RareSpec->Category = Category;
        }
        return *RareSpec;
    }
    void TrimSpecIfDefault()
    {
        if (RareSpec && RareSpec->IsDefault())
            RareSpec.Reset();
    }
};

struct DualViewTabState
{
    UICodeEdit CodeEditor;
    UINodeGraph GraphEditor;
    GraphLayoutData GraphLayout;
    EDualViewMode ViewMode = EDualViewMode::Code;
    bool GraphDirty = false;
    TEScope<Scene> PreviewScene;
    Entity PreviewEntity = Entity();
    TEString ParentClassName;
    TEArray<DualViewVariable> Variables;
    TEArray<TEString> OutputLogs;
    TEString NewVarName = "NewParam";
    TEString NewVarTypeName = "float";
    TEContainerKind NewVarContainer = TEContainerKind::Single;
    TEString NewVarKeyTypeName = "String";
    TEString SelectedComponentClass;
    TEString ComponentSearchFilter;
    TEArray<TEString> InheritedComponents;
    ComponentMask HiddenComponents;
    TERef<TEViewportContext> PreviewViewport;
    TERef<Framebuffer> RetiredPreviewFramebuffer;
    TERef<Renderer2D> PreviewRenderer;
    uint32 PendingPreviewWidth = 0;
    uint32 PendingPreviewHeight = 0;
    float32 PreviewZoom = 1.6f;
    bool PreviewActive = false;
    bool Loaded = false;
    bool ShowDiagnostics = false;
};

class AssetComponentContainer;
struct ComponentMetadata;
class TE_API DualViewAssetEditor : public AssetEditor
{
public:
    virtual ~DualViewAssetEditor() override = default;

    virtual void DrawEditor(EditorTab &tab) override;
    virtual void OnRender(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual bool SupportsGraphView() const override { return true; }
    virtual bool SetGraphViewMode(const TEString &assetPath, bool enabled) override;

protected:
    bool SwitchViewMode(DualViewTabState &state, EDualViewMode targetMode);
    // Optional hooks for active-TScript subclasses
    virtual TEString GetReflectedClassName() const { return ""; }
    virtual TEString GetDefaultParentClassName() const { return GetReflectedClassName(); }
    virtual TEString GetDefaultGraphStarterNote() const { return GetAssetType() + " Graph (Right-click to add nodes)"; }
    GraphLayoutData BuildDefaultGraphLayoutForSource(const TEString &tscriptSource,
                                                     const TEArray<DualViewVariable> &variables) const;
    virtual void *GetClassDefaultsData(EditorTab &tab) { (void)tab; return nullptr; }
    virtual bool HasPreview() const { return false; }
    virtual AssetComponentContainer *GetAssetComponentContainer(EditorTab &tab)
    {
        (void)tab;
        return nullptr;
    }
    virtual bool UsesMultiPaneLayout() const { return false; }
    virtual bool UsesECSTree() const { return false; }
    virtual bool IsComponentAllowedInHierarchy(const ComponentMetadata &meta) const
    {
        (void)meta;
        return true;
    }
    virtual bool AllowClassDeclInCode() const { return true; }
    virtual bool AllowTopLevelVarInCode() const { return true; }

    virtual void OnInitPreviewScene(EditorTab &tab, DualViewTabState &state) {}
    virtual void OnInitVariables(EditorTab &tab, DualViewTabState &state) {}
    virtual void OnVariablesChanged(EditorTab &tab, DualViewTabState &state) {}
    virtual void OnDrawToolbar(EditorTab &tab, DualViewTabState &state) {}
    virtual void OnDrawMiddleBottom(EditorTab &tab, DualViewTabState &state)
    {
        (void)tab;
        DrawOutputLog(state);
    }
    virtual void OnDrawPreview(EditorTab &tab, DualViewTabState &state) {}
    virtual void OnDrawInspector(EditorTab &tab, DualViewTabState &state);
    virtual void OnDrawBottomRight(EditorTab &tab, DualViewTabState &state) { OnDrawInspector(tab, state); }

    virtual bool LoadSource(EditorTab &tab, TEString &outSource);
    virtual bool SaveSource(EditorTab &tab, const TEString &source);

    DualViewTabState &GetOrCreateTabState(EditorTab &tab);
    void DrawECSViewportPreview(EditorTab &tab, DualViewTabState &state, const TEString &title = "ECS Viewport Preview",
                                float32 height = 160.0f);
    void DrawParentClassPicker(EditorTab &tab, DualViewTabState &state);
    void DrawECSHierarchy(EditorTab &tab, DualViewTabState &state);
    void DrawSelectedComponentInspector(EditorTab &tab, DualViewTabState &state);
    void DrawClassDefaults(EditorTab &tab, DualViewTabState &state);
    void DrawVariableContainer(EditorTab &tab, DualViewTabState &state);
    void DrawOutputLog(DualViewTabState &state);
    void AppendOutputLog(DualViewTabState &state, const TEString &line);
    void SyncCodeEditorReflection(EditorTab &tab, DualViewTabState &state);
    void ValidateCodeEditor(EditorTab &tab, DualViewTabState &state, const TEString &src);

private:
    TEMutex m_TabStatesMutex;
    TEMap<TEString, TERef<DualViewTabState>> m_TabStates;
};
