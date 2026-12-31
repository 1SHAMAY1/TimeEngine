#pragma once
#include "PreRequisites.h"

class EditorLayer;

class TE_API EditorLayoutManager
{
public:
    EditorLayoutManager() = default;
    ~EditorLayoutManager() = default;

    static EditorLayoutManager &Get();
    static void SetActiveInstance(EditorLayoutManager *instance);

    void Init(const TEString &projectConfigDir);
    void BuildDefaultTopology(unsigned int dockspaceID, bool persist = true);
    void ResetToDefaultLayout(TERef<EditorLayer> editor);

    bool NeedsDefaultRebuild() const { return m_NeedsDefaultRebuild; }
    void SetNeedsDefaultRebuild(bool needs) { m_NeedsDefaultRebuild = needs; }

    bool IsDirty() const { return m_IsDirty; }
    void MarkDirty(bool dirty = true) { m_IsDirty = dirty; }
    const TEString &GetLayoutIniPath() const { return m_LayoutIniPath; }

    bool Save();
    bool Load();
    void SyncDockStateFromLoadedLayout();

private:
    TEString m_LayoutIniPath;
    bool m_NeedsDefaultRebuild = false;
    bool m_IsDirty = false;
};
