#include "PreRequisites.h"
#include "TScriptAssetEditor.hpp"
#include "TScriptAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "TScriptAutoComplete.hpp"
#include "TScriptSyntaxHighlighter.hpp"
#include "TScriptLexer.hpp"
#include "TScriptParser.hpp"
#include "TScriptReflectionSync.hpp"
#include "Reflection/TEReflection.hpp"
#include "ComponentRegistry.hpp"
#include "TimeGUI.hpp"

TE_REGISTER_ASSET_EDITOR(TScriptAssetEditor)

TScriptAssetEditor::TScriptAssetEditor() : DualViewAssetEditor(/*hasViewport=*/false)
{
    m_CodeEditor.SetLanguage(ECodeLanguage::TScript);

    // Register TScript Palette Nodes (Designer-First Visual Node Creation)
    auto &palette = m_Canvas.GetPalette();
    GraphPinType flowType(GraphPinKind::Flow, "Flow", TEColor::White());
    GraphPinType anyType(GraphPinKind::Any, "Value", TEColor(0.2f, 0.8f, 1.0f, 1.0f));

    palette.RegisterNode("Event (on_ready)", "Events", "EventNode", "Lifecycle ready event entry point",
        [flowType]() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "on_ready";
            node->NodeType = "EventNode";
            node->Category = "Events";
            node->HeaderColor = TEColor(0.2f, 0.7f, 0.4f, 1.0f);
            node->OutputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Event (on_update)", "Events", "EventNode", "Lifecycle per-frame tick event",
        [flowType, anyType]() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "on_update";
            node->NodeType = "EventNode";
            node->Category = "Events";
            node->HeaderColor = TEColor(0.2f, 0.7f, 0.4f, 1.0f);
            node->OutputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Output));
            node->OutputPins.Add(GraphPin(0, 0, "dt", anyType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Event (on_collision)", "Events", "EventNode", "Physics collision trigger event",
        [flowType, anyType]() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "on_collision";
            node->NodeType = "EventNode";
            node->Category = "Events";
            node->HeaderColor = TEColor(0.85f, 0.5f, 0.2f, 1.0f);
            node->OutputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Output));
            node->OutputPins.Add(GraphPin(0, 0, "otherId", anyType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Log Message", "Functions", "CallFunctionNode", "Prints a message to output console",
        [flowType, anyType]() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Log";
            node->NodeType = "CallFunctionNode";
            node->Category = "Functions";
            node->HeaderColor = TEColor(0.25f, 0.55f, 0.85f, 1.0f);
            node->InputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Input));
            node->InputPins.Add(GraphPin(0, 0, "Message", anyType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Output));
            return node;
        });

    palette.RegisterNode("Branch (If)", "Logic", "BranchNode", "Conditional execution flow branching",
        [flowType, anyType]() -> TERef<GraphNode>
        {
            auto node = CreateRef<GraphNode>();
            node->Title = "Branch";
            node->NodeType = "BranchNode";
            node->Category = "Logic";
            node->HeaderColor = TEColor(0.6f, 0.3f, 0.7f, 1.0f);
            node->InputPins.Add(GraphPin(0, 0, "Exec", flowType, PinDirection::Input));
            node->InputPins.Add(GraphPin(0, 0, "Condition", anyType, PinDirection::Input));
            node->OutputPins.Add(GraphPin(0, 0, "True", flowType, PinDirection::Output));
            node->OutputPins.Add(GraphPin(0, 0, "False", flowType, PinDirection::Output));
            return node;
        });
}

void TScriptAssetEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "Assets/Data/TScriptIcon", min, max);
    /* Legacy procedural icon:
    float w = max.x - min.x;
    float pad = w * 0.12f;

    // Card background in Electric Blue / Cyan
    dl.AddRectFilled(min, max, TIMEGUI_COL32(30, 130, 230, 230), 4.0f);
    TEVector2 iMin(min.x + pad, min.y + pad);
    TEVector2 iMax(max.x - pad, max.y - pad);
    dl.AddRectFilled(iMin, iMax, TIMEGUI_COL32(18, 26, 38, 255), 2.0f);

    float cx = (iMin.x + iMax.x) * 0.5f;
    float cy = (iMin.y + iMax.y) * 0.5f;

    // Code Brackets Icon "{ }"
    dl.AddText(TEVector2(cx - 7.0f, cy - 8.0f), TIMEGUI_COL32(0, 220, 255, 255), "{ }");
    */
}

