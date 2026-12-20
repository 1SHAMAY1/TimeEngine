#include "PreRequisites.h"
#include "StateTreeAssetEditor.hpp"
#include "AI/StateTreeGraph.hpp"
#include "AI/StateTreeTasks.hpp"
#include "AI/StateTreeConditions.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

TEString StateTreeAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    StateTreeAsset asset(name);
    PopulateSampleAsset(CreateRef<StateTreeAsset>(name), name);
    return "";
}

void StateTreeAssetEditor::PopulateSampleAsset(TERef<StateTreeAsset> asset, const TEString &name) const
{
    if (!asset)
        return;
    asset->SetName(name);
    auto graph = asset->GetGraph();
    if (!graph)
    {
        graph = CreateRef<StateTreeGraph>(name);
        asset->SetGraph(graph);
    }
    graph->Clear();

    auto root = graph->CreateRootNode({60.0f, 120.0f});
    auto state1 = graph->CreateState("State 1", {280.0f, 80.0f});
    auto state2 = graph->CreateState("State 2", {520.0f, 80.0f});

    auto log1 = CreateRef<STDebugLogTask>();
    log1->Message = "Entered State 1";
    state1->AddEnterTask(log1);

    auto waitTask = CreateRef<STWaitTask>();
    waitTask->Duration = 2.0f;
    state1->AddTickTask(waitTask);

    auto log2 = CreateRef<STDebugLogTask>();
    log2->Message = "Entered State 2";
    state2->AddEnterTask(log2);

    auto timerCond = CreateRef<STTimerCondition>();
    timerCond->RequiredDuration = 2.0f;

    graph->ConnectStates(root->ID, state1->ID);
    graph->ConnectStates(state1->ID, state2->ID, timerCond);
}

StateTreeAssetEditor::TabState &StateTreeAssetEditor::GetOrCreateTabState(EditorTab &tab)
{
    auto *existing = m_TabStates.Find(tab.AssetPath);
    if (existing && existing->Asset)
        return *existing;

    TabState state;
    if (tab.LoadedAsset)
        state.Asset = DynamicPointerCast<StateTreeAsset>(tab.LoadedAsset);

    if (!state.Asset)
    {
        state.Asset = CreateRef<StateTreeAsset>(tab.Title.IsEmpty() ? "StateTree" : tab.Title);
        if (!tab.AssetPath.IsEmpty() && TEFileSystem::Exists(tab.AssetPath))
            state.Asset->LoadFromFile(tab.AssetPath);
        else
            PopulateSampleAsset(state.Asset, tab.Title.IsEmpty() ? "StateTree" : tab.Title);
    }

    if (auto graph = state.Asset->GetGraph())
    {
        if (auto init = graph->GetInitialState())
            state.SelectedStateID = init->ID;
    }

    m_TabStates[tab.AssetPath] = state;
    return m_TabStates[tab.AssetPath];
}

