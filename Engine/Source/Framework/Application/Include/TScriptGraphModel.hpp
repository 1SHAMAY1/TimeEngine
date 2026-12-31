#pragma once

#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "MathUtils.hpp"
#include "TScriptAST.hpp"
#include "Widgets/UINodeGraph.hpp"

struct GraphNoteLayout
{
    TEString Key;
    TEVector2 Position = {0.0f, 0.0f};
    TEVector2 Size = {260.0f, 120.0f};
    TEString Text;
};

struct TE_API GraphLayoutData
{
    TEMap<TEString, TEVector2> NodePositions;
    TEArray<GraphNoteLayout> Notes;

    static constexpr const char *kSectionSeparator = "---GRAPH_LAYOUT---";

    static GraphLayoutData Parse(const TEString &rawSection);
    TEString Serialize() const;
    void Clear()
    {
        NodePositions.Clear();
        Notes.Clear();
    }
};

struct TE_API GraphBuildReport
{
    TEArray<TEString> Warnings;
    bool HadCycle = false;
    size_t OrphanNodeCount = 0;
    size_t UnresolvedNodeCount = 0;
};

/**
 * Bidirectional AST <-> UINodeGraph bridge.
 *  - BuildFromProgram: converts TScriptProgram AST + GraphLayoutData into GraphNode hierarchy.
 *  - EmitTScript: walks Event/Hook Exec chains (cycle-guarded) to emit clean TScript & update GraphLayoutData.
 */
class TE_API TScriptGraphModel
{
public:
    static void RegisterKnownFunction(const TEString &name);

    static GraphBuildReport BuildFromProgram(const TScriptProgram &program, const GraphLayoutData &layout,
                                             UINodeGraph &outGraph, const TEString &sourceHint = "",
                                             const TEMap<TEString, TEString> *variableTypes = nullptr);

    static GraphBuildReport EmitTScript(const UINodeGraph &graph, GraphLayoutData &outLayout, TEString &outSource);
};
