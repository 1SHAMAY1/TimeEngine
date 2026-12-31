#include "PreRequisites.h"
#include "AI/StateTreeGraph.hpp"
#include "AI/StateTreeNodes.hpp"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "StateTreeAsset.hpp"
#include "TimeGUI.hpp"

struct StateTreeLogEntry
{
    int32 Severity = 0; // 0=Info, 1=Warn, 2=Error
    TEString Message;
};

struct StateTreeTabState
{
    bool Loaded = false;
    uint64_t SelectedStateID = 0;
    TEString NewStateName = "NewState";
    int32 NewTaskTypeIdx = 0;
    int32 NewCondTypeIdx = 0;
    int32 TargetStateIdx = 0;
    int32 LogFilter = 0; // 0=All, 1=Info, 2=Warn, 3=Error
    TEArray<StateTreeLogEntry> Logs;
};

static TEMap<TEString, StateTreeTabState> &GetStateTreeTabStates()
{
    static TEMap<TEString, StateTreeTabState> s_States;
    return s_States;
}

static void StateTreeAppendLog(StateTreeTabState &st, int32 severity, const TEString &msg)
{
    StateTreeLogEntry e;
    e.Severity = severity;
    e.Message = msg;
    st.Logs.Add(e);
    if (st.Logs.Num() > 128)
        st.Logs.RemoveAt(0);
}

static void ValidateStateTree(StateTreeTabState &st, const StateTreeGraph &graph)
{
    st.Logs.Clear();
    if (graph.States.IsEmpty())
    {
        StateTreeAppendLog(st, 1, "StateTree has no states.");
        return;
    }
    if (graph.InitialStateNodeID == 0 || !graph.FindStateByID(graph.InitialStateNodeID))
        StateTreeAppendLog(st, 2, "Initial State is unset or missing.");
    for (size_t i = 0; i < graph.Transitions.Num(); ++i)
    {
        const StateTransition &tr = graph.Transitions[i];
        if (!graph.FindStateByID(tr.FromStateID) || !graph.FindStateByID(tr.ToStateID))
            StateTreeAppendLog(st, 2, TEString::Format("Transition #%zu references missing state ID.", i + 1));
    }
    if (st.Logs.IsEmpty())
        StateTreeAppendLog(st, 0, TEString::Format("Valid - %zu state(s), %zu transition(s).",
                                                   graph.States.Num(), graph.Transitions.Num()));
}

static void DrawStateTreeRecursive(StateTreeGraph &graph, uint64_t parentId, int32 depth, StateTreeTabState &st)
{
    for (size_t i = 0; i < graph.States.Num(); ++i)
    {
        const TERef<StateNode> &node = graph.States[i];
        if (!node || node->ParentStateID != parentId)
            continue;

        const bool isSelected = (st.SelectedStateID == node->ID);
        const bool isInitial = (graph.InitialStateNodeID == node->ID);
        const size_t taskCount = node->EnterTasks.Num() + node->TickTasks.Num() + node->ExitTasks.Num();

        TEString indent;
        for (int32 d = 0; d < depth; ++d)
            indent += "    ";
        TEString label = indent + (isInitial ? "[Entry] " : "") + node->StateName;
        if (taskCount > 0)
            label += TEString::Format(" (%zu tasks)", taskCount);
        label += "##STNode_" + TEString::FromUInt64(node->ID);

        if (TimeGUI::Selectable(label, isSelected))
            st.SelectedStateID = node->ID;

        DrawStateTreeRecursive(graph, node->ID, depth + 1, st);
    }
}

