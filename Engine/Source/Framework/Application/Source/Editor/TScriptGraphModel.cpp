#include "PreRequisites.h"
#include "TScriptGraphModel.hpp"
#include "ComponentRegistry.hpp"
#include "EngineTypes/TESet.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptAutoComplete.hpp"

namespace
{
static TEString EscapeNoteText(const TEString &s)
{
    TEString out;
    for (size_t i = 0; i < s.Length(); ++i)
    {
        char c = s[i];
        if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            continue;
        else if (c == '\\')
            out += "\\\\";
        else
            out += c;
    }
    return out;
}

static TEString UnescapeNoteText(const TEString &s)
{
    TEString out;
    for (size_t i = 0; i < s.Length(); ++i)
    {
        if (s[i] == '\\' && i + 1 < s.Length())
        {
            if (s[i + 1] == 'n')
            {
                out += '\n';
                ++i;
                continue;
            }
            if (s[i + 1] == '\\')
            {
                out += '\\';
                ++i;
                continue;
            }
        }
        out += s[i];
    }
    return out;
}

static bool ParseFloatSafe(const TEString &s, float &outVal)
{
    if (s.IsEmpty())
        return false;
    bool seenDigit = false;
    bool seenDot = false;
    for (size_t i = 0; i < s.Length(); ++i)
    {
        char c = s[i];
        if (i == 0 && (c == '-' || c == '+'))
            continue;
        if (c == '.' && !seenDot)
        {
            seenDot = true;
            continue;
        }
        if (c >= '0' && c <= '9')
        {
            seenDigit = true;
            continue;
        }
        return false;
    }
    if (!seenDigit)
        return false;
    outVal = s.ToFloat();
    return true;
}

static bool IsKnownFunction(const TEString &name, const TESet<TEString> &localFns)
{
    if (name.IsEmpty() || localFns.Contains(name))
        return true;
    if (TEReflectionRegistry::Get().FindFunction(name) != nullptr)
        return true;
    for (const auto &b : TScriptAutoComplete::GetAllBuiltins())
    {
        if (b.Label == name || b.Label.StartsWith(name + "("))
            return true;
    }
    return false;
}

static TEString ExprToInlineString(const ExprNode &expr)
{
    if (!expr)
        return "";
    switch (expr->type)
    {
    case ASTNodeType::Literal:
    {
        auto lit = StaticCastRef<LiteralNode>(expr);
        if (lit->value.IsString())
            return "\"" + lit->value.stringVal + "\"";
        if (lit->value.IsBool())
            return lit->value.boolVal ? "true" : "false";
        if (lit->value.IsNil())
            return "nil";
        if (lit->value.IsNumber())
        {
            double d = lit->value.numberVal;
            int64 iv = static_cast<int64>(d);
            if (Abs(d - static_cast<double>(iv)) < 1e-6)
                return TEString::FromInt64(iv);
            return TEString::FromDouble(d, 3);
        }
        return lit->value.ToString();
    }
    case ASTNodeType::Variable:
        return StaticCastRef<VariableNode>(expr)->name;
    case ASTNodeType::PropertyAccess:
    {
        auto p = StaticCastRef<PropertyAccessNode>(expr);
        return ExprToInlineString(p->object) + "." + p->field;
    }
    case ASTNodeType::BinaryOp:
    {
        auto b = StaticCastRef<BinaryOpNode>(expr);
        return "(" + ExprToInlineString(b->left) + " " + b->op + " " + ExprToInlineString(b->right) + ")";
    }
    case ASTNodeType::UnaryOp:
    {
        auto u = StaticCastRef<UnaryOpNode>(expr);
        return u->op + ExprToInlineString(u->operand);
    }
    case ASTNodeType::Call:
    {
        auto c = StaticCastRef<CallNode>(expr);
        TEString res = c->callee ? (ExprToInlineString(c->callee) + "." + c->name) : c->name;
        res += "(";
        for (size_t i = 0; i < c->args.Num(); ++i)
        {
            if (i > 0)
                res += ", ";
            res += ExprToInlineString(c->args[i]);
        }
        res += ")";
        return res;
    }
    default:
        return "";
    }
}

static TEString MakeUniqueLayoutKey(const TEString &baseKey, TESet<TEString> &usedKeys)
{
    if (!usedKeys.Contains(baseKey))
    {
        usedKeys.Add(baseKey);
        return baseKey;
    }
    int32 suffix = 2;
    while (true)
    {
        TEString candidate = baseKey + "#" + TEString::FromInt(suffix++);
        if (!usedKeys.Contains(candidate))
        {
            usedKeys.Add(candidate);
            return candidate;
        }
    }
}

static uint64 BuildDataExpr(UINodeGraph &graph, const ExprNode &expr, TESet<TEString> &usedKeys,
                            const GraphLayoutData &layout, float x, float y, uint64 &outPinId)
{
    outPinId = 0;
    if (!expr)
        return 0;

    if (expr->type == ASTNodeType::BinaryOp)
    {
        auto b = StaticCastRef<BinaryOpNode>(expr);
        auto opNode = CreateRef<OperatorGraphNode>(b->op, false);
        opNode->LayoutKey = MakeUniqueLayoutKey("op:" + b->op, usedKeys);
        if (auto *saved = layout.NodePositions.Find(opNode->LayoutKey))
            opNode->Position = *saved;
        else
            opNode->Position = TEVector2(x, y);

        GraphPin pA = graph.AddPin(*opNode, "A", "any", ENodePinKind::Data, ENodePinDir::Input,
                                   ExprToInlineString(b->left), true);
        GraphPin pB = graph.AddPin(*opNode, "B", "any", ENodePinKind::Data, ENodePinDir::Input,
                                   ExprToInlineString(b->right), true);
        GraphPin pOut = graph.AddPin(*opNode, "Result", "any", ENodePinKind::Data, ENodePinDir::Output);
        uint64 id = graph.AddNode(opNode);
        outPinId = pOut.Id;

        if (b->left && (b->left->type == ASTNodeType::BinaryOp || b->left->type == ASTNodeType::UnaryOp))
        {
            uint64 srcPin = 0;
            uint64 srcNode = BuildDataExpr(graph, b->left, usedKeys, layout, x - 160.0f, y - 35.0f, srcPin);
            graph.AddLink(srcNode, srcPin, id, pA.Id);
        }
        if (b->right && (b->right->type == ASTNodeType::BinaryOp || b->right->type == ASTNodeType::UnaryOp))
        {
            uint64 srcPin = 0;
            uint64 srcNode = BuildDataExpr(graph, b->right, usedKeys, layout, x - 160.0f, y + 35.0f, srcPin);
            graph.AddLink(srcNode, srcPin, id, pB.Id);
        }
        return id;
    }

    if (expr->type == ASTNodeType::UnaryOp)
    {
        auto u = StaticCastRef<UnaryOpNode>(expr);
        auto opNode = CreateRef<OperatorGraphNode>(u->op, true);
        opNode->LayoutKey = MakeUniqueLayoutKey("op:" + u->op, usedKeys);
        if (auto *saved = layout.NodePositions.Find(opNode->LayoutKey))
            opNode->Position = *saved;
        else
            opNode->Position = TEVector2(x, y);

        GraphPin pIn = graph.AddPin(*opNode, "In", "any", ENodePinKind::Data, ENodePinDir::Input,
                                    ExprToInlineString(u->operand), true);
        GraphPin pOut = graph.AddPin(*opNode, "Result", "any", ENodePinKind::Data, ENodePinDir::Output);
        uint64 id = graph.AddNode(opNode);
        outPinId = pOut.Id;

        if (u->operand && (u->operand->type == ASTNodeType::BinaryOp || u->operand->type == ASTNodeType::UnaryOp))
        {
            uint64 srcPin = 0;
            uint64 srcNode = BuildDataExpr(graph, u->operand, usedKeys, layout, x - 150.0f, y, srcPin);
            graph.AddLink(srcNode, srcPin, id, pIn.Id);
        }
        return id;
    }

    return 0;
}

struct BuildCtx
{
    UINodeGraph *Graph = nullptr;
    const GraphLayoutData *Layout = nullptr;
    TESet<TEString> UsedKeys;
    TESet<TEString> LocalFunctions;
    GraphBuildReport *Report = nullptr;
};

static uint64 BuildBlockChain(BuildCtx &ctx, const BlockNode &block, const TEString &pathPrefix, uint64 prevNodeId,
                              uint64 prevExecPinId, float startX, float startY);

static void PlaceNode(BuildCtx &ctx, GraphNode &node, const TEString &rawKey, float defaultX, float defaultY)
{
    node.LayoutKey = MakeUniqueLayoutKey(rawKey, ctx.UsedKeys);
    if (const TEVector2 *saved = ctx.Layout->NodePositions.Find(node.LayoutKey))
        node.Position = *saved;
    else
        node.Position = TEVector2(defaultX, defaultY);
}

static uint64 BuildStmtNode(BuildCtx &ctx, const StmtNode &stmt, const TEString &pathKey, uint64 prevNodeId,
                            uint64 prevExecPinId, float x, float y, uint64 &outNextExecPin)
{
    outNextExecPin = 0;
    if (!stmt)
        return prevNodeId;

    UINodeGraph &g = *ctx.Graph;
    auto LinkPrev = [&](uint64 newNodeId, uint64 execInPin)
    {
        if (prevNodeId != 0 && prevExecPinId != 0 && execInPin != 0)
            g.AddLink(prevNodeId, prevExecPinId, newNodeId, execInPin);
    };

    switch (stmt->type)
    {
    case ASTNodeType::If:
    {
        auto n = StaticCastRef<IfNode>(stmt);
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::Branch);
        PlaceNode(ctx, *node, pathKey + ":if", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pCond = g.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input,
                                  ExprToInlineString(n->condition), true);
        GraphPin pTrue = g.AddPin(*node, "True", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pFalse = g.AddPin(*node, "False", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);

        if (n->condition && (n->condition->type == ASTNodeType::BinaryOp || n->condition->type == ASTNodeType::UnaryOp))
        {
            uint64 srcPin = 0;
            uint64 srcId = BuildDataExpr(g, n->condition, ctx.UsedKeys, *ctx.Layout, x - 180.0f, y + 60.0f, srcPin);
            g.AddLink(srcId, srcPin, id, pCond.Id);
        }
        if (n->thenBlock)
            BuildBlockChain(ctx, *n->thenBlock, pathKey + "/then", id, pTrue.Id, x + 260.0f, y);
        if (n->elseBlock)
            BuildBlockChain(ctx, *n->elseBlock, pathKey + "/else", id, pFalse.Id, x + 260.0f, y + 160.0f);
        return id;
    }
    case ASTNodeType::Switch:
    {
        auto n = StaticCastRef<SwitchNode>(stmt);
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::Switch);
        PlaceNode(ctx, *node, pathKey + ":switch", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        g.AddPin(*node, "Value", "any", ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->expr), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);

        float branchY = y;
        for (size_t i = 0; i < n->cases.Num(); ++i)
        {
            const auto &c = n->cases[i];
            if (c.isDefault)
            {
                GraphPin pDef = g.AddPin(*node, "Default", "exec", ENodePinKind::Exec, ENodePinDir::Output);
                if (c.body)
                    BuildBlockChain(ctx, *c.body, pathKey + "/default", id, pDef.Id, x + 260.0f, branchY);
            }
            else
            {
                TEString caseExpr;
                for (size_t v = 0; v < c.values.Num(); ++v)
                {
                    if (v > 0)
                        caseExpr += ", ";
                    caseExpr += ExprToInlineString(c.values[v]);
                }
                node->CaseValues.Add(caseExpr);
                GraphPin pCase =
                    g.AddPin(*node, "Case " + caseExpr, "exec", ENodePinKind::Exec, ENodePinDir::Output);
                if (c.body)
                    BuildBlockChain(ctx, *c.body, pathKey + "/case" + TEString::FromInt(static_cast<int32>(i)), id,
                                    pCase.Id, x + 260.0f, branchY);
            }
            branchY += 130.0f;
        }
        return id;
    }
    case ASTNodeType::Parallel:
    {
        auto n = StaticCastRef<ParallelNode>(stmt);
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::Parallel);
        node->DynamicBranchCount = static_cast<int32>(n->branches.Num());
        PlaceNode(ctx, *node, pathKey + ":parallel", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        TEArray<GraphPin> brPins;
        for (size_t i = 0; i < n->branches.Num(); ++i)
            brPins.Add(g.AddPin(*node, "Branch " + TEString::FromInt(static_cast<int32>(i)), "exec",
                                ENodePinKind::Exec, ENodePinDir::Output));
        GraphPin pDone = g.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);

        for (size_t i = 0; i < n->branches.Num(); ++i)
        {
            if (n->branches[i])
                BuildBlockChain(ctx, *n->branches[i], pathKey + "/branch" + TEString::FromInt(static_cast<int32>(i)),
                                id, brPins[i].Id, x + 260.0f, y + static_cast<float>(i) * 140.0f);
        }
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::While:
    {
        auto n = StaticCastRef<WhileNode>(stmt);
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::While);
        PlaceNode(ctx, *node, pathKey + ":while", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        g.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->condition),
                 true);
        GraphPin pBody = g.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pDone = g.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        if (n->body)
            BuildBlockChain(ctx, *n->body, pathKey + "/body", id, pBody.Id, x + 260.0f, y);
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::ForRange:
    {
        auto n = StaticCastRef<ForRangeNode>(stmt);
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::ForRange);
        node->Metadata = n->varName;
        PlaceNode(ctx, *node, pathKey + ":for_range", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        g.AddPin(*node, "Collection", "any", ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->collection),
                 true);
        GraphPin pBody = g.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        g.AddPin(*node, n->varName, "any", ENodePinKind::Data, ENodePinDir::Output);
        GraphPin pDone = g.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        if (n->body)
            BuildBlockChain(ctx, *n->body, pathKey + "/body", id, pBody.Id, x + 260.0f, y);
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::ForCStyle:
    {
        auto n = StaticCastRef<ForCStyleNode>(stmt);
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::For);
        PlaceNode(ctx, *node, pathKey + ":for", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        g.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->condition),
                 true);
        GraphPin pBody = g.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pDone = g.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        if (n->body)
            BuildBlockChain(ctx, *n->body, pathKey + "/body", id, pBody.Id, x + 260.0f, y);
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::Break:
    {
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::Break);
        PlaceNode(ctx, *node, pathKey + ":break", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        return id;
    }
    case ASTNodeType::Return:
    {
        auto n = StaticCastRef<ReturnNode>(stmt);
        auto node = CreateRef<FlowControlGraphNode>(EFlowControlKind::Return);
        PlaceNode(ctx, *node, pathKey + ":return", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        if (n->value)
            g.AddPin(*node, "Value", "any", ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->value), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        return id;
    }
    case ASTNodeType::VarDecl:
    {
        auto n = StaticCastRef<VarDeclNode>(stmt);
        auto node = CreateRef<GraphNode>();
        node->Title = n->type + " " + n->name;
        node->SymbolName = n->name;
        node->Metadata = n->type;
        node->Role = EGraphNodeRole::VarDecl;
        node->HeaderColor = TEColor(0.17f, 0.48f, 0.48f, 1.0f);
        PlaceNode(ctx, *node, pathKey + ":var:" + n->name, x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pThen = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        g.AddPin(*node, "Name", "string", ENodePinKind::Data, ENodePinDir::Input, n->name, true);
        g.AddPin(*node, "Init", n->type, ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->init), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        outNextExecPin = pThen.Id;
        return id;
    }
    case ASTNodeType::Assign:
    {
        auto n = StaticCastRef<AssignNode>(stmt);
        auto node = CreateRef<GraphNode>();
        node->Title = "Set " + n->name;
        node->SymbolName = n->name;
        node->Metadata = n->op;
        node->Role = EGraphNodeRole::SetProperty;
        node->HeaderColor = TEColor(0.17f, 0.48f, 0.48f, 1.0f);
        PlaceNode(ctx, *node, pathKey + ":set:" + n->name, x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pThen = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        g.AddPin(*node, n->name, "any", ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->value), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        outNextExecPin = pThen.Id;
        return id;
    }
    case ASTNodeType::PropertySet:
    {
        auto n = StaticCastRef<PropertySetNode>(stmt);
        TEString target = ExprToInlineString(n->object) + "." + n->field;
        auto node = CreateRef<GraphNode>();
        node->Title = "Set " + target;
        node->SymbolName = target;
        node->Metadata = n->op;
        node->Role = EGraphNodeRole::SetProperty;
        node->HeaderColor = TEColor(0.17f, 0.48f, 0.48f, 1.0f);
        PlaceNode(ctx, *node, pathKey + ":pset:" + target, x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pThen = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        g.AddPin(*node, target, "any", ENodePinKind::Data, ENodePinDir::Input, ExprToInlineString(n->value), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        outNextExecPin = pThen.Id;
        return id;
    }
    case ASTNodeType::Call:
    {
        auto n = StaticCastRef<CallNode>(stmt);
        TEString fullName = n->callee ? (ExprToInlineString(n->callee) + "." + n->name) : n->name;
        auto node = CreateRef<GraphNode>();
        node->Title = fullName;
        node->SymbolName = fullName;
        node->IconPath = "Graph/FunctionNodeIcon";
        node->Role = EGraphNodeRole::Call;
        node->HeaderColor = TEColor(0.17f, 0.42f, 0.69f, 1.0f);

        if (!n->callee && !IsKnownFunction(fullName, ctx.LocalFunctions))
        {
            node->Role = EGraphNodeRole::Unresolved;
            node->WarningText = "Unresolved: " + fullName;
            ctx.Report->UnresolvedNodeCount++;
            ctx.Report->Warnings.Add("Unresolved function '" + fullName + "' preserved as warning node.");
        }

        PlaceNode(ctx, *node, pathKey + ":call:" + fullName, x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pThen = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        for (size_t i = 0; i < n->args.Num(); ++i)
        {
            g.AddPin(*node, "arg" + TEString::FromInt(static_cast<int32>(i)), "any", ENodePinKind::Data,
                     ENodePinDir::Input, ExprToInlineString(n->args[i]), true);
        }
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        outNextExecPin = pThen.Id;
        return id;
    }
    default:
        return prevNodeId;
    }
}

static uint64 BuildBlockChain(BuildCtx &ctx, const BlockNode &block, const TEString &pathPrefix, uint64 prevNodeId,
                              uint64 prevExecPinId, float startX, float startY)
{
    uint64 curNode = prevNodeId;
    uint64 curPin = prevExecPinId;
    float x = startX;
    for (size_t i = 0; i < block.statements.Num(); ++i)
    {
        uint64 nextPin = 0;
        TEString key = pathPrefix + "/s" + TEString::FromInt(static_cast<int32>(i));
        curNode = BuildStmtNode(ctx, block.statements[i], key, curNode, curPin, x, startY, nextPin);
        curPin = nextPin;
        x += 260.0f;
        if (curPin == 0)
            break;
    }
    return curNode;
}

static TEString ResolveDataPinExpr(const UINodeGraph &graph, uint64 nodeId, const GraphPin &pin,
                                   TESet<uint64> &visiting)
{
    const GraphLink *inLink = graph.GetIncomingLink(nodeId, pin.Id);
    if (!inLink)
        return pin.InlineDefaultValue;
    if (visiting.Contains(inLink->FromNodeId))
        return pin.InlineDefaultValue;

    const GraphNode *src = graph.FindNode(inLink->FromNodeId);
    if (!src)
        return pin.InlineDefaultValue;

    visiting.Add(src->Id);
    TEString res;
    if (src->Kind == EGraphNodeKind::Operator)
    {
        auto *op = static_cast<const OperatorGraphNode *>(src);
        if (op->IsUnary && src->Inputs.Num() >= 1)
            res = op->Operator + ResolveDataPinExpr(graph, src->Id, src->Inputs[0], visiting);
        else if (src->Inputs.Num() >= 2)
            res = "(" + ResolveDataPinExpr(graph, src->Id, src->Inputs[0], visiting) + " " + op->Operator + " " +
                  ResolveDataPinExpr(graph, src->Id, src->Inputs[1], visiting) + ")";
        else
            res = op->Operator;
    }
    else if (src->Role == EGraphNodeRole::GetProperty)
    {
        res = src->SymbolName;
    }
    else if (src->Role == EGraphNodeRole::Literal && !src->Inputs.IsEmpty())
    {
        res = ResolveDataPinExpr(graph, src->Id, src->Inputs[0], visiting);
    }
    else
    {
        res = src->SymbolName;
    }
    visiting.Remove(src->Id);
    return res;
}

static void EmitIndent(TEString &out, int32 indent)
{
    for (int32 i = 0; i < indent; ++i)
        out += "    ";
}

static void EmitExecChain(const UINodeGraph &graph, uint64 startNodeId, int32 indent, TESet<uint64> &execVisited,
                          TESet<uint64> &globalReachable, GraphBuildReport &report, TEString &out)
{
    uint64 curId = startNodeId;
    int32 safety = 0;
    while (curId != 0 && safety < 256)
    {
        ++safety;
        if (execVisited.Contains(curId))
        {
            report.HadCycle = true;
            report.Warnings.Add("Cycle detected in execution flow; stopped emitting repeated node.");
            break;
        }
        const GraphNode *n = graph.FindNode(curId);
        if (!n)
            break;
        execVisited.Add(curId);
        globalReachable.Add(curId);

        auto ResolveArg = [&](const TEString &pinName, const TEString &fallback = "") -> TEString
        {
            const GraphPin *p = n->FindPinByName(pinName, ENodePinDir::Input);
            if (!p)
                return fallback;
            TESet<uint64> dataVis;
            return ResolveDataPinExpr(graph, n->Id, *p, dataVis);
        };

        auto FollowPin = [&](const TEString &pinName) -> uint64
        {
            const GraphPin *p = n->FindPinByName(pinName, ENodePinDir::Output);
            if (!p)
                return 0;
            auto outs = graph.GetOutgoingLinks(n->Id, p->Id);
            return outs.IsEmpty() ? 0 : outs[0].ToNodeId;
        };

        if (n->Kind == EGraphNodeKind::FlowControl)
        {
            auto *fc = static_cast<const FlowControlGraphNode *>(n);
            if (fc->FlowKind == EFlowControlKind::Branch)
            {
                TEString cond = ResolveArg("Condition", "true");
                EmitIndent(out, indent);
                out += "if (" + cond + ")\n";
                EmitIndent(out, indent);
                out += "{\n";
                if (uint64 tId = FollowPin("True"))
                    EmitExecChain(graph, tId, indent + 1, execVisited, globalReachable, report, out);
                EmitIndent(out, indent);
                out += "}\n";
                if (uint64 fId = FollowPin("False"))
                {
                    EmitIndent(out, indent);
                    out += "else\n";
                    EmitIndent(out, indent);
                    out += "{\n";
                    EmitExecChain(graph, fId, indent + 1, execVisited, globalReachable, report, out);
                    EmitIndent(out, indent);
                    out += "}\n";
                }
                break;
            }
            if (fc->FlowKind == EFlowControlKind::Switch)
            {
                TEString val = ResolveArg("Value", "0");
                EmitIndent(out, indent);
                out += "switch (" + val + ")\n";
                EmitIndent(out, indent);
                out += "{\n";
                for (size_t i = 0; i < fc->Outputs.Num(); ++i)
                {
                    const auto &op = fc->Outputs[i];
                    if (op.Kind != ENodePinKind::Exec)
                        continue;
                    auto outs = graph.GetOutgoingLinks(fc->Id, op.Id);
                    if (op.Name == "Default")
                    {
                        EmitIndent(out, indent + 1);
                        out += "default:\n";
                    }
                    else
                    {
                        TEString caseVal = op.Name.StartsWith("Case ") ? op.Name.Mid(5) : op.Name;
                        EmitIndent(out, indent + 1);
                        out += "case " + caseVal + ":\n";
                    }
                    if (!outs.IsEmpty())
                        EmitExecChain(graph, outs[0].ToNodeId, indent + 2, execVisited, globalReachable, report, out);
                }
                EmitIndent(out, indent);
                out += "}\n";
                break;
            }
            if (fc->FlowKind == EFlowControlKind::Parallel)
            {
                EmitIndent(out, indent);
                out += "parallel\n";
                EmitIndent(out, indent);
                out += "{\n";
                for (size_t i = 0; i < fc->Outputs.Num(); ++i)
                {
                    const auto &op = fc->Outputs[i];
                    if (op.Kind != ENodePinKind::Exec || op.Name == "Completed")
                        continue;
                    EmitIndent(out, indent + 1);
                    out += "branch\n";
                    EmitIndent(out, indent + 1);
                    out += "{\n";
                    auto outs = graph.GetOutgoingLinks(fc->Id, op.Id);
                    if (!outs.IsEmpty())
                        EmitExecChain(graph, outs[0].ToNodeId, indent + 2, execVisited, globalReachable, report, out);
                    EmitIndent(out, indent + 1);
                    out += "}\n";
                }
                EmitIndent(out, indent);
                out += "}\n";
                curId = FollowPin("Completed");
                continue;
            }
            if (fc->FlowKind == EFlowControlKind::Sequence)
            {
                for (size_t i = 0; i < fc->Outputs.Num(); ++i)
                {
                    const auto &op = fc->Outputs[i];
                    if (op.Kind != ENodePinKind::Exec)
                        continue;
                    auto outs = graph.GetOutgoingLinks(fc->Id, op.Id);
                    if (!outs.IsEmpty())
                        EmitExecChain(graph, outs[0].ToNodeId, indent, execVisited, globalReachable, report, out);
                }
                break;
            }
            if (fc->FlowKind == EFlowControlKind::While)
            {
                TEString cond = ResolveArg("Condition", "true");
                EmitIndent(out, indent);
                out += "while (" + cond + ")\n";
                EmitIndent(out, indent);
                out += "{\n";
                if (uint64 bId = FollowPin("Loop Body"))
                    EmitExecChain(graph, bId, indent + 1, execVisited, globalReachable, report, out);
                EmitIndent(out, indent);
                out += "}\n";
                curId = FollowPin("Completed");
                continue;
            }
            if (fc->FlowKind == EFlowControlKind::ForRange)
            {
                TEString varName = fc->Metadata.IsEmpty() ? "item" : fc->Metadata;
                TEString col = ResolveArg("Collection", "items");
                EmitIndent(out, indent);
                out += "for (var " + varName + " : " + col + ")\n";
                EmitIndent(out, indent);
                out += "{\n";
                if (uint64 bId = FollowPin("Loop Body"))
                    EmitExecChain(graph, bId, indent + 1, execVisited, globalReachable, report, out);
                EmitIndent(out, indent);
                out += "}\n";
                curId = FollowPin("Completed");
                continue;
            }
            if (fc->FlowKind == EFlowControlKind::Break)
            {
                EmitIndent(out, indent);
                out += "break;\n";
                break;
            }
            if (fc->FlowKind == EFlowControlKind::Return)
            {
                TEString val = ResolveArg("Value", "");
                EmitIndent(out, indent);
                out += val.IsEmpty() ? "return;\n" : ("return " + val + ";\n");
                break;
            }
        }
        else if (n->Role == EGraphNodeRole::VarDecl)
        {
            TEString vType = n->Metadata.IsEmpty() ? "var" : n->Metadata;
            TEString vName = ResolveArg("Name", n->SymbolName);
            TEString vInit = ResolveArg("Init", "");
            EmitIndent(out, indent);
            out += vType + " " + vName + (vInit.IsEmpty() ? "" : (" = " + vInit)) + ";\n";
            curId = FollowPin("Then");
            continue;
        }
        else if (n->Role == EGraphNodeRole::SetProperty)
        {
            TEString op = n->Metadata.IsEmpty() ? "=" : n->Metadata;
            TEString val = ResolveArg(n->SymbolName, "0");
            EmitIndent(out, indent);
            out += n->SymbolName + " " + op + " " + val + ";\n";
            curId = FollowPin("Then");
            continue;
        }
        else if (n->Role == EGraphNodeRole::Call || n->Role == EGraphNodeRole::Unresolved)
        {
            TEString args;
            int32 argIdx = 0;
            for (size_t i = 0; i < n->Inputs.Num(); ++i)
            {
                if (n->Inputs[i].Kind != ENodePinKind::Data)
                    continue;
                if (argIdx > 0)
                    args += ", ";
                TESet<uint64> dataVis;
                args += ResolveDataPinExpr(graph, n->Id, n->Inputs[i], dataVis);
                ++argIdx;
            }
            EmitIndent(out, indent);
            out += n->SymbolName + "(" + args + ");\n";
            curId = FollowPin("Then");
            continue;
        }
        break;
    }
}
} // namespace

// ── GraphLayoutData ─────────────────────────────────────────────────────────

GraphLayoutData GraphLayoutData::Parse(const TEString &rawSection)
{
    GraphLayoutData data;
    if (rawSection.IsEmpty())
        return data;

    TEArray<TEString> lines = rawSection.Split("\n");
    for (size_t i = 0; i < lines.Num(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.IsEmpty())
            continue;

        if (line.StartsWith("Node: "))
        {
            TEArray<TEString> parts = line.Mid(6).Split(" ");
            if (parts.Num() < 3)
                continue;
            float x = 0.0f, y = 0.0f;
            if (!ParseFloatSafe(parts[1], x) || !ParseFloatSafe(parts[2], y))
                continue;
            data.NodePositions[parts[0]] = TEVector2(x, y);
        }
        else if (line.StartsWith("Note: "))
        {
            TEArray<TEString> parts = line.Mid(6).Split(" ");
            if (parts.Num() < 5)
                continue;
            float x = 0.0f, y = 0.0f, w = 260.0f, h = 120.0f;
            if (!ParseFloatSafe(parts[1], x) || !ParseFloatSafe(parts[2], y) || !ParseFloatSafe(parts[3], w) ||
                !ParseFloatSafe(parts[4], h))
                continue;
            GraphNoteLayout note;
            note.Key = parts[0];
            note.Position = TEVector2(x, y);
            note.Size = TEVector2(w < 120.0f ? 120.0f : w, h < 64.0f ? 64.0f : h);
            TEString text;
            for (size_t p = 5; p < parts.Num(); ++p)
            {
                if (p > 5)
                    text += " ";
                text += parts[p];
            }
            note.Text = UnescapeNoteText(text);
            data.Notes.Add(note);
        }
    }
    return data;
}

TEString GraphLayoutData::Serialize() const
{
    TEString out;
    NodePositions.ForEach(
        [&](const TEString &key, const TEVector2 &pos)
        {
            if (key.IsEmpty())
                return;
            out += "Node: " + key + " " + TEString::FromFloat(pos.x, 1) + " " + TEString::FromFloat(pos.y, 1) + "\n";
        });
    for (size_t i = 0; i < Notes.Num(); ++i)
    {
        const auto &n = Notes[i];
        out += "Note: " + n.Key + " " + TEString::FromFloat(n.Position.x, 1) + " " +
               TEString::FromFloat(n.Position.y, 1) + " " + TEString::FromFloat(n.Size.x, 1) + " " +
               TEString::FromFloat(n.Size.y, 1) + " " + EscapeNoteText(n.Text) + "\n";
    }
    return out;
}

// ── TScriptGraphModel ───────────────────────────────────────────────────────

GraphBuildReport TScriptGraphModel::BuildFromProgram(const TScriptProgram &program, const GraphLayoutData &layout,
                                                     UINodeGraph &outGraph, const TEString &sourceHint)
{
    (void)sourceHint;
    outGraph.Clear();
    outGraph.ClearUndoHistory();

    GraphBuildReport report;
    BuildCtx ctx;
    ctx.Graph = &outGraph;
    ctx.Layout = &layout;
    ctx.Report = &report;

    // Collect local function names first so local calls aren't flagged unresolved
    for (const auto &stmt : program.topLevel)
    {
        if (stmt && stmt->type == ASTNodeType::EventFunc)
            ctx.LocalFunctions.Add(StaticCastRef<EventFuncNode>(stmt)->eventName);
    }
    for (const auto &cls : program.classes)
    {
        if (!cls)
            continue;
        for (const auto &m : cls->members)
            if (m && m->type == ASTNodeType::EventFunc)
                ctx.LocalFunctions.Add(StaticCastRef<EventFuncNode>(m)->eventName);
    }

    auto EmitEventNode = [&](const TERef<EventFuncNode> &evt, float y)
    {
        if (!evt)
            return;
        auto node = CreateRef<GraphNode>();
        node->Title = evt->eventName;
        node->SymbolName = evt->eventName;
        node->IconPath = "Graph/EventNodeIcon";
        node->Role = EGraphNodeRole::Event;
        node->HeaderColor = TEColor(0.62f, 0.16f, 0.17f, 1.0f);
        PlaceNode(ctx, *node, "event:" + evt->eventName, 40.0f, y);
        GraphPin pExec = outGraph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        for (size_t i = 0; i < evt->params.Num(); ++i)
        {
            const auto &pm = evt->params[i];
            TEString t = pm.type.IsEmpty() ? "var" : pm.type;
            outGraph.AddPin(*node, pm.name, t, ENodePinKind::Data, ENodePinDir::Output);
            node->Metadata += (i > 0 ? ", " : "") + t + " " + pm.name;
        }
        uint64 evtId = outGraph.AddNode(node);
        if (evt->body)
            BuildBlockChain(ctx, *evt->body, "event:" + evt->eventName, evtId, pExec.Id, 300.0f, y);
    };

    float rowY = 40.0f;
    for (const auto &cls : program.classes)
    {
        if (!cls)
            continue;
        for (const auto &m : cls->members)
        {
            if (m && m->type == ASTNodeType::EventFunc)
            {
                EmitEventNode(StaticCastRef<EventFuncNode>(m), rowY);
                rowY += 200.0f;
            }
        }
    }
    for (const auto &stmt : program.topLevel)
    {
        if (stmt && stmt->type == ASTNodeType::EventFunc)
        {
            EmitEventNode(StaticCastRef<EventFuncNode>(stmt), rowY);
            rowY += 200.0f;
        }
    }

    // Restore Custom Notes strictly from ---GRAPH_LAYOUT---
    for (size_t i = 0; i < layout.Notes.Num(); ++i)
    {
        const auto &nl = layout.Notes[i];
        auto note = CreateRef<NoteGraphNode>(nl.Text);
        note->LayoutKey = MakeUniqueLayoutKey(nl.Key.IsEmpty() ? "note:restored" : nl.Key, ctx.UsedKeys);
        note->Position = nl.Position;
        note->Size = nl.Size;
        outGraph.AddNode(note);
    }

    outGraph.PruneDanglingLinks();
    return report;
}

GraphBuildReport TScriptGraphModel::EmitTScript(const UINodeGraph &graph, GraphLayoutData &outLayout,
                                                TEString &outSource)
{
    GraphBuildReport report;
    outSource = "";
    outLayout.Clear();

    TESet<uint64> reachable;
    const auto &nodes = graph.GetNodes();

    // Save positions & note boxes cleanly into GraphLayoutData (never into TScript)
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        const auto &n = nodes[i];
        if (!n)
            continue;
        if (n->IsCommentNote())
        {
            auto *note = static_cast<const NoteGraphNode *>(n.get());
            GraphNoteLayout nl;
            nl.Key = n->LayoutKey.IsEmpty() ? ("note:" + TEString::FromUInt64(n->Id)) : n->LayoutKey;
            nl.Position = n->Position;
            nl.Size = n->Size;
            nl.Text = note->NoteText;
            outLayout.Notes.Add(nl);
            reachable.Add(n->Id);
        }
        else if (!n->LayoutKey.IsEmpty())
        {
            outLayout.NodePositions[n->LayoutKey] = n->Position;
        }
    }

    bool firstEvt = true;
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        const auto &n = nodes[i];
        if (!n || n->Role != EGraphNodeRole::Event)
            continue;
        reachable.Add(n->Id);
        if (!firstEvt)
            outSource += "\n";
        firstEvt = false;

        outSource += n->SymbolName + "(" + n->Metadata + ")\n{\n";
        const GraphPin *pExec = n->FindPinByName("Exec", ENodePinDir::Output);
        if (pExec)
        {
            auto outs = graph.GetOutgoingLinks(n->Id, pExec->Id);
            if (!outs.IsEmpty())
            {
                TESet<uint64> execVisited;
                execVisited.Add(n->Id);
                EmitExecChain(graph, outs[0].ToNodeId, 1, execVisited, reachable, report, outSource);
            }
        }
        outSource += "}\n";
    }

    // Detect orphan disconnected nodes (warn instead of silently dropping)
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        const auto &n = nodes[i];
        if (!n || n->IsCommentNote() || n->Kind == EGraphNodeKind::Operator || n->Role == EGraphNodeRole::GetProperty ||
            n->Role == EGraphNodeRole::Literal)
            continue;
        if (!reachable.Contains(n->Id))
        {
            report.OrphanNodeCount++;
            report.Warnings.Add("Disconnected orphan node '" + n->Title + "' is not reachable from any Event.");
        }
    }

    return report;
}