void StateTreeAssetEditor::DrawTaskInspector(const TEString &label, TEArray<TERef<IStateTask>> &tasks, bool &dirty)
{
    TimeGUI::PushID(label.c_str());
    TimeGUI::TextColored(TEColor(0.65f, 0.85f, 1.0f, 1.0f), "%s (%zu)", label.c_str(), tasks.GetSize());
    if (tasks.IsEmpty())
    {
        TimeGUI::TextDisabled("  (No tasks assigned)");
        TimeGUI::PopID();
        return;
    }

    int removeIdx = -1;
    for (size_t i = 0; i < tasks.GetSize(); ++i)
    {
        auto &task = tasks[i];
        if (!task) continue;
        TimeGUI::PushID((int)i);
        TEString tType = task->GetTaskType();
        TimeGUI::Text("* %s", tType.c_str());
        TimeGUI::SameLine();
        if (TimeGUI::InvisibleButton("##DelTask", TEVector2(18.0f, 18.0f)))
            removeIdx = (int)i;
        {
            TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
            TEVector2 rMin = TimeGUI::GetItemRectMin();
            TEVector2 rMax = TimeGUI::GetItemRectMax();
            TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.5f, center.y - 6.5f),
                                        TEVector2(center.x + 6.5f, center.y + 6.5f), TIMEGUI_COL32(255, 115, 115, 255));
        }

        TimeGUI::Indent(12.0f);
        auto drawFieldLabel = [](const char *fieldLabel) {
            TimeGUI::Text("%s", fieldLabel);
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(160.0f);
        };
        if (tType == "STMoveToPositionTask")
        {
            auto *t = static_cast<STMoveToPositionTask *>(task.get());
            drawFieldLabel("Target Pos");
            if (TimeGUI::DragFloat2("##TargetPos", &t->TargetPosition.x, 1.0f)) dirty = true;
            if (TimeGUI::Checkbox("Patrol Mode", &t->bPatrolMode)) dirty = true;
        }
        else if (tType == "STMoveToEntityTask")
        {
            auto *t = static_cast<STMoveToEntityTask *>(task.get());
            drawFieldLabel("Target Entity");
            if (TimeGUI::InputText("##TargetEntity", t->TargetEntityName)) dirty = true;
        }
        else if (tType == "STPlayAnimationTask")
        {
            auto *t = static_cast<STPlayAnimationTask *>(task.get());
            drawFieldLabel("Clip Name");
            if (TimeGUI::InputText("##ClipName", t->ClipName)) dirty = true;
        }
        else if (tType == "STWaitTask")
        {
            auto *t = static_cast<STWaitTask *>(task.get());
            drawFieldLabel("Duration (s)");
            if (TimeGUI::DragFloat("##WaitDur", &t->Duration, 0.05f, 0.0f, 300.0f, "%.2f")) dirty = true;
        }
        else if (tType == "STPlaySoundTask")
        {
            auto *t = static_cast<STPlaySoundTask *>(task.get());
            if (EditorUtils::DrawAssetPathPicker("Sound Clip", t->SoundClip, "AudioClip", &dirty))
                dirty = true;
        }
        else if (tType == "STExecuteTScriptTask")
        {
            auto *t = static_cast<STExecuteTScriptTask *>(task.get());
            if (EditorUtils::DrawAssetPathPicker("Script", t->ScriptPath, "TScript", &dirty))
                dirty = true;
            drawFieldLabel("Function");
            if (TimeGUI::InputText("##ScriptFunc", t->FunctionName)) dirty = true;
        }
        else if (tType == "STDebugLogTask")
        {
            auto *t = static_cast<STDebugLogTask *>(task.get());
            drawFieldLabel("Message");
            if (TimeGUI::InputText("##DebugLogMsg", t->Message)) dirty = true;
        }
        else if (tType == "STSetTagTask")
        {
            auto *t = static_cast<STSetTagTask *>(task.get());
            drawFieldLabel("Add Tag");
            if (TimeGUI::InputText("##AddTag", t->AddTag)) dirty = true;
            drawFieldLabel("Remove Tag");
            if (TimeGUI::InputText("##RemoveTag", t->RemoveTag)) dirty = true;
        }
        TimeGUI::Unindent(12.0f);
        TimeGUI::PopID();
    }

    if (removeIdx >= 0)
    {
        tasks.RemoveAt((size_t)removeIdx);
        dirty = true;
    }
    TimeGUI::PopID();
}

void StateTreeAssetEditor::DrawConditionInspector(TERef<IStateCondition> cond, bool &dirty)
{
    if (!cond)
    {
        TimeGUI::TextDisabled("    Condition: Always (Immediate)");
        return;
    }
    TEString cType = cond->GetConditionType();
    TimeGUI::TextColored(TEColor(0.95f, 0.8f, 0.4f, 1.0f), "    Condition: %s", cType.c_str());
    TimeGUI::Indent(16.0f);
    auto drawCondLabel = [](const char *fieldLabel) {
        TimeGUI::Text("%s", fieldLabel);
        TimeGUI::SameLine();
        TimeGUI::SetNextItemWidth(150.0f);
    };
    if (cType == "STDistanceCondition")
    {
        auto *c = static_cast<STDistanceCondition *>(cond.get());
        drawCondLabel("Target");
        if (TimeGUI::InputText("##DistTarget", c->TargetEntityName)) dirty = true;
        drawCondLabel("Max Distance");
        if (TimeGUI::DragFloat("##MaxDist", &c->MaxDistance, 1.0f, 0.0f, 100000.0f)) dirty = true;
    }
    else if (cType == "STHealthCondition")
    {
        auto *c = static_cast<STHealthCondition *>(cond.get());
        drawCondLabel("Min Health");
        if (TimeGUI::DragFloat("##MinHP", &c->MinHealth, 1.0f, 0.0f, 10000.0f)) dirty = true;
        drawCondLabel("Max Health");
        if (TimeGUI::DragFloat("##MaxHP", &c->MaxHealth, 1.0f, 0.0f, 10000.0f)) dirty = true;
    }
    else if (cType == "STHasTagCondition")
    {
        auto *c = static_cast<STHasTagCondition *>(cond.get());
        drawCondLabel("Tag Path");
        if (TimeGUI::InputText("##TagPath", c->TagPath)) dirty = true;
        if (TimeGUI::Checkbox("Check Target", &c->bTargetEntity)) dirty = true;
    }
    else if (cType == "STHasLineOfSightCondition")
    {
        auto *c = static_cast<STHasLineOfSightCondition *>(cond.get());
        drawCondLabel("Target");
        if (TimeGUI::InputText("##LOSTarget", c->TargetEntityName)) dirty = true;
    }
    else if (cType == "STTimerCondition")
    {
        auto *c = static_cast<STTimerCondition *>(cond.get());
        drawCondLabel("Duration (s)");
        if (TimeGUI::DragFloat("##TimerDur", &c->RequiredDuration, 0.05f, 0.0f, 300.0f, "%.2f")) dirty = true;
    }
    else if (cType == "STTScriptCondition")
    {
        auto *c = static_cast<STTScriptCondition *>(cond.get());
        drawCondLabel("Function");
        if (TimeGUI::InputText("##CondFunc", c->FunctionName)) dirty = true;
    }
    TimeGUI::Unindent(16.0f);
}