static void DrawStateTreeEditor(AssetEditorTabComponent &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);
    StateTreeAsset *asset = world.GetData<StateTreeAsset>(tab.LoadedAssetHandle);
    if (!asset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "StateTreeAsset");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "StateTreeAsset",
                                           tab.Title.IsEmpty() ? "NewStateTree" : tab.Title, tab.AssetPath);
        asset = world.GetData<StateTreeAsset>(tab.LoadedAssetHandle);
    }
    if (!asset)
    {
        TimeGUI::TextColored(TimeGUI::GetTheme().Error, "Failed to load StateTreeAsset.");
        return;
    }
    if (!asset->Graph)
        asset->Graph = CreateRef<StateTreeGraph>(asset->Name);
    StateTreeGraph &graph = *asset->Graph;

    StateTreeTabState &st = GetStateTreeTabStates()[tab.AssetPath];
    if (!st.Loaded)
    {
        st.Loaded = true;
        if (graph.States.IsEmpty())
        {
            TERef<StateNode> root = graph.CreateRootNode(TEVector2(0.0f, 0.0f));
            if (root)
                st.SelectedStateID = root->ID;
        }
        else
        {
            st.SelectedStateID = graph.InitialStateNodeID != 0 ? graph.InitialStateNodeID : graph.States[0]->ID;
        }
        ValidateStateTree(st, graph);
    }

    const UITheme theme = TimeGUI::GetTheme();
    const TEVector2 avail = TimeGUI::GetAvailableRegion();
    const float32 totalW = Max(520.0f, avail.x);
    const float32 totalH = Max(260.0f, avail.y);
    const float32 leftW = totalW * 0.24f;
    const float32 rightW = totalW * 0.30f;
    const float32 midW = Max(160.0f, totalW - leftW - rightW - 14.0f);
    const float32 topH = totalH * 0.66f;
    const float32 botH = Max(90.0f, totalH - topH - 6.0f);

    bool dirty = false;

    TimeGUI::BeginRow(6.0f);

    // ── Left Pane: Parameters & Tree Summary ─────────────────────────────────
    if (TimeGUI::BeginPanel("StateTree_LeftParams", TEVector2(leftW, totalH), true))
    {
        TimeGUI::TextColored(theme.Accent, "Parameters");
        TimeGUI::Separator();
        if (TimeGUI::InputText("Name##STName", asset->Name))
        {
            graph.Name = asset->Name;
            dirty = true;
        }

        TEArray<TEString> stateNames;
        int32 initIdx = 0;
        for (size_t i = 0; i < graph.States.Num(); ++i)
        {
            if (!graph.States[i])
                continue;
            stateNames.Add(graph.States[i]->StateName);
            if (graph.States[i]->ID == graph.InitialStateNodeID)
                initIdx = static_cast<int32>(stateNames.Num() - 1);
        }
        if (!stateNames.IsEmpty() && TimeGUI::Combo("Entry State##STInit", &initIdx, stateNames))
        {
            if (initIdx >= 0 && static_cast<size_t>(initIdx) < graph.States.Num() && graph.States[initIdx])
            {
                graph.InitialStateNodeID = graph.States[initIdx]->ID;
                dirty = true;
            }
        }

        TimeGUI::Separator();
        TimeGUI::TextMuted("Add State");
        TimeGUI::InputText("##STNewStateName", st.NewStateName, "State name...");
        if (EditorUtils::SuccessIconButton("Add Root##STAddRoot", "UI/AddIcon", TEVector2(-1.0f, 24.0f)))
        {
            TERef<StateNode> created = graph.CreateState(
                st.NewStateName.Trim().IsEmpty() ? "State" : st.NewStateName.Trim(), TEVector2(0.0f, 0.0f));
            if (created)
            {
                if (graph.InitialStateNodeID == 0)
                    graph.InitialStateNodeID = created->ID;
                st.SelectedStateID = created->ID;
                StateTreeAppendLog(st, 0, "Added root state '" + created->StateName + "'.");
                dirty = true;
            }
        }
        if (st.SelectedStateID != 0 &&
            EditorUtils::SuccessIconButton("Add Child State##STAddChild", "UI/AddIcon", TEVector2(-1.0f, 24.0f)))
        {
            TERef<StateNode> created = graph.CreateState(
                st.NewStateName.Trim().IsEmpty() ? "ChildState" : st.NewStateName.Trim(), TEVector2(0.0f, 0.0f));
            if (created)
            {
                created->ParentStateID = st.SelectedStateID;
                st.SelectedStateID = created->ID;
                StateTreeAppendLog(st, 0, "Added child state '" + created->StateName + "'.");
                dirty = true;
            }
        }

        TimeGUI::Separator();
        TimeGUI::TextMuted(TEString::Format("States: %zu | Transitions: %zu", graph.States.Num(),
                                            graph.Transitions.Num()));
        if (EditorUtils::PrimaryIconButton("Validate Tree##STValidate", "UI/CompileIcon", TEVector2(-1.0f, 24.0f)))
            ValidateStateTree(st, graph);
    }
    TimeGUI::EndPanel();

    // ── Middle Column: Tree View (Top) + Standard Output Log (Bottom) ────────
    if (TimeGUI::BeginPanel("StateTree_MidCol", TEVector2(midW, totalH), false))
    {
        if (TimeGUI::BeginPanel("StateTree_TreeView", TEVector2(0.0f, topH), true))
        {
            TimeGUI::TextColored(theme.Accent, "State Hierarchy");
            TimeGUI::Separator();
            if (graph.States.IsEmpty())
                TimeGUI::TextMuted("No states yet. Click Add Root on the left.");
            else
                DrawStateTreeRecursive(graph, 0, 0, st);
        }
        TimeGUI::EndPanel();

        if (TimeGUI::BeginPanel("StateTree_OutputLog", TEVector2(0.0f, botH), true))
        {
            TimeGUI::BeginRow(6.0f);
            TimeGUI::TextColored(theme.Accent, "Output Log");
            if (TimeGUI::Button("All##STLogAll"))
                st.LogFilter = 0;
            if (TimeGUI::Button("Info##STLogInfo"))
                st.LogFilter = 1;
            if (TimeGUI::Button("Warn##STLogWarn"))
                st.LogFilter = 2;
            if (TimeGUI::Button("Error##STLogErr"))
                st.LogFilter = 3;
            if (TimeGUI::Button("Clear##STLogClr"))
                st.Logs.Clear();
            TimeGUI::EndRow();
            TimeGUI::Separator();
            for (size_t i = 0; i < st.Logs.Num(); ++i)
            {
                const StateTreeLogEntry &e = st.Logs[i];
                if (st.LogFilter == 1 && e.Severity != 0)
                    continue;
                if (st.LogFilter == 2 && e.Severity != 1)
                    continue;
                if (st.LogFilter == 3 && e.Severity != 2)
                    continue;
                const TEColor col =
                    (e.Severity == 2) ? theme.Error : ((e.Severity == 1) ? theme.Warning : theme.TextPrimary);
                TimeGUI::TextColored(col, e.Message);
            }
        }
        TimeGUI::EndPanel();
    }
    TimeGUI::EndPanel();

    // ── Right Pane: Selected State Inspector ─────────────────────────────────
    if (TimeGUI::BeginPanel("StateTree_RightInspector", TEVector2(rightW, totalH), true))
    {
        TimeGUI::TextColored(theme.Accent, "State Properties");
        TimeGUI::Separator();
        TERef<StateNode> sel = graph.FindStateByID(st.SelectedStateID);
        if (!sel)
        {
            TimeGUI::TextMuted("Select a state in the tree to edit its properties.");
        }
        else
        {
            if (TimeGUI::InputText("State Name##STSelName", sel->StateName))
                dirty = true;
            TimeGUI::TextMuted(TEString::Format("ID: %llu", static_cast<unsigned long long>(sel->ID)));
            if (graph.InitialStateNodeID != sel->ID)
            {
                if (TimeGUI::Button("Set as Entry State##STSetInit", TEVector2(-1.0f, 24.0f)))
                {
                    graph.InitialStateNodeID = sel->ID;
                    dirty = true;
                }
            }
            else
            {
                TimeGUI::TextColored(theme.Success, "Entry State");
            }

            // Tasks section
            TimeGUI::Separator();
            TimeGUI::TextMuted("Tasks");
            TEArray<TEString> taskTypes = StateTreeNodeRegistry::GetRegisteredTaskTypes();
            if (!taskTypes.IsEmpty())
            {
                st.NewTaskTypeIdx = Clamp(st.NewTaskTypeIdx, 0, static_cast<int32>(taskTypes.Num()) - 1);
                TimeGUI::BeginRow(4.0f);
                TimeGUI::Combo("##STTaskType", &st.NewTaskTypeIdx, taskTypes,
                               UIDimension::Px(Max(80.0f, TimeGUI::GetRemainingRowWidth() - 68.0f)));
                if (EditorUtils::SuccessIconButton("Add##STAddTask", "UI/AddIcon", TEVector2(62.0f, 24.0f)))
                {
                    sel->AddTickTask(StateTreeNodeRegistry::CreateTaskInstance(
                        taskTypes[static_cast<size_t>(st.NewTaskTypeIdx)]));
                    dirty = true;
                }
                TimeGUI::EndRow();
            }
            int32 removeTask = -1;
            for (size_t t = 0; t < sel->TickTasks.Num(); ++t)
            {
                TimeGUI::PushID(static_cast<int32>(t));
                TimeGUI::BeginRow(4.0f);
                TimeGUI::Text(sel->TickTasks[t].NodeId);
                if (EditorUtils::DangerIconButton("##DelSTTask", "UI/DeleteIcon", TEVector2(24.0f, 20.0f)))
                    removeTask = static_cast<int32>(t);
                TimeGUI::EndRow();
                TimeGUI::PopID();
            }
            if (removeTask >= 0)
            {
                sel->TickTasks.RemoveAt(static_cast<size_t>(removeTask));
                dirty = true;
            }

            // Outgoing Transitions
            TimeGUI::Separator();
            TimeGUI::TextMuted("Outgoing Transitions");
            TEArray<TEString> condTypes = StateTreeNodeRegistry::GetRegisteredConditionTypes();
            TEArray<TEString> targetNames;
            TEArray<uint64_t> targetIds;
            for (size_t i = 0; i < graph.States.Num(); ++i)
            {
                if (graph.States[i] && graph.States[i]->ID != sel->ID)
                {
                    targetNames.Add(graph.States[i]->StateName);
                    targetIds.Add(graph.States[i]->ID);
                }
            }
            if (!targetNames.IsEmpty())
            {
                st.TargetStateIdx = Clamp(st.TargetStateIdx, 0, static_cast<int32>(targetNames.Num()) - 1);
                TimeGUI::Combo("To##STTransTarget", &st.TargetStateIdx, targetNames);
                if (!condTypes.IsEmpty())
                {
                    st.NewCondTypeIdx = Clamp(st.NewCondTypeIdx, 0, static_cast<int32>(condTypes.Num()) - 1);
                    TimeGUI::Combo("If##STTransCond", &st.NewCondTypeIdx, condTypes);
                }
                if (TimeGUI::Button("+ Add Transition##STAddTrans", TEVector2(-1.0f, 24.0f)))
                {
                    StateTreeConditionInstance cond;
                    if (!condTypes.IsEmpty())
                        cond = StateTreeNodeRegistry::CreateConditionInstance(
                            condTypes[static_cast<size_t>(st.NewCondTypeIdx)]);
                    graph.ConnectStates(sel->ID, targetIds[static_cast<size_t>(st.TargetStateIdx)], cond);
                    dirty = true;
                }
            }
            int32 removeTrans = -1;
            for (size_t ti = 0; ti < graph.Transitions.Num(); ++ti)
            {
                const StateTransition &tr = graph.Transitions[ti];
                if (tr.FromStateID != sel->ID)
                    continue;
                TERef<StateNode> dst = graph.FindStateByID(tr.ToStateID);
                TimeGUI::PushID(4000 + static_cast<int32>(ti));
                TimeGUI::BeginRow(4.0f);
                TimeGUI::Text("-> " + (dst ? dst->StateName : TEString("?")));
                if (!tr.Condition.NodeId.IsEmpty())
                    TimeGUI::TextMuted("(" + tr.Condition.NodeId + ")");
                if (EditorUtils::DangerIconButton("##DelSTTr", "UI/DeleteIcon", TEVector2(24.0f, 20.0f)))
                    removeTrans = static_cast<int32>(ti);
                TimeGUI::EndRow();
                TimeGUI::PopID();
            }
            if (removeTrans >= 0)
            {
                graph.Transitions.RemoveAt(static_cast<size_t>(removeTrans));
                dirty = true;
            }

            TimeGUI::Separator();
            if (EditorUtils::DangerIconButton("Delete State##STDelState", "UI/DeleteIcon", TEVector2(-1.0f, 24.0f)))
            {
                const uint64_t rmId = sel->ID;
                for (int32 i = static_cast<int32>(graph.Transitions.Num()) - 1; i >= 0; --i)
                {
                    if (graph.Transitions[static_cast<size_t>(i)].FromStateID == rmId ||
                        graph.Transitions[static_cast<size_t>(i)].ToStateID == rmId)
                        graph.Transitions.RemoveAt(static_cast<size_t>(i));
                }
                for (size_t i = 0; i < graph.States.Num(); ++i)
                {
                    if (graph.States[i] && graph.States[i]->ParentStateID == rmId)
                        graph.States[i]->ParentStateID = 0;
                }
                for (size_t i = 0; i < graph.States.Num(); ++i)
                {
                    if (graph.States[i] && graph.States[i]->ID == rmId)
                    {
                        graph.States.RemoveAt(i);
                        break;
                    }
                }
                if (graph.InitialStateNodeID == rmId)
                    graph.InitialStateNodeID = graph.States.IsEmpty() ? 0 : graph.States[0]->ID;
                st.SelectedStateID = graph.States.IsEmpty() ? 0 : graph.States[0]->ID;
                dirty = true;
            }
        }
    }
    TimeGUI::EndPanel();

    TimeGUI::EndRow();

    if (dirty)
    {
        ValidateStateTree(st, graph);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }
}

static AssetEditorDescriptorComponent BuildStateTreeEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "StateTreeAsset";
    desc.Category = "AI";
    desc.Description = "Hierarchical StateTree behavior asset";
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    { return "StateTree: " + name + "\nType: StateTree\nPropertyCount: 0\n"; };
    desc.DrawEditorFn = &DrawStateTreeEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab) -> bool
    {
        if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
            return false;
        if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetStateTreeTabStates().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/AI/StateTreeIcon", min, max); };
    return desc;
}

TE_REGISTER_ASSET_EDITOR_EXT(StateTreeAsset, BuildStateTreeEditorDesc)
