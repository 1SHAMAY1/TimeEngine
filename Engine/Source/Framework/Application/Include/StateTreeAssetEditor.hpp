#pragma once

#include "AssetEditor.hpp"
#include "StateTreeAsset.hpp"
#include "EngineTypes/TEMap.hpp"

class TE_API StateTreeAssetEditor : public AssetEditor
{
public:
    StateTreeAssetEditor() = default;
    virtual ~StateTreeAssetEditor() override = default;

    virtual TEString GetAssetType() const override { return "StateTreeAsset"; }
    virtual TEString GetAssetExtension() const override { return ".testatetree"; }
    virtual TEString GetAssetCategory() const override { return "AI"; }
    virtual TEString GetAssetDescription() const override { return "Hierarchical state machine decision tree"; }
    virtual TEString CreateDefaultTemplate(const TEString &name) const override;

    virtual void DrawEditor(EditorTab &tab) override;
    virtual bool SaveTab(EditorTab &tab) override;
    virtual void DrawIcon(const TEVector2 &min, const TEVector2 &max) const override;

private:
    struct TabState
    {
        TERef<StateTreeAsset> Asset;
        uint64_t SelectedStateID = 0;
        TEString NewStateName;
        int SelectedTaskTypeIdx = 0;
        int TaskSlotIdx = 1; // 0 = Enter, 1 = Tick, 2 = Exit
        int TargetStateIdx = 0;
        int SelectedCondTypeIdx = 0;
    };

    TabState &GetOrCreateTabState(EditorTab &tab);
    void PopulateSampleAsset(TERef<StateTreeAsset> asset, const TEString &name) const;
    void DrawTreeRecursive(TERef<StateTreeGraph> graph, const TEArray<TERef<StateNode>> &allStates,
                           uint64_t parentID, int depth, float paneWidth, uint64_t initialID,
                           TabState &ts, uint64_t &removeStateID, bool &dirty);
    void DrawTaskInspector(const TEString &label, TEArray<TERef<IStateTask>> &tasks, bool &dirty);
    void DrawConditionInspector(TERef<IStateCondition> cond, bool &dirty);

    TEMap<TEString, TabState> m_TabStates;
};
