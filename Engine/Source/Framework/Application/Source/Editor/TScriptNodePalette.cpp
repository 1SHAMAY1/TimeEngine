#include "PreRequisites.h"
#include "TScriptNodePalette.hpp"
#include "ComponentRegistry.hpp"
#include "DualViewAssetEditor.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptAutoComplete.hpp"

namespace
{
static void PopulateCallPinsFromReflection(UINodeGraph &graph, GraphNode &node, const TEString &fnName, bool isPure)
{
    if (!isPure)
    {
        graph.AddPin(node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        graph.AddPin(node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
    }

    const TEFunctionDesc *desc = TEReflectionRegistry::Get().FindFunction(fnName);
    if (desc)
    {
        for (size_t i = 0; i < desc->Params.Num(); ++i)
        {
            const auto &p = desc->Params[i];
            TEString tName = TEReflectionRegistry::Get().GetTypeName(p.TypeId);
            if (tName.IsEmpty())
                tName = "any";
            graph.AddPin(node, p.Name.IsEmpty() ? ("arg" + TEString::FromInt(static_cast<int32>(i))) : p.Name, tName,
                         ENodePinKind::Data, ENodePinDir::Input, "", true);
        }
        if (desc->ReturnTypeId != TE_INVALID_TYPE_ID)
        {
            TEString retName = TEReflectionRegistry::Get().GetTypeName(desc->ReturnTypeId);
            if (!retName.IsEmpty() && retName != "void")
                graph.AddPin(node, "Return", retName, ENodePinKind::Data, ENodePinDir::Output);
        }
        return;
    }

    // Generic fallback pins for builtins without reflection descriptors
    if (fnName == "Log" || fnName == "Print" || fnName == "TE_CORE_INFO" || fnName == "TE_CORE_WARN" ||
        fnName == "TE_CORE_ERROR")
    {
        graph.AddPin(node, "message", "string", ENodePinKind::Data, ENodePinDir::Input, "\"\"", true);
    }
    else if (fnName == "Assert")
    {
        graph.AddPin(node, "condition", "bool", ENodePinKind::Data, ENodePinDir::Input, "true", true);
    }
}

static EFlowControlKind ParseFlowKind(const TEString &key)
{
    if (key == "switch")
        return EFlowControlKind::Switch;
    if (key == "while")
        return EFlowControlKind::While;
    if (key == "for_range")
        return EFlowControlKind::ForRange;
    if (key == "for")
        return EFlowControlKind::For;
    if (key == "sequence")
        return EFlowControlKind::Sequence;
    if (key == "parallel")
        return EFlowControlKind::Parallel;
    if (key == "break")
        return EFlowControlKind::Break;
    if (key == "return")
        return EFlowControlKind::Return;
    return EFlowControlKind::Branch;
}
} // namespace

TEArray<GraphPaletteEntry> TScriptNodePalette::BuildPalette(const TEArray<DualViewVariable> &variables,
                                                            const TScriptProgram *activeProgram,
                                                            const TEString &parentClassName)
{
    (void)parentClassName;
    TEArray<GraphPaletteEntry> entries;
    TESet<TEString> seenKeys;

    auto AddUnique = [&](const GraphPaletteEntry &e)
    {
        if (seenKeys.Contains(e.FactoryKey))
            return;
        seenKeys.Add(e.FactoryKey);
        entries.Add(e);
    };

    // 1. Flow Control (fixed small set mapped to FlowControlGraphNode)
    const struct FlowDef
    {
        const char *label;
        const char *key;
        const char *desc;
        const char *icon;
    } flows[] = {
        {"Branch (If / Else)", "flow:branch", "Conditional execution branch", "Graph/BranchNodeIcon"},
        {"Switch", "flow:switch", "Multi-case switch statement", "Graph/BranchNodeIcon"},
        {"While Loop", "flow:while", "Repeat while condition is true", "Graph/LoopNodeIcon"},
        {"For Range", "flow:for_range", "Iterate over a collection", "Graph/LoopNodeIcon"},
        {"For Loop", "flow:for", "Classic C-style loop", "Graph/LoopNodeIcon"},
        {"Sequence", "flow:sequence", "Execute statements in order", "Graph/SequenceNodeIcon"},
        {"Parallel", "flow:parallel", "Execute independent branches concurrently", "Graph/ParallelNodeIcon"},
        {"Break", "flow:break", "Exit enclosing loop or switch", "Graph/BranchNodeIcon"},
        {"Return", "flow:return", "Return from current event/function", "Graph/BranchNodeIcon"},
    };
    for (const auto &f : flows)
    {
        GraphPaletteEntry e;
        e.Label = f.label;
        e.Category = "Flow Control";
        e.Description = f.desc;
        e.FactoryKey = f.key;
        e.IconPath = f.icon;
        e.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::FlowControl,
                                              (TEString(f.key) == "flow:parallel") ? EFlowControlKind::Parallel
                                                                                   : EFlowControlKind::Branch);
        e.Role = EGraphNodeRole::FlowControl;
        AddUnique(e);
    }

    // 2. Dynamic Asset Variables (from DualViewTabState::Variables)
    for (size_t i = 0; i < variables.Num(); ++i)
    {
        const auto &v = variables[i];
        if (v.Name.IsEmpty())
            continue;

        GraphPaletteEntry getE;
        getE.Label = "Get " + v.Name;
        getE.Category = "Variables";
        getE.Description = "Read variable " + v.Name + " (" + v.TypeName + ")";
        getE.FactoryKey = "var:get:" + v.Name;
        getE.TypeName = v.TypeName;
        getE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::GetProperty);
        getE.Role = EGraphNodeRole::GetProperty;
        getE.IsPure = true;
        AddUnique(getE);

        GraphPaletteEntry setE;
        setE.Label = "Set " + v.Name;
        setE.Category = "Variables";
        setE.Description = "Write variable " + v.Name + " (" + v.TypeName + ")";
        setE.FactoryKey = "var:set:" + v.Name;
        setE.TypeName = v.TypeName;
        setE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::SetProperty);
        setE.Role = EGraphNodeRole::SetProperty;
        AddUnique(setE);
    }

    // 3. Dynamic Events / Hooks from code-edit autocomplete (zero hardcoded event list!)
    for (const auto &item : TScriptAutoComplete::GetAllBuiltins())
    {
        if (item.Kind == TScriptCompletionKind::Hook)
        {
            GraphPaletteEntry e;
            e.Label = "Event: " + item.Label;
            e.Category = "Events";
            e.Description = item.Detail;
            e.FactoryKey = "event:" + item.Label;
            e.IconPath = "Graph/EventNodeIcon";
            e.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Event);
            e.Role = EGraphNodeRole::Event;
            AddUnique(e);
        }
        else if (item.Kind == TScriptCompletionKind::Function)
        {
            GraphPaletteEntry e;
            e.Label = item.Label;
            e.Category = "Builtins";
            e.Description = item.Detail;
            e.FactoryKey = "call:" + item.Label;
            e.IconPath = "Graph/FunctionNodeIcon";
            e.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Call);
            e.Role = EGraphNodeRole::Call;
            AddUnique(e);
        }
    }

    // 4. Local functions from active script AST (if any)
    if (activeProgram)
    {
        for (const auto &stmt : activeProgram->topLevel)
        {
            if (stmt && stmt->type == ASTNodeType::EventFunc)
            {
                auto fn = StaticCastRef<EventFuncNode>(stmt);
                GraphPaletteEntry e;
                e.Label = "Call " + fn->eventName;
                e.Category = "Script Functions";
                e.Description = "Local function defined in this script";
                e.FactoryKey = "call:" + fn->eventName;
                e.IconPath = "Graph/FunctionNodeIcon";
                e.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Call);
                e.Role = EGraphNodeRole::Call;
                AddUnique(e);
            }
        }
    }

    // 5. Reflected Functions (TEReflectionRegistry — zero manual authoring)
    TEReflectionRegistry::Get().GetAllFunctionIds().ForEach(
        [&](const TEString &fnName, const TEFuncId &)
        {
            const TEFunctionDesc *desc = TEReflectionRegistry::Get().FindFunction(fnName);
            if (!desc || desc->IsPrivate())
                return;
            GraphPaletteEntry e;
            e.Label = desc->DisplayName.IsEmpty() ? fnName : desc->DisplayName;
            if (desc->Category.IsEmpty())
            {
                e.Category = "Reflected Functions";
            }
            else
            {
                TEString cat = "Reflected";
                ForEachCategorySegment(TEStringView(desc->Category.c_str(), desc->Category.Len()),
                                       [&](TEStringView seg) { cat += " / " + TEString(seg); });
                e.Category = cat;
            }
            TEString tip = desc->GetTooltip();
            e.Description = tip.IsEmpty() ? fnName : tip;
            if (desc->IsAsync())
                e.Description += " [Async]";
            if (desc->IsMultiOut())
                e.Description += " [MultiOut]";
            e.FactoryKey = "call:" + fnName;
            e.IconPath = "Graph/FunctionNodeIcon";
            e.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Call);
            e.Role = EGraphNodeRole::Call;
            e.IsPure = desc->IsPure();
            AddUnique(e);
        });

    // 6. Reflected Classes & TEProperty fields
    TEReflectionRegistry::Get().GetAllClasses().ForEach(
        [&](const TEString &clsName, const TEClass &cls)
        {
            for (const auto &prop : cls.GetProperties())
            {
                if (prop.IsPrivate())
                    continue;
                TEString full = clsName + "." + prop.GetName();
                TEString propCat = "Reflected Properties";
                if (!prop.GetCategory().IsEmpty())
                {
                    propCat = "Reflected Properties";
                    ForEachCategorySegment(TEStringView(prop.GetCategory().c_str(), prop.GetCategory().Len()),
                                           [&](TEStringView seg) { propCat += " / " + TEString(seg); });
                }
                TEString tip = prop.GetTooltip();

                GraphPaletteEntry getE;
                getE.Label = "Get " + full;
                getE.Category = propCat;
                getE.Description = tip.IsEmpty() ? prop.GetTypeName() : tip;
                getE.FactoryKey = "prop:get:" + full;
                getE.TypeName = prop.GetTypeName();
                getE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::GetProperty);
                getE.Role = EGraphNodeRole::GetProperty;
                getE.IsPure = true;
                AddUnique(getE);

                if (!prop.IsReadOnly())
                {
                    GraphPaletteEntry setE;
                    setE.Label = "Set " + full;
                    setE.Category = propCat;
                    setE.Description = tip.IsEmpty() ? prop.GetTypeName() : tip;
                    setE.FactoryKey = "prop:set:" + full;
                    setE.TypeName = prop.GetTypeName();
                    setE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::SetProperty);
                    setE.Role = EGraphNodeRole::SetProperty;
                    AddUnique(setE);
                }
            }
        });

    // 7. ECS ComponentRegistry properties
    ComponentRegistry::Get().GetComponents().ForEach(
        [&](const TEString &compName, const ComponentMetadata &meta)
        {
            for (const auto &prop : meta.Properties)
            {
                TEString full = compName + "." + prop.Name;
                GraphPaletteEntry getE;
                getE.Label = "Get " + full;
                getE.Category = "Components";
                getE.Description = meta.DisplayName.IsEmpty() ? compName : meta.DisplayName;
                getE.FactoryKey = "prop:get:" + full;
                getE.TypeName = "any";
                getE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::GetProperty);
                getE.Role = EGraphNodeRole::GetProperty;
                getE.IsPure = true;
                AddUnique(getE);
            }
        });

    // 8. Operators & Literals & Annotations
    const char *ops[] = {"+", "-", "*", "/", "%", "==", "!=", "<", ">", "<=", ">=", "&&", "||", "!"};
    for (const char *op : ops)
    {
        GraphPaletteEntry e;
        e.Label = TEString("Op ") + op;
        e.Category = "Operators";
        e.Description = "Operator expression";
        e.FactoryKey = TEString("op:") + op;
        e.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Operator);
        e.Role = EGraphNodeRole::Operator;
        e.IsPure = true;
        AddUnique(e);
    }

    GraphPaletteEntry litE;
    litE.Label = "Literal Value";
    litE.Category = "Values";
    litE.Description = "Constant literal expression";
    litE.FactoryKey = "literal:float";
    litE.TypeName = "float";
    litE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Literal);
    litE.Role = EGraphNodeRole::Literal;
    litE.IsPure = true;
    AddUnique(litE);

    GraphPaletteEntry varDeclE;
    varDeclE.Label = "Declare Local Variable";
    varDeclE.Category = "Variables";
    varDeclE.Description = "var name = value";
    varDeclE.FactoryKey = "vardecl:new_var";
    varDeclE.TypeName = "var";
    varDeclE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::VarDecl);
    varDeclE.Role = EGraphNodeRole::VarDecl;
    AddUnique(varDeclE);

    GraphPaletteEntry noteE;
    noteE.Label = "Custom Note";
    noteE.Category = "Annotations";
    noteE.Description = "Resizable comment box saved in ---GRAPH_LAYOUT---";
    noteE.FactoryKey = "note:box";
    noteE.IconPath = "Graph/NoteNodeIcon";
    noteE.HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Note);
    noteE.Role = EGraphNodeRole::Note;
    AddUnique(noteE);

    return entries;
}

