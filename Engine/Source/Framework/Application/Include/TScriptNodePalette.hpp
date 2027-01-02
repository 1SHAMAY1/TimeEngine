#pragma once

#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEString.hpp"
#include "TScriptAST.hpp"
#include "Widgets/UINodeGraph.hpp"

struct DualViewVariable;

/**
 * Dynamic, zero-authoring palette builder that aggregates:
 *  - Dynamic Events/Hooks from TScriptAutoComplete & active AST
 *  - TEReflectionRegistry functions & class TEProperty fields
 *  - ComponentRegistry ECS components & properties
 *  - Current asset DualViewVariable list (Get / Set)
 *  - Core FlowControl, Operator, Literal, VarDecl, and Note primitives
 */
class TE_API TScriptNodePalette
{
public:
    static TEArray<GraphPaletteEntry> BuildPalette(const TEArray<DualViewVariable> &variables,
                                                   const TScriptProgram *activeProgram = nullptr,
                                                   const TEString &parentClassName = "",
                                                   const TEArray<GraphLocalVar> *localVars = nullptr);

    static TERef<GraphNode> CreateNodeFromEntry(UINodeGraph &graph, const GraphPaletteEntry &entry,
                                                const TEVector2 &worldPos);
};