void StateTreeAssetEditor::DrawTreeRecursive(TERef<StateTreeGraph> graph, const TEArray<TERef<StateNode>> &allStates,
                                             uint64_t parentID, int depth, float paneWidth, uint64_t initialID,
                                             TabState &ts, uint64_t &removeStateID, bool &dirty)
{
    (void)dirty;
    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    float indentPx = 14.0f + (float)depth * 18.0f;

    for (size_t i = 0; i < allStates.GetSize(); ++i)
    {
        const auto &sn = allStates[i];
        if (!sn || sn->ParentStateID != parentID)
            continue;

        bool isSelected = (sn->ID == ts.SelectedStateID);
        bool isInitial = (sn->ID == initialID);

        // Draw tree connector lines (vertical trunk + horizontal branch)
        TEVector2 cur = TimeGUI::GetCursorScreenPos();
        float lineX = cur.x + indentPx - 10.0f;
        float midY = cur.y + 10.0f;
        dl.AddLine(TEVector2(lineX, cur.y - 4.0f), TEVector2(lineX, midY), TIMEGUI_COL32(95, 135, 185, 200), 1.5f);
        dl.AddLine(TEVector2(lineX, midY), TEVector2(lineX + 8.0f, midY), TIMEGUI_COL32(95, 135, 185, 200), 1.5f);

        // Count tasks + outgoing transition target
        int taskCount = (int)(sn->EnterTasks.GetSize() + sn->TickTasks.GetSize() + sn->ExitTasks.GetSize());
        TEString transHint;
        for (const auto &conn : graph->GetConnections())
        {
            if (conn.SourceNodeID == sn->ID)
            {
                for (const auto &targetSn : allStates)
                {
                    if (targetSn && targetSn->ID == conn.TargetNodeID)
                    {
                        transHint = " -> " + targetSn->StateName;
                        break;
                    }
                }
                if (!transHint.IsEmpty()) break;
            }
        }

        TEString label = (isInitial ? "[Start] " : "") + sn->StateName;
        if (taskCount > 0)
            label += " [" + TEString::FromInt(taskCount) + "T]";
        if (!transHint.IsEmpty())
            label += transHint;

        TimeGUI::PushID((int)sn->ID);
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + indentPx);
        float selW = Max(60.0f, paneWidth - indentPx - 42.0f);
        if (TimeGUI::Selectable(label.c_str(), isSelected, 0, TEVector2(selW, 0.0f)))
            ts.SelectedStateID = sn->ID;

        if (allStates.GetSize() > 1)
        {
            TimeGUI::SameLine();
            if (TimeGUI::InvisibleButton("##DelState", TEVector2(18.0f, 18.0f)))
                removeStateID = sn->ID;
            TEVector2 rMin = TimeGUI::GetItemRectMin();
            TEVector2 rMax = TimeGUI::GetItemRectMax();
            TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
            UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.5f, center.y - 6.5f),
                                        TEVector2(center.x + 6.5f, center.y + 6.5f), TIMEGUI_COL32(255, 115, 115, 255));
        }
        TimeGUI::PopID();

        DrawTreeRecursive(graph, allStates, sn->ID, depth + 1, paneWidth, initialID, ts, removeStateID, dirty);
    }
}