TERef<GraphNode> TScriptNodePalette::CreateNodeFromEntry(UINodeGraph &graph, const GraphPaletteEntry &entry,
                                                         const TEVector2 &worldPos)
{
    if (entry.FactoryKey.StartsWith("note:"))
    {
        auto note = CreateRef<NoteGraphNode>("Designer note...");
        note->Position = worldPos;
        note->LayoutKey = "note:" + TEString::FromUInt64(graph.AllocateNodeId());
        return note;
    }

    if (entry.FactoryKey.StartsWith("flow:"))
    {
        TEString kindStr = entry.FactoryKey.Mid(5);
        auto node = CreateRef<FlowControlGraphNode>(ParseFlowKind(kindStr));
        node->Position = worldPos;
        node->LayoutKey = "flow:" + kindStr + ":" + TEString::FromUInt64(graph.AllocateNodeId());
        switch (node->FlowKind)
        {
        case EFlowControlKind::Branch:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input, "true", true);
            graph.AddPin(*node, "True", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "False", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            break;
        case EFlowControlKind::Switch:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Value", "any", ENodePinKind::Data, ENodePinDir::Input, "0", true);
            node->CaseValues.Add("0");
            graph.AddPin(*node, "Case 0", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "Default", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            break;
        case EFlowControlKind::While:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input, "true", true);
            graph.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            break;
        case EFlowControlKind::ForRange:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Collection", "any", ENodePinKind::Data, ENodePinDir::Input, "items", true);
            graph.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "Element", "any", ENodePinKind::Data, ENodePinDir::Output);
            graph.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            break;
        case EFlowControlKind::For:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input, "i < 10", true);
            graph.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            break;
        case EFlowControlKind::Sequence:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Then 0", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "Then 1", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            node->DynamicBranchCount = 2;
            break;
        case EFlowControlKind::Parallel:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Branch 0", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "Branch 1", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            graph.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
            node->DynamicBranchCount = 2;
            break;
        case EFlowControlKind::Break:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            break;
        case EFlowControlKind::Return:
            graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
            graph.AddPin(*node, "Value", "any", ENodePinKind::Data, ENodePinDir::Input, "", true);
            break;
        }
        return node;
    }

    if (entry.FactoryKey.StartsWith("op:"))
    {
        TEString op = entry.FactoryKey.Mid(3);
        bool isUnary = (op == "!");
        auto node = CreateRef<OperatorGraphNode>(op, isUnary);
        node->Position = worldPos;
        node->LayoutKey = "op:" + op + ":" + TEString::FromUInt64(graph.AllocateNodeId());
        if (isUnary)
            graph.AddPin(*node, "In", "bool", ENodePinKind::Data, ENodePinDir::Input, "false", true);
        else
        {
            graph.AddPin(*node, "A", "any", ENodePinKind::Data, ENodePinDir::Input, "0", true);
            graph.AddPin(*node, "B", "any", ENodePinKind::Data, ENodePinDir::Input, "0", true);
        }
        TEString outType = (op == "==" || op == "!=" || op == "<" || op == ">" || op == "<=" || op == ">=" ||
                            op == "&&" || op == "||" || op == "!")
                               ? "bool"
                               : "float";
        graph.AddPin(*node, "Result", outType, ENodePinKind::Data, ENodePinDir::Output);
        return node;
    }

    auto node = CreateRef<GraphNode>();
    node->Title = entry.Label;
    node->Category = entry.Category;
    node->IconPath = entry.IconPath;
    node->HeaderColor = entry.HeaderColor;
    node->Role = entry.Role;
    node->Position = worldPos;

    if (entry.FactoryKey.StartsWith("event:"))
    {
        TEString evtName = entry.FactoryKey.Mid(6);
        node->SymbolName = evtName;
        node->Title = evtName;
        node->LayoutKey = "event:" + evtName;
        graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Output);

        // Dynamically derive event parameters from TScriptAutoComplete Hook snippet (zero hardcoding!)
        for (const auto &item : TScriptAutoComplete::GetAllBuiltins())
        {
            if (item.Kind == TScriptCompletionKind::Hook && item.Label == evtName)
            {
                int32 lp = item.InsertText.Find("(");
                int32 rp = (lp != -1) ? item.InsertText.Find(")", lp) : -1;
                if (lp != -1 && rp > lp + 1)
                {
                    TEString paramList = item.InsertText.Substr(lp + 1, rp - lp - 1).Trim();
                    node->Metadata = paramList;
                    TEArray<TEString> params = paramList.Split(",");
                    for (size_t pi = 0; pi < params.Num(); ++pi)
                    {
                        TEArray<TEString> toks = params[pi].Trim().Split(" ");
                        if (toks.Num() >= 2)
                            graph.AddPin(*node, toks.Back(), toks[0], ENodePinKind::Data, ENodePinDir::Output);
                        else if (toks.Num() == 1 && !toks[0].IsEmpty())
                            graph.AddPin(*node, toks[0], "var", ENodePinKind::Data, ENodePinDir::Output);
                    }
                }
                break;
            }
        }
    }
    else if (entry.FactoryKey.StartsWith("call:"))
    {
        TEString fnName = entry.FactoryKey.Mid(5);
        node->SymbolName = fnName;
        node->Title = fnName;
        node->LayoutKey = "call:" + fnName + ":" + TEString::FromUInt64(graph.AllocateNodeId());
        PopulateCallPinsFromReflection(graph, *node, fnName, entry.IsPure);
    }
    else if (entry.FactoryKey.StartsWith("var:get:") || entry.FactoryKey.StartsWith("prop:get:"))
    {
        TEString name = entry.FactoryKey.StartsWith("var:get:") ? entry.FactoryKey.Mid(8) : entry.FactoryKey.Mid(9);
        node->SymbolName = name;
        node->Title = "Get " + name;
        node->Role = EGraphNodeRole::GetProperty;
        node->LayoutKey = "get:" + name + ":" + TEString::FromUInt64(graph.AllocateNodeId());
        graph.AddPin(*node, name, entry.TypeName.IsEmpty() ? "any" : entry.TypeName, ENodePinKind::Data,
                     ENodePinDir::Output);
    }
    else if (entry.FactoryKey.StartsWith("var:set:") || entry.FactoryKey.StartsWith("prop:set:"))
    {
        TEString name = entry.FactoryKey.StartsWith("var:set:") ? entry.FactoryKey.Mid(8) : entry.FactoryKey.Mid(9);
        node->SymbolName = name;
        node->Title = "Set " + name;
        node->Role = EGraphNodeRole::SetProperty;
        node->LayoutKey = "set:" + name + ":" + TEString::FromUInt64(graph.AllocateNodeId());
        graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        graph.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        graph.AddPin(*node, name, entry.TypeName.IsEmpty() ? "any" : entry.TypeName, ENodePinKind::Data,
                     ENodePinDir::Input, "0", true);
    }
    else if (entry.FactoryKey.StartsWith("literal:"))
    {
        node->SymbolName = "0";
        node->Title = "Literal";
        node->Role = EGraphNodeRole::Literal;
        node->Metadata = entry.TypeName.IsEmpty() ? "float" : entry.TypeName;
        node->LayoutKey = "lit:" + TEString::FromUInt64(graph.AllocateNodeId());
        graph.AddPin(*node, "Value", node->Metadata, ENodePinKind::Data, ENodePinDir::Input, "0", true);
        graph.AddPin(*node, "Out", node->Metadata, ENodePinKind::Data, ENodePinDir::Output);
    }
    else if (entry.FactoryKey.StartsWith("vardecl:"))
    {
        node->SymbolName = "newVar";
        node->Title = "Var Decl";
        node->Role = EGraphNodeRole::VarDecl;
        node->Metadata = "var";
        node->LayoutKey = "vardecl:" + TEString::FromUInt64(graph.AllocateNodeId());
        graph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        graph.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        graph.AddPin(*node, "Name", "string", ENodePinKind::Data, ENodePinDir::Input, "newVar", true);
        graph.AddPin(*node, "Init", "any", ENodePinKind::Data, ENodePinDir::Input, "0", true);
    }

    return node;
}