void TScriptAssetEditor::OnDrawVarEdit(EditorTab &tab)
{
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "TScript Inspector");
    TimeGUI::Separator();

    if (m_AllowGraphView)
    {
        auto selectedNode = m_Canvas.GetPrimarySelectedNode(m_WorkingGraph);
        if (selectedNode)
        {
            TimeGUI::TextColored(TEColor(0.2f, 0.9f, 0.5f, 1.0f), "Selected Logic Node");
            TimeGUI::Text("Title: %s", selectedNode->Title.c_str());
            TimeGUI::Text("Type:  %s", selectedNode->NodeType.c_str());
            TimeGUI::DragFloat2("Position", &selectedNode->Position.x, 1.0f);
            
            TimeGUI::TextDisabled("Input Pins: %d", (int)selectedNode->InputPins.Num());
            TimeGUI::TextDisabled("Output Pins: %d", (int)selectedNode->OutputPins.Num());

            TimeGUI::Spacing();
            TimeGUI::Separator();
        }
    }

    auto InsertAtClassEnd = [&](const TEString &snippet)
    {
        TEString cur = m_CodeEditor.GetText();
        if (!cur.IsEmpty() && !cur.EndsWith("\n"))
            cur += "\n";
        m_CodeEditor.SetText(cur + snippet);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    };

    TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f), "Quick API & Logic Inserts");

    if (TimeGUI::Button("Add on_ready()", TEVector2(-1.0f, 24.0f)))
    {
        TEString cur = m_CodeEditor.GetText();
        if (!cur.Contains("on_ready()"))
        {
            InsertAtClassEnd("\n    on_ready() {\n        TE_CORE_INFO(\"Initialized\")\n    }\n");
        }
    }

    if (TimeGUI::Button("Add on_update(float dt)", TEVector2(-1.0f, 24.0f)))
    {
        TEString cur = m_CodeEditor.GetText();
        if (!cur.Contains("on_update"))
        {
            InsertAtClassEnd("\n    on_update(float dt) {\n    }\n");
        }
    }

    if (TimeGUI::Button("Add on_collision(id)", TEVector2(-1.0f, 24.0f)))
    {
        TEString cur = m_CodeEditor.GetText();
        if (!cur.Contains("on_collision"))
        {
            InsertAtClassEnd("\n    on_collision(uint64 otherId) {\n    }\n");
        }
    }

    TimeGUI::Spacing();
    TimeGUI::Separator();

    if (TimeGUI::CollapsingHeader("Variables & Types"))
    {
        if (TimeGUI::Button("Add var (float)", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    float speed = 5.0\n");
        if (TimeGUI::Button("Add var (int)", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    int health = 100\n");
        if (TimeGUI::Button("Add var (bool)", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    bool isActive = true\n");
        if (TimeGUI::Button("Add var (string)", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    string label = \"Entity\"\n");
    }

    if (TimeGUI::CollapsingHeader("Functions & Control Flow"))
    {
        if (TimeGUI::Button("Add Custom Function", TEVector2(-1.0f, 22.0f)))
        {
            TEString cur = m_CodeEditor.GetText();
            TEString fnName = "my_function";
            int suffix = 2;
            while (cur.Contains(fnName + "("))
            {
                fnName = "my_function_" + TEString::FromInt(suffix++);
            }
            InsertAtClassEnd("\n    void " + fnName + "() {\n        TE_CORE_INFO(\"Called " + fnName + "\")\n    }\n");
        }
        if (TimeGUI::Button("Insert if / else", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    // if (condition) { } else { }\n");
        if (TimeGUI::Button("Insert for loop", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    // for (int i = 0; i < 10; ++i) { }\n");
    }

    if (TimeGUI::CollapsingHeader("Entity, Transform & Log"))
    {
        if (TimeGUI::Button("Insert Log(\"...\")", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    // Log(\"Message\");\n");
        if (TimeGUI::Button("Insert transform.position", TEVector2(-1.0f, 22.0f)))
            InsertAtClassEnd("\n    // transform.position\n");
    }

    if (TimeGUI::CollapsingHeader("Reflected Engine Types"))
    {
        const auto &components = ComponentRegistry::Get().GetComponents();
        const auto &classes = TEReflectionRegistry::Get().GetAllClasses();
        const auto &functions = TEReflectionRegistry::Get().GetAllFunctions();

        if (components.IsEmpty() && classes.IsEmpty() && functions.IsEmpty())
        {
            TimeGUI::TextDisabled("No reflected types registered.");
        }
        else
        {
            if (!components.IsEmpty() && TimeGUI::TreeNodeEx("Engine Components"))
            {
                components.ForEach([&](const TEString &compName, const ComponentMetadata &meta)
                {
                    if (TimeGUI::TreeNodeEx(compName))
                    {
                        for (const auto &prop : meta.Properties)
                        {
                            TEString btnLabel = prop.Name + "###comp_prop_" + compName + "_" + prop.Name;
                            if (TimeGUI::Button(btnLabel.c_str(), TEVector2(-1.0f, 20.0f)))
                            {
                                InsertAtClassEnd("\n    // " + compName + "." + prop.Name + "\n");
                            }
                        }
                        TimeGUI::TreePop();
                    }
                });
                TimeGUI::TreePop();
            }

            if (!classes.IsEmpty() && TimeGUI::TreeNodeEx("Reflected Classes"))
            {
                classes.ForEach([&](const TEString &className, const TEClass &teClass)
                {
                    if (TimeGUI::TreeNodeEx(className))
                    {
                        for (const auto &prop : teClass.GetProperties())
                        {
                            TimeGUI::TextDisabled("%s %s", prop.GetTypeName().c_str(), prop.GetName().c_str());
                        }
                        TimeGUI::TreePop();
                    }
                });
                TimeGUI::TreePop();
            }

            if (!functions.IsEmpty() && TimeGUI::TreeNodeEx("Reflected Engine APIs"))
            {
                functions.ForEach([&](const TEString &fnName, const TEFunctionThunk &)
                {
                    TEString btnLabel = fnName + "()###refl_fn_" + fnName;
                    if (TimeGUI::Button(btnLabel.c_str(), TEVector2(-1.0f, 20.0f)))
                    {
                        InsertAtClassEnd("\n    // " + fnName + "()\n");
                    }
                });
                TimeGUI::TreePop();
            }
        }
    }
}

void TScriptAssetEditor::OnGraphToScript(Graph &graph, TEString &outScript)
{
    // Generate clean, modern TScript class code from graph nodes
    TEString className = "Sample_TScript";
    if (!m_LastLoadedPath.IsEmpty())
    {
        className = m_LastLoadedPath.GetFilename();
        if (className.EndsWith(".tscript"))
            className = className.Left(className.Length() - 8);
    }

    TEString result = "class " + className + " : TComponent\n";

    // Variables & Properties
    for (const auto &node : graph.GetNodes())
    {
        if (node && node->NodeType == "VariableNode")
        {
            result += "    var " + node->Title + " = 0\n";
        }
    }
    result += "\n";

    // Event Handlers
    bool hasOnReady = false;
    bool hasOnUpdate = false;
    bool hasOnCollision = false;

    for (const auto &node : graph.GetNodes())
    {
        if (!node) continue;

        if (node->Title.Equals("on_ready", ESearchCase::IgnoreCase) || node->Title.Equals("OnReady", ESearchCase::IgnoreCase))
        {
            hasOnReady = true;
            result += "    on_ready() {\n";
            result += "        TE_CORE_INFO(\"" + className + " initialized.\")\n";
            result += "    }\n\n";
        }
        else if (node->Title.Equals("on_update", ESearchCase::IgnoreCase) || node->Title.Equals("OnUpdate", ESearchCase::IgnoreCase))
        {
            hasOnUpdate = true;
            result += "    on_update(float dt) {\n";
            result += "    }\n\n";
        }
        else if (node->Title.Equals("on_collision", ESearchCase::IgnoreCase) || node->Title.Equals("OnCollision", ESearchCase::IgnoreCase))
        {
            hasOnCollision = true;
            result += "    on_collision(uint64 otherId) {\n";
            result += "    }\n\n";
        }
    }

    if (!hasOnReady)
    {
        result += "    on_ready() {\n        TE_CORE_INFO(\"Ready\")\n    }\n\n";
    }

    outScript = result;
}

void TScriptAssetEditor::OnValidateScript(const TEString &inScript, TEArray<CodeDiagnostic> &outDiagnostics)
{
    if (inScript == m_LastValidatedScript)
    {
        outDiagnostics = m_LastCachedDiagnostics;
        return;
    }
    DualViewAssetEditor::OnValidateScript(inScript, outDiagnostics);
}

bool TScriptAssetEditor::OnScriptToGraph(const TEString &inScript, Graph &outGraph, TEString &outError)
{
    m_LastValidatedScript = inScript;
    m_LastCachedDiagnostics.Clear();

    TScriptDiagnostic diag;
    TScriptProgram parsedProgram;
    if (!TScriptParser::ValidateSource(inScript, &diag, &parsedProgram))
    {
        CodeDiagnostic codeDiag;
        codeDiag.Line = diag.line > 0 ? diag.line : 1;
        codeDiag.Column = diag.column > 0 ? diag.column : 1;
        codeDiag.Length = diag.length > 0 ? diag.length : 1;
        codeDiag.Message = diag.message;
        codeDiag.Suggestion = diag.suggestion;
        codeDiag.IsWarning = false;
        m_LastCachedDiagnostics.Add(codeDiag);

        outError = diag.message;
        return false;
    }

    // Register any parsed classes, structs, and enums immediately in TEReflectionRegistry
    TScriptReflectionSync::RegisterProgram(parsedProgram, "");
    // Helper to calculate exact node dimensions based on title and pins
    auto CalcNodeDimensions = [](const TERef<GraphNode> &node, float &outWidth, float &outHeight)
    {
        float titleW = TimeGUI::CalcTextSize(node->Title).x;
        float maxPinLabelW = 0.0f;
        for (const auto &p : node->InputPins)
        {
            float pw = TimeGUI::CalcTextSize(p.Name).x;
            if (pw > maxPinLabelW) maxPinLabelW = pw;
        }
        for (const auto &p : node->OutputPins)
        {
            float pw = TimeGUI::CalcTextSize(p.Name).x;
            if (pw > maxPinLabelW) maxPinLabelW = pw;
        }
        outWidth = Max(180.0f, Max(titleW + 55.0f, maxPinLabelW * 2.0f + 55.0f));
        size_t maxPins = Max(node->InputPins.Num(), node->OutputPins.Num());
        outHeight = 32.0f + (float)maxPins * 24.0f + 16.0f;
        node->Size = TEVector2(outWidth, outHeight);
    };

    // Cache existing node positions to preserve layout during live sync
    TEMap<TEString, TEVector2> existingPositions;
    for (const auto &node : outGraph.GetNodes())
    {
        if (node)
        {
            existingPositions[node->Title] = node->Position;
        }
    }

    outGraph.Clear();
    uint64_t nextId = 1;
    GraphPinType flowPinType(GraphPinKind::Flow, "Exec", TEColor(0.2f, 0.8f, 1.0f, 1.0f));
    GraphPinType valuePinType(GraphPinKind::Any, "Value", TEColor(0.3f, 0.9f, 0.5f, 1.0f));

    float currentY = 80.0f;
    const float wirePadding = 80.0f;
    const float branchMargin = 45.0f;

    // Detect on_ready() / OnReady()
    if (inScript.Contains("on_ready", ESearchCase::IgnoreCase) || inScript.Contains("OnReady", ESearchCase::IgnoreCase))
    {
        auto eventNode = CreateRef<GraphNode>();
        eventNode->ID = nextId++;
        eventNode->Title = "on_ready";
        eventNode->NodeType = "EventNode";
        eventNode->Category = "Events";
        eventNode->HeaderColor = TEColor(0.2f, 0.7f, 0.4f, 1.0f);
        eventNode->OutputPins.Add(GraphPin(eventNode->ID * 100 + 1, eventNode->ID, "Exec", flowPinType, PinDirection::Output));

        float eventW = 0.0f, eventH = 0.0f;
        CalcNodeDimensions(eventNode, eventW, eventH);

        auto itPos = existingPositions.find("on_ready");
        if (itPos != existingPositions.end())
        {
            eventNode->Position = itPos->second;
        }
        else
        {
            eventNode->Position = TEVector2(80.0f, currentY);
        }
        outGraph.AddNode(eventNode);

        float branchHeight = eventH;

        // If it also contains Log, add connected Log node spaced based on eventNode dimensions
        if (inScript.Contains("Log(", ESearchCase::IgnoreCase) || inScript.Contains("Log (", ESearchCase::IgnoreCase))
        {
            auto logNode = CreateRef<GraphNode>();
            logNode->ID = nextId++;
            logNode->Title = "Log";
            logNode->NodeType = "CallFunctionNode";
            logNode->Category = "Functions";
            logNode->HeaderColor = TEColor(0.25f, 0.55f, 0.85f, 1.0f);
            logNode->InputPins.Add(GraphPin(logNode->ID * 100 + 1, logNode->ID, "Exec", flowPinType, PinDirection::Input));
            logNode->InputPins.Add(GraphPin(logNode->ID * 100 + 2, logNode->ID, "Message", valuePinType, PinDirection::Input));
            logNode->OutputPins.Add(GraphPin(logNode->ID * 100 + 3, logNode->ID, "Exec", flowPinType, PinDirection::Output));

            float logW = 0.0f, logH = 0.0f;
            CalcNodeDimensions(logNode, logW, logH);

            auto itLogPos = existingPositions.find("Log");
            if (itLogPos != existingPositions.end())
            {
                logNode->Position = itLogPos->second;
            }
            else
            {
                logNode->Position = TEVector2(eventNode->Position.x + eventW + wirePadding, eventNode->Position.y);
            }
            outGraph.AddNode(logNode);

            outGraph.AddConnection(eventNode->OutputPins[0].ID, logNode->InputPins[0].ID);
            branchHeight = Max(branchHeight, logH);
        }

        currentY = Max(currentY + branchHeight + branchMargin, eventNode->Position.y + branchHeight + branchMargin);
    }

    // Detect on_update() / OnUpdate()
    if (inScript.Contains("on_update", ESearchCase::IgnoreCase) || inScript.Contains("OnUpdate", ESearchCase::IgnoreCase))
    {
        auto updateNode = CreateRef<GraphNode>();
        updateNode->ID = nextId++;
        updateNode->Title = "on_update";
        updateNode->NodeType = "EventNode";
        updateNode->Category = "Events";
        updateNode->HeaderColor = TEColor(0.2f, 0.7f, 0.4f, 1.0f);
        updateNode->OutputPins.Add(GraphPin(updateNode->ID * 100 + 1, updateNode->ID, "Exec", flowPinType, PinDirection::Output));
        updateNode->OutputPins.Add(GraphPin(updateNode->ID * 100 + 2, updateNode->ID, "dt", valuePinType, PinDirection::Output));

        float updW = 0.0f, updH = 0.0f;
        CalcNodeDimensions(updateNode, updW, updH);

        auto itUpdPos = existingPositions.find("on_update");
        if (itUpdPos != existingPositions.end())
        {
            updateNode->Position = itUpdPos->second;
        }
        else
        {
            updateNode->Position = TEVector2(80.0f, currentY);
        }
        outGraph.AddNode(updateNode);

        currentY = Max(currentY + updH + branchMargin, updateNode->Position.y + updH + branchMargin);
    }

    // Detect on_collision() / OnCollision()
    if (inScript.Contains("on_collision", ESearchCase::IgnoreCase) || inScript.Contains("OnCollision", ESearchCase::IgnoreCase))
    {
        auto collNode = CreateRef<GraphNode>();
        collNode->ID = nextId++;
        collNode->Title = "on_collision";
        collNode->NodeType = "EventNode";
        collNode->Category = "Events";
        collNode->HeaderColor = TEColor(0.85f, 0.5f, 0.2f, 1.0f);
        collNode->OutputPins.Add(GraphPin(collNode->ID * 100 + 1, collNode->ID, "Exec", flowPinType, PinDirection::Output));
        collNode->OutputPins.Add(GraphPin(collNode->ID * 100 + 2, collNode->ID, "otherId", valuePinType, PinDirection::Output));

        float colW = 0.0f, colH = 0.0f;
        CalcNodeDimensions(collNode, colW, colH);

        auto itColPos = existingPositions.find("on_collision");
        if (itColPos != existingPositions.end())
        {
            collNode->Position = itColPos->second;
        }
        else
        {
            collNode->Position = TEVector2(80.0f, currentY);
        }
        outGraph.AddNode(collNode);
    }

    return true;
}