void StateTreeAssetEditor::DrawEditor(EditorTab &tab)
{
    TabState &ts = GetOrCreateTabState(tab);
    auto graph = ts.Asset ? ts.Asset->GetGraph() : nullptr;
    if (!graph)
    {
        TimeGUI::TextDisabled("Invalid StateTreeAsset.");
        return;
    }

    bool dirty = false;

    // Top Toolbar
    if (EditorUtils::SuccessIconButton("Save (Ctrl+S)", "UI/SaveIcon"))
        SaveTab(tab);
    TimeGUI::SameLine();
    if (EditorUtils::WarningIconButton("Reset Sample", "Playback/RestartIcon"))
    {
        PopulateSampleAsset(ts.Asset, ts.Asset->GetName());
        if (auto init = graph->GetInitialState())
            ts.SelectedStateID = init->ID;
        dirty = true;
    }
    TimeGUI::Separator();

    // Collect StateNodes
    TEArray<TERef<StateNode>> stateNodes;
    for (const auto &node : graph->GetNodes())
    {
        if (node && node->NodeType == "StateNode")
            stateNodes.Add(StaticPointerCast<StateNode>(node));
    }

    auto initialState = graph->GetInitialState();
    uint64_t initialID = initialState ? initialState->ID : 0;

    TEVector2 avail = TimeGUI::GetContentRegionAvail();
    float leftW = Max(200.0f, avail.x * 0.34f);

    // Left Pane: State Tree Hierarchy
    if (TimeGUI::BeginChild("##StateTreeHierarchy", TEVector2(leftW, avail.y), true))
    {
        EditorUtils::DrawSectionHeader("State Tree");
        TimeGUI::SetNextItemWidth(Max(80.0f, leftW - 22.0f));
        TimeGUI::InputTextWithHint("##NewSTState", "State name...", ts.NewStateName);

        auto createNewState = [&](uint64_t parentID)
        {
            TEString sName = ts.NewStateName.IsEmpty()
                                 ? ("State " + TEString::FromInt((int)stateNodes.GetSize() + 1))
                                 : ts.NewStateName;
            auto created = graph->CreateState(sName, TEVector2(280.0f + (float)stateNodes.GetSize() * 180.0f, 100.0f));
            if (created)
            {
                created->ParentStateID = parentID;
                ts.SelectedStateID = created->ID;
            }
            ts.NewStateName.Clear();
            dirty = true;
        };

        if (EditorUtils::PrimaryIconButton("Sibling", "UI/AddIcon"))
        {
            uint64_t sibParent = 0;
            for (const auto &sn : stateNodes)
                if (sn->ID == ts.SelectedStateID) { sibParent = sn->ParentStateID; break; }
            createNewState(sibParent);
        }
        TimeGUI::SameLine();
        if (EditorUtils::SuccessIconButton("Child", "UI/AddIcon"))
            createNewState(ts.SelectedStateID);

        TimeGUI::Separator();

        // Root Node Header
        TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
        TEVector2 rPos = TimeGUI::GetCursorScreenPos();
        dl.AddRectFilled(rPos, TEVector2(rPos.x + leftW - 20.0f, rPos.y + 22.0f), TIMEGUI_COL32(45, 70, 110, 220), 4.0f);
        TimeGUI::SetCursorPosX(TimeGUI::GetCursorPosX() + 8.0f);
        TimeGUI::TextColored(TEColor(0.85f, 0.95f, 1.0f, 1.0f), "Root");
        TimeGUI::Spacing();

        uint64_t removeStateID = 0;
        DrawTreeRecursive(graph, stateNodes, 0, 0, leftW, initialID, ts, removeStateID, dirty);

        if (removeStateID != 0)
        {
            for (const auto &sn : stateNodes)
                if (sn->ParentStateID == removeStateID) sn->ParentStateID = 0;
            for (int c = (int)graph->GetConnections().GetSize() - 1; c >= 0; --c)
            {
                const auto &conn = graph->GetConnections()[c];
                if (conn.SourceNodeID == removeStateID || conn.TargetNodeID == removeStateID)
                    graph->GetConnections().RemoveAt((size_t)c);
            }
            for (int n = (int)graph->GetNodes().GetSize() - 1; n >= 0; --n)
            {
                if (graph->GetNodes()[n] && graph->GetNodes()[n]->ID == removeStateID)
                    graph->GetNodes().RemoveAt((size_t)n);
            }
            if (ts.SelectedStateID == removeStateID)
                ts.SelectedStateID = 0;
            dirty = true;
        }
    }
    TimeGUI::EndChild();

    TimeGUI::SameLine();

    // Right Pane: Selected State Tasks & Transitions
    if (TimeGUI::BeginChild("##StateTreeDetails", TEVector2(0.0f, avail.y), true))
    {
        TERef<StateNode> selected = nullptr;
        for (const auto &sn : stateNodes)
        {
            if (sn->ID == ts.SelectedStateID)
            {
                selected = sn;
                break;
            }
        }
        if (!selected && !stateNodes.IsEmpty())
        {
            selected = stateNodes[0];
            ts.SelectedStateID = selected->ID;
        }

        if (!selected)
        {
            TimeGUI::TextDisabled("Add or select a State on the left to assign Tasks and Transitions.");
        }
        else
        {
            EditorUtils::DrawSectionHeader("State Details");
            TEString nameEdit = selected->StateName;
            TimeGUI::Text("State Name");
            TimeGUI::SameLine();
            TimeGUI::SetNextItemWidth(180.0f);
            if (TimeGUI::InputText("##StateNameEdit", nameEdit) && !nameEdit.IsEmpty())
            {
                selected->StateName = nameEdit;
                selected->Title = nameEdit;
                dirty = true;
            }
            TimeGUI::SameLine();
            if (selected->ID != initialID && EditorUtils::PrimaryButton("Set Initial"))
            {
                // Rewire RootNode -> selected
                for (const auto &node : graph->GetNodes())
                {
                    if (node && node->NodeType == "StateRootNode")
                    {
                        for (int c = (int)graph->GetConnections().GetSize() - 1; c >= 0; --c)
                        {
                            if (graph->GetConnections()[c].SourceNodeID == node->ID)
                                graph->GetConnections().RemoveAt((size_t)c);
                        }
                        graph->ConnectStates(node->ID, selected->ID);
                        dirty = true;
                        break;
                    }
                }
            }

            // Assign Task Bar
            TimeGUI::Separator();
            EditorUtils::DrawSectionHeader("Tasks (UE5 IStateTask)");
            TEArray<TEString> taskTypes = GetRegisteredStateTaskTypes();
            if (!taskTypes.IsEmpty())
            {
                if (ts.SelectedTaskTypeIdx < 0 || ts.SelectedTaskTypeIdx >= (int)taskTypes.GetSize())
                    ts.SelectedTaskTypeIdx = 0;
                const char *slots[] = {"Enter", "Tick", "Exit"};
                TimeGUI::SetNextItemWidth(70.0f);
                if (TimeGUI::BeginCombo("##TaskSlot", slots[ts.TaskSlotIdx]))
                {
                    for (int s = 0; s < 3; ++s)
                        if (TimeGUI::Selectable(slots[s], ts.TaskSlotIdx == s)) ts.TaskSlotIdx = s;
                    TimeGUI::EndCombo();
                }
                TimeGUI::SameLine();
                TimeGUI::SetNextItemWidth(175.0f);
                if (TimeGUI::BeginCombo("##TaskClass", taskTypes[ts.SelectedTaskTypeIdx].c_str()))
                {
                    for (int t = 0; t < (int)taskTypes.GetSize(); ++t)
                        if (TimeGUI::Selectable(taskTypes[t].c_str(), ts.SelectedTaskTypeIdx == t)) ts.SelectedTaskTypeIdx = t;
                    TimeGUI::EndCombo();
                }
                TimeGUI::SameLine();
                if (EditorUtils::SuccessIconButton("Assign Task", "UI/AddIcon"))
                {
                    auto newTask = CreateStateTaskByType(taskTypes[ts.SelectedTaskTypeIdx]);
                    if (newTask)
                    {
                        if (ts.TaskSlotIdx == 0) selected->AddEnterTask(newTask);
                        else if (ts.TaskSlotIdx == 1) selected->AddTickTask(newTask);
                        else selected->AddExitTask(newTask);
                        dirty = true;
                    }
                }
            }

            DrawTaskInspector("Enter Tasks", selected->EnterTasks, dirty);
            DrawTaskInspector("Tick Tasks", selected->TickTasks, dirty);
            DrawTaskInspector("Exit Tasks", selected->ExitTasks, dirty);

            // Transitions Section
            TimeGUI::Separator();
            EditorUtils::DrawSectionHeader("Transitions (IStateCondition)");
            TEArray<TEString> condTypes = GetRegisteredStateConditionTypes();
            if (!stateNodes.IsEmpty() && !condTypes.IsEmpty())
            {
                if (ts.TargetStateIdx < 0 || ts.TargetStateIdx >= (int)stateNodes.GetSize())
                    ts.TargetStateIdx = 0;
                if (ts.SelectedCondTypeIdx < 0 || ts.SelectedCondTypeIdx >= (int)condTypes.GetSize())
                    ts.SelectedCondTypeIdx = 0;

                TimeGUI::SetNextItemWidth(110.0f);
                if (TimeGUI::BeginCombo("##TransTarget", stateNodes[ts.TargetStateIdx]->StateName.c_str()))
                {
                    for (int s = 0; s < (int)stateNodes.GetSize(); ++s)
                        if (TimeGUI::Selectable(stateNodes[s]->StateName.c_str(), ts.TargetStateIdx == s)) ts.TargetStateIdx = s;
                    TimeGUI::EndCombo();
                }
                TimeGUI::SameLine();
                TimeGUI::SetNextItemWidth(190.0f);
                if (TimeGUI::BeginCombo("##TransCond", condTypes[ts.SelectedCondTypeIdx].c_str()))
                {
                    for (int c = 0; c < (int)condTypes.GetSize(); ++c)
                        if (TimeGUI::Selectable(condTypes[c].c_str(), ts.SelectedCondTypeIdx == c)) ts.SelectedCondTypeIdx = c;
                    TimeGUI::EndCombo();
                }
                TimeGUI::SameLine();
                if (EditorUtils::SuccessIconButton("Add Transition", "UI/AddIcon"))
                {
                    auto cond = CreateStateConditionByType(condTypes[ts.SelectedCondTypeIdx]);
                    graph->ConnectStates(selected->ID, stateNodes[ts.TargetStateIdx]->ID, cond);
                    dirty = true;
                }
            }

            // List outgoing transitions from selected state
            auto &conns = graph->GetConnections();
            int condCursor = 0;
            int removeConnIdx = -1;
            int removeCondIdx = -1;
            for (size_t c = 0; c < conns.GetSize(); ++c)
            {
                if (conns[c].SourceNodeID != selected->ID)
                    continue;
                TEString targetName = "Unknown";
                for (const auto &sn : stateNodes)
                    if (sn->ID == conns[c].TargetNodeID) { targetName = sn->StateName; break; }

                TimeGUI::PushID((int)c);
                TimeGUI::Text("* -> %s", targetName.c_str());
                TimeGUI::SameLine();
                if (TimeGUI::InvisibleButton("##DelTrans", TEVector2(18.0f, 18.0f)))
                {
                    removeConnIdx = (int)c;
                    removeCondIdx = condCursor;
                }
                {
                    TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
                    TEVector2 rMin = TimeGUI::GetItemRectMin();
                    TEVector2 rMax = TimeGUI::GetItemRectMax();
                    TEVector2 center((rMin.x + rMax.x) * 0.5f, (rMin.y + rMax.y) * 0.5f);
                    UIIconAtlas::Get().DrawIcon(dl, "UI/DeleteIcon", TEVector2(center.x - 6.5f, center.y - 6.5f),
                                                TEVector2(center.x + 6.5f, center.y + 6.5f), TIMEGUI_COL32(255, 115, 115, 255));
                }

                TERef<IStateCondition> cond = (condCursor < (int)selected->TransitionConditions.GetSize())
                                                  ? selected->TransitionConditions[condCursor]
                                                  : nullptr;
                DrawConditionInspector(cond, dirty);
                TimeGUI::PopID();
                ++condCursor;
            }
            if (removeConnIdx >= 0)
            {
                conns.RemoveAt((size_t)removeConnIdx);
                if (removeCondIdx >= 0 && removeCondIdx < (int)selected->TransitionConditions.GetSize())
                    selected->TransitionConditions.RemoveAt((size_t)removeCondIdx);
                dirty = true;
            }
        }
    }
    TimeGUI::EndChild();

    if (dirty && !tab.AssetPath.IsEmpty())
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
}

bool StateTreeAssetEditor::SaveTab(EditorTab &tab)
{
    TabState *ts = m_TabStates.Find(tab.AssetPath);
    if (!ts || !ts->Asset || tab.AssetPath.IsEmpty())
        return false;
    bool ok = ts->Asset->SaveToFile(tab.AssetPath);
    if (ok)
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    return ok;
}

void StateTreeAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/StateTreeIcon", min, max);
}

TE_REGISTER_ASSET_EDITOR(StateTreeAssetEditor);
