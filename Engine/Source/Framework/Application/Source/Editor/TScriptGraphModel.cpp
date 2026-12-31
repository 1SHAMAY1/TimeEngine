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

static TESet<TEString> &GetRegisteredKnownFunctions()
{
    static TESet<TEString> s_KnownFunctions;
    return s_KnownFunctions;
}

static bool IsKnownFunction(const TEString &name, const TESet<TEString> &localFns)
{
    if (name.IsEmpty() || localFns.Contains(name))
        return true;
    if (GetRegisteredKnownFunctions().Contains(name))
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
            return "\"" + lit->value.AsStringRef() + "\"";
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

struct BuildCtx
{
    UINodeGraph *Graph = nullptr;
    const GraphLayoutData *Layout = nullptr;
    TESet<TEString> UsedKeys;
    TESet<TEString> LocalFunctions;
    TESet<TEString> LatentFunctions;
    TEMap<TEString, TEString> VarTypes;
    TEMap<TEString, TEPair<uint64, uint64>> EventParamPins; // paramName -> (eventNodeId, outputPinId)
    bool InsideFunction = false;
    bool CurrentFunctionPure = false;
    TEString CurrentFunctionReturnType;
    GraphBuildReport *Report = nullptr;
};

static bool IsDirectLatentCallName(const TEString &fullName)
{
    TEString low = fullName.ToLower();
    if (low == "delay" || low == "wait" || low.StartsWith("async_"))
        return true;
    if (const TEFunctionDesc *desc = TEReflectionRegistry::Get().FindFunction(fullName))
        return desc->IsAsync();
    return false;
}

static void CollectDirectLatentAndCalls(const StmtNode &stmt, bool &outDirectLatent, TESet<TEString> &outCalls);
static void CollectLatentFromExpr(const ExprNode &expr, bool &outDirectLatent, TESet<TEString> &outCalls)
{
    if (!expr)
        return;
    if (expr->type == ASTNodeType::Call)
    {
        auto c = StaticCastRef<CallNode>(expr);
        TEString fullName = c->callee ? (ExprToInlineString(c->callee) + "." + c->name) : c->name;
        outCalls.Add(fullName);
        if (IsDirectLatentCallName(fullName))
            outDirectLatent = true;
        for (size_t i = 0; i < c->args.Num(); ++i)
            CollectLatentFromExpr(c->args[i], outDirectLatent, outCalls);
    }
    else if (expr->type == ASTNodeType::BinaryOp)
    {
        auto b = StaticCastRef<BinaryOpNode>(expr);
        CollectLatentFromExpr(b->left, outDirectLatent, outCalls);
        CollectLatentFromExpr(b->right, outDirectLatent, outCalls);
    }
    else if (expr->type == ASTNodeType::UnaryOp)
    {
        CollectLatentFromExpr(StaticCastRef<UnaryOpNode>(expr)->operand, outDirectLatent, outCalls);
    }
}

static void CollectDirectLatentAndCalls(const StmtNode &stmt, bool &outDirectLatent, TESet<TEString> &outCalls)
{
    if (!stmt)
        return;
    switch (stmt->type)
    {
    case ASTNodeType::Parallel:
    {
        outDirectLatent = true;
        auto p = StaticCastRef<ParallelNode>(stmt);
        for (size_t i = 0; i < p->branches.Num(); ++i)
            if (p->branches[i])
                for (size_t s = 0; s < p->branches[i]->statements.Num(); ++s)
                    CollectDirectLatentAndCalls(p->branches[i]->statements[s], outDirectLatent, outCalls);
        break;
    }
    case ASTNodeType::If:
    {
        auto n = StaticCastRef<IfNode>(stmt);
        CollectLatentFromExpr(n->condition, outDirectLatent, outCalls);
        if (n->thenBlock)
            for (size_t s = 0; s < n->thenBlock->statements.Num(); ++s)
                CollectDirectLatentAndCalls(n->thenBlock->statements[s], outDirectLatent, outCalls);
        if (n->elseBlock)
            for (size_t s = 0; s < n->elseBlock->statements.Num(); ++s)
                CollectDirectLatentAndCalls(n->elseBlock->statements[s], outDirectLatent, outCalls);
        break;
    }
    case ASTNodeType::Switch:
    {
        auto n = StaticCastRef<SwitchNode>(stmt);
        CollectLatentFromExpr(n->expr, outDirectLatent, outCalls);
        for (size_t i = 0; i < n->cases.Num(); ++i)
            if (n->cases[i].body)
                for (size_t s = 0; s < n->cases[i].body->statements.Num(); ++s)
                    CollectDirectLatentAndCalls(n->cases[i].body->statements[s], outDirectLatent, outCalls);
        break;
    }
    case ASTNodeType::While:
    {
        auto n = StaticCastRef<WhileNode>(stmt);
        CollectLatentFromExpr(n->condition, outDirectLatent, outCalls);
        if (n->body)
            for (size_t s = 0; s < n->body->statements.Num(); ++s)
                CollectDirectLatentAndCalls(n->body->statements[s], outDirectLatent, outCalls);
        break;
    }
    case ASTNodeType::ForCStyle:
    {
        auto n = StaticCastRef<ForCStyleNode>(stmt);
        CollectLatentFromExpr(n->condition, outDirectLatent, outCalls);
        if (n->body)
            for (size_t s = 0; s < n->body->statements.Num(); ++s)
                CollectDirectLatentAndCalls(n->body->statements[s], outDirectLatent, outCalls);
        break;
    }
    case ASTNodeType::ForRange:
    {
        auto n = StaticCastRef<ForRangeNode>(stmt);
        CollectLatentFromExpr(n->collection, outDirectLatent, outCalls);
        if (n->body)
            for (size_t s = 0; s < n->body->statements.Num(); ++s)
                CollectDirectLatentAndCalls(n->body->statements[s], outDirectLatent, outCalls);
        break;
    }
    case ASTNodeType::Assign:
        CollectLatentFromExpr(StaticCastRef<AssignNode>(stmt)->value, outDirectLatent, outCalls);
        break;
    case ASTNodeType::PropertySet:
        CollectLatentFromExpr(StaticCastRef<PropertySetNode>(stmt)->value, outDirectLatent, outCalls);
        break;
    case ASTNodeType::VarDecl:
        CollectLatentFromExpr(StaticCastRef<VarDeclNode>(stmt)->init, outDirectLatent, outCalls);
        break;
    case ASTNodeType::Return:
        CollectLatentFromExpr(StaticCastRef<ReturnNode>(stmt)->value, outDirectLatent, outCalls);
        break;
    case ASTNodeType::Call:
    {
        auto c = StaticCastRef<CallNode>(stmt);
        TEString fullName = c->callee ? (ExprToInlineString(c->callee) + "." + c->name) : c->name;
        outCalls.Add(fullName);
        if (IsDirectLatentCallName(fullName))
            outDirectLatent = true;
        for (size_t i = 0; i < c->args.Num(); ++i)
            CollectLatentFromExpr(c->args[i], outDirectLatent, outCalls);
        break;
    }
    default:
        break;
    }
}

static bool IsEventFuncName(const TEString &name) { return name.StartsWith("on_"); }

static bool IsComparisonOp(const TEString &op)
{
    return op == ">" || op == "<" || op == ">=" || op == "<=" || op == "==" || op == "!=";
}

static bool IsLogicalOp(const TEString &op)
{
    return op == "&&" || op == "||" || op == "and" || op == "or" || op == "!" || op == "not";
}

static TEString InferExprType(const ExprNode &expr, const BuildCtx &ctx)
{
    if (!expr)
        return "any";
    switch (expr->type)
    {
    case ASTNodeType::Literal:
    {
        auto lit = StaticCastRef<LiteralNode>(expr);
        if (lit->value.IsBool())
            return "bool";
        if (lit->value.IsString())
            return "string";
        if (lit->value.IsVec2())
            return "vec2";
        if (lit->value.IsNumber())
        {
            double d = lit->value.numberVal;
            return (Abs(d - static_cast<double>(static_cast<int64>(d))) < 1e-6) ? "int" : "float";
        }
        return "any";
    }
    case ASTNodeType::Variable:
    {
        auto v = StaticCastRef<VariableNode>(expr);
        if (const TEString *t = ctx.VarTypes.Find(v->name))
            return *t;
        return "float";
    }
    case ASTNodeType::BinaryOp:
    {
        auto b = StaticCastRef<BinaryOpNode>(expr);
        if (IsComparisonOp(b->op) || IsLogicalOp(b->op))
            return "bool";
        TEString lt = InferExprType(b->left, ctx);
        if (lt != "any")
            return lt;
        return InferExprType(b->right, ctx);
    }
    case ASTNodeType::UnaryOp:
    {
        auto u = StaticCastRef<UnaryOpNode>(expr);
        if (IsLogicalOp(u->op))
            return "bool";
        return InferExprType(u->operand, ctx);
    }
    default:
        return "any";
    }
}

static bool ShouldSpawnDataNode(const ExprNode &expr)
{
    if (!expr)
        return false;
    return expr->type == ASTNodeType::BinaryOp || expr->type == ASTNodeType::UnaryOp ||
           expr->type == ASTNodeType::Variable || expr->type == ASTNodeType::PropertyAccess;
}

static uint64 BuildDataExpr(BuildCtx &ctx, const ExprNode &expr, float x, float y, uint64 &outPinId)
{
    outPinId = 0;
    if (!expr)
        return 0;

    UINodeGraph &graph = *ctx.Graph;
    const GraphLayoutData &layout = *ctx.Layout;

    // Event parameter (e.g. 'dt' in on_update(float dt)): wire directly from Event node output pin!
    if (expr->type == ASTNodeType::Variable)
    {
        auto v = StaticCastRef<VariableNode>(expr);
        if (const auto *paramPin = ctx.EventParamPins.Find(v->name))
        {
            outPinId = paramPin->Value;
            return paramPin->Key;
        }

        // Declared variable / property: spawn a clean pure Get <Var> node
        auto getNode = CreateRef<GraphNode>();
        getNode->Title = "Get " + v->name;
        getNode->SymbolName = v->name;
        getNode->Role = EGraphNodeRole::GetProperty;
        getNode->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::GetProperty);
        getNode->LayoutKey = MakeUniqueLayoutKey("get:" + v->name, ctx.UsedKeys);
        if (const TEVector2 *saved = layout.NodePositions.Find(getNode->LayoutKey))
            getNode->Position = *saved;
        else
            getNode->Position = TEVector2(x, y);

        TEString varType = InferExprType(expr, ctx);
        GraphPin pOut = graph.AddPin(*getNode, v->name, varType, ENodePinKind::Data, ENodePinDir::Output);
        uint64 id = graph.AddNode(getNode);
        outPinId = pOut.Id;
        return id;
    }

    if (expr->type == ASTNodeType::PropertyAccess)
    {
        auto pa = StaticCastRef<PropertyAccessNode>(expr);
        TEString fullProp = ExprToInlineString(pa->object) + "." + pa->field;
        auto getNode = CreateRef<GraphNode>();
        getNode->Title = "Get " + fullProp;
        getNode->SymbolName = fullProp;
        getNode->Role = EGraphNodeRole::GetProperty;
        getNode->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::GetProperty);
        getNode->LayoutKey = MakeUniqueLayoutKey("get:" + fullProp, ctx.UsedKeys);
        if (const TEVector2 *saved = layout.NodePositions.Find(getNode->LayoutKey))
            getNode->Position = *saved;
        else
            getNode->Position = TEVector2(x, y);

        GraphPin pOut = graph.AddPin(*getNode, pa->field, "any", ENodePinKind::Data, ENodePinDir::Output);
        uint64 id = graph.AddNode(getNode);
        outPinId = pOut.Id;
        return id;
    }

    if (expr->type == ASTNodeType::BinaryOp)
    {
        auto b = StaticCastRef<BinaryOpNode>(expr);
        auto opNode = GraphNode::MakeOperator(b->op, false);
        opNode->LayoutKey = MakeUniqueLayoutKey("op:" + b->op, ctx.UsedKeys);
        if (auto *saved = layout.NodePositions.Find(opNode->LayoutKey))
            opNode->Position = *saved;
        else
            opNode->Position = TEVector2(x, y);

        TEString typeA = IsLogicalOp(b->op) ? "bool" : InferExprType(b->left, ctx);
        TEString typeB = IsLogicalOp(b->op) ? "bool" : InferExprType(b->right, ctx);
        if (typeA == "any" && typeB != "any")
            typeA = typeB;
        if (typeB == "any" && typeA != "any")
            typeB = typeA;
        TEString outType = (IsComparisonOp(b->op) || IsLogicalOp(b->op)) ? "bool" : typeA;

        GraphPin pA = graph.AddPin(*opNode, "A", typeA, ENodePinKind::Data, ENodePinDir::Input,
                                   ExprToInlineString(b->left), true);
        GraphPin pB = graph.AddPin(*opNode, "B", typeB, ENodePinKind::Data, ENodePinDir::Input,
                                   ExprToInlineString(b->right), true);
        GraphPin pOut = graph.AddPin(*opNode, "Result", outType, ENodePinKind::Data, ENodePinDir::Output);
        uint64 id = graph.AddNode(opNode);
        outPinId = pOut.Id;

        if (ShouldSpawnDataNode(b->left))
        {
            uint64 srcPin = 0;
            uint64 srcNode = BuildDataExpr(ctx, b->left, x - 180.0f, y - 36.0f, srcPin);
            if (srcNode != 0 && srcPin != 0)
                graph.AddLink(srcNode, srcPin, id, pA.Id);
        }
        if (ShouldSpawnDataNode(b->right))
        {
            uint64 srcPin = 0;
            uint64 srcNode = BuildDataExpr(ctx, b->right, x - 180.0f, y + 36.0f, srcPin);
            if (srcNode != 0 && srcPin != 0)
                graph.AddLink(srcNode, srcPin, id, pB.Id);
        }
        return id;
    }

    if (expr->type == ASTNodeType::UnaryOp)
    {
        auto u = StaticCastRef<UnaryOpNode>(expr);
        auto opNode = GraphNode::MakeOperator(u->op, true);
        opNode->LayoutKey = MakeUniqueLayoutKey("op:" + u->op, ctx.UsedKeys);
        if (auto *saved = layout.NodePositions.Find(opNode->LayoutKey))
            opNode->Position = *saved;
        else
            opNode->Position = TEVector2(x, y);

        TEString inType = IsLogicalOp(u->op) ? "bool" : InferExprType(u->operand, ctx);
        TEString outType = IsLogicalOp(u->op) ? "bool" : inType;

        GraphPin pIn = graph.AddPin(*opNode, "In", inType, ENodePinKind::Data, ENodePinDir::Input,
                                    ExprToInlineString(u->operand), true);
        GraphPin pOut = graph.AddPin(*opNode, "Result", outType, ENodePinKind::Data, ENodePinDir::Output);
        uint64 id = graph.AddNode(opNode);
        outPinId = pOut.Id;

        if (ShouldSpawnDataNode(u->operand))
        {
            uint64 srcPin = 0;
            uint64 srcNode = BuildDataExpr(ctx, u->operand, x - 160.0f, y, srcPin);
            if (srcNode != 0 && srcPin != 0)
                graph.AddLink(srcNode, srcPin, id, pIn.Id);
        }
        return id;
    }

    return 0;
}

static void WireDataExprIfComplex(BuildCtx &ctx, const ExprNode &expr, uint64 dstNodeId, uint64 dstPinId, float x,
                                  float y)
{
    if (!ShouldSpawnDataNode(expr))
        return;
    uint64 srcPin = 0;
    uint64 srcId = BuildDataExpr(ctx, expr, x, y, srcPin);
    if (srcId != 0 && srcPin != 0)
        ctx.Graph->AddLink(srcId, srcPin, dstNodeId, dstPinId);
}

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
        auto node = GraphNode::MakeFlowControl(EFlowControlKind::Branch);
        PlaceNode(ctx, *node, pathKey + ":if", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pCond = g.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input,
                                  ExprToInlineString(n->condition), true);
        GraphPin pTrue = g.AddPin(*node, "True", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pFalse = g.AddPin(*node, "False", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pDone = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);

        WireDataExprIfComplex(ctx, n->condition, id, pCond.Id, x - 180.0f, y + 60.0f);
        if (n->thenBlock)
            BuildBlockChain(ctx, *n->thenBlock, pathKey + "/then", id, pTrue.Id, x + 260.0f, y);
        if (n->elseBlock)
            BuildBlockChain(ctx, *n->elseBlock, pathKey + "/else", id, pFalse.Id, x + 260.0f, y + 160.0f);
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::Switch:
    {
        auto n = StaticCastRef<SwitchNode>(stmt);
        auto node = GraphNode::MakeFlowControl(EFlowControlKind::Switch);
        PlaceNode(ctx, *node, pathKey + ":switch", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pVal =
            g.AddPin(*node, "Value", InferExprType(n->expr, ctx), ENodePinKind::Data, ENodePinDir::Input,
                     ExprToInlineString(n->expr), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        WireDataExprIfComplex(ctx, n->expr, id, pVal.Id, x - 180.0f, y + 60.0f);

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
        GraphPin pDone = g.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::Parallel:
    {
        auto n = StaticCastRef<ParallelNode>(stmt);
        auto node = GraphNode::MakeFlowControl(EFlowControlKind::Parallel);
        node->IsLatent = true;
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
        auto node = GraphNode::MakeFlowControl(EFlowControlKind::While);
        PlaceNode(ctx, *node, pathKey + ":while", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pCond = g.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input,
                                  ExprToInlineString(n->condition), true);
        GraphPin pBody = g.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pDone = g.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        WireDataExprIfComplex(ctx, n->condition, id, pCond.Id, x - 180.0f, y + 60.0f);
        if (n->body)
            BuildBlockChain(ctx, *n->body, pathKey + "/body", id, pBody.Id, x + 260.0f, y);
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::ForRange:
    {
        auto n = StaticCastRef<ForRangeNode>(stmt);
        auto node = GraphNode::MakeFlowControl(EFlowControlKind::ForRange);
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
        auto node = GraphNode::MakeFlowControl(EFlowControlKind::For);
        PlaceNode(ctx, *node, pathKey + ":for", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pCond = g.AddPin(*node, "Condition", "bool", ENodePinKind::Data, ENodePinDir::Input,
                                  ExprToInlineString(n->condition), true);
        GraphPin pBody = g.AddPin(*node, "Loop Body", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pDone = g.AddPin(*node, "Completed", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        WireDataExprIfComplex(ctx, n->condition, id, pCond.Id, x - 180.0f, y + 60.0f);
        if (n->body)
            BuildBlockChain(ctx, *n->body, pathKey + "/body", id, pBody.Id, x + 260.0f, y);
        outNextExecPin = pDone.Id;
        return id;
    }
    case ASTNodeType::Break:
    {
        auto node = GraphNode::MakeFlowControl(EFlowControlKind::Break);
        PlaceNode(ctx, *node, pathKey + ":break", x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        return id;
    }
    case ASTNodeType::Return:
    {
        auto n = StaticCastRef<ReturnNode>(stmt);
        TERef<GraphNode> node;
        if (ctx.InsideFunction)
        {
            node = CreateRef<GraphNode>();
            node->Role = EGraphNodeRole::FunctionReturn;
            node->SymbolName = "return";
            node->Title = "Return";
            node->ReturnType = ctx.CurrentFunctionReturnType;
            node->IsPureFunction = ctx.CurrentFunctionPure;
            node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::FunctionReturn);
        }
        else
        {
            node = GraphNode::MakeFlowControl(EFlowControlKind::Return);
        }
        PlaceNode(ctx, *node, pathKey + ":return", x, y);
        uint64 pExecInId = 0;
        if (!ctx.CurrentFunctionPure)
            pExecInId = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input).Id;
        uint64 pValId = 0;
        if (n->value)
        {
            TEString retName = ctx.InsideFunction ? "ReturnValue" : "Value";
            TEString retType = (!ctx.CurrentFunctionReturnType.IsEmpty() && ctx.CurrentFunctionReturnType != "void")
                                   ? ctx.CurrentFunctionReturnType
                                   : InferExprType(n->value, ctx);
            pValId = g.AddPin(*node, retName, retType, ENodePinKind::Data, ENodePinDir::Input,
                              ExprToInlineString(n->value), true)
                         .Id;
        }
        uint64 id = g.AddNode(node);
        if (pExecInId != 0)
            LinkPrev(id, pExecInId);
        if (n->value && pValId != 0)
            WireDataExprIfComplex(ctx, n->value, id, pValId, x - 180.0f, y + 50.0f);
        return id;
    }
    case ASTNodeType::VarDecl:
    {
        auto n = StaticCastRef<VarDeclNode>(stmt);
        ctx.VarTypes[n->name] = n->type;
        auto node = CreateRef<GraphNode>();
        node->Title = n->type + " " + n->name;
        node->SymbolName = n->name;
        node->Metadata = n->type;
        node->Role = EGraphNodeRole::VarDecl;
        node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::SetProperty);
        PlaceNode(ctx, *node, pathKey + ":var:" + n->name, x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pThen = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        g.AddPin(*node, "Name", "string", ENodePinKind::Data, ENodePinDir::Input, n->name, true);
        GraphPin pInit = g.AddPin(*node, "Init", n->type, ENodePinKind::Data, ENodePinDir::Input,
                                  ExprToInlineString(n->init), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        WireDataExprIfComplex(ctx, n->init, id, pInit.Id, x - 180.0f, y + 60.0f);
        outNextExecPin = pThen.Id;
        return id;
    }
    case ASTNodeType::Assign:
    {
        auto n = StaticCastRef<AssignNode>(stmt);
        TEString valType = "any";
        if (const TEString *vt = ctx.VarTypes.Find(n->name))
            valType = *vt;
        else
            valType = InferExprType(n->value, ctx);

        auto node = CreateRef<GraphNode>();
        node->Title = "Set " + n->name;
        node->SymbolName = n->name;
        node->Metadata = n->op;
        node->Role = EGraphNodeRole::SetProperty;
        node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::SetProperty);
        PlaceNode(ctx, *node, pathKey + ":set:" + n->name, x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pThen = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pVal = g.AddPin(*node, n->name, valType, ENodePinKind::Data, ENodePinDir::Input,
                                 ExprToInlineString(n->value), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        WireDataExprIfComplex(ctx, n->value, id, pVal.Id, x - 180.0f, y + 60.0f);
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
        node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::SetProperty);
        PlaceNode(ctx, *node, pathKey + ":pset:" + target, x, y);
        GraphPin pExecIn = g.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
        GraphPin pThen = g.AddPin(*node, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
        GraphPin pVal = g.AddPin(*node, target, InferExprType(n->value, ctx), ENodePinKind::Data, ENodePinDir::Input,
                                 ExprToInlineString(n->value), true);
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        WireDataExprIfComplex(ctx, n->value, id, pVal.Id, x - 180.0f, y + 60.0f);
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
        node->HeaderColor = GetHeaderColorForRole(EGraphNodeRole::Call);
        if (ctx.LatentFunctions.Contains(fullName) || IsDirectLatentCallName(fullName))
            node->IsLatent = true;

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
        TEArray<uint64> argPinIds;
        for (size_t i = 0; i < n->args.Num(); ++i)
        {
            GraphPin ap = g.AddPin(*node, "arg" + TEString::FromInt(static_cast<int32>(i)),
                                   InferExprType(n->args[i], ctx), ENodePinKind::Data, ENodePinDir::Input,
                                   ExprToInlineString(n->args[i]), true);
            argPinIds.Add(ap.Id);
        }
        uint64 id = g.AddNode(node);
        LinkPrev(id, pExecIn.Id);
        for (size_t i = 0; i < n->args.Num(); ++i)
            WireDataExprIfComplex(ctx, n->args[i], id, argPinIds[i], x - 180.0f,
                                  y + 40.0f + static_cast<float>(i) * 52.0f);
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

static TEString StripOuterParens(const TEString &expr)
{
    TEString s = expr.Trim();
    if (s.Length() >= 2 && s[0] == '(' && s[s.Length() - 1] == ')')
    {
        int32 depth = 0;
        bool wrapsWhole = true;
        for (size_t i = 0; i < s.Length(); ++i)
        {
            if (s[i] == '(')
                ++depth;
            else if (s[i] == ')')
                --depth;
            if (depth == 0 && i + 1 < s.Length())
            {
                wrapsWhole = false;
                break;
            }
        }
        if (wrapsWhole)
            return s.Substr(1, s.Length() - 2).Trim();
    }
    return s;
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
        if (src->IsUnary && src->Inputs.Num() >= 1)
            res = src->Operator + ResolveDataPinExpr(graph, src->Id, src->Inputs[0], visiting);
        else if (src->Inputs.Num() >= 2)
            res = "(" + ResolveDataPinExpr(graph, src->Id, src->Inputs[0], visiting) + " " + src->Operator + " " +
                  ResolveDataPinExpr(graph, src->Id, src->Inputs[1], visiting) + ")";
        else
            res = src->Operator;
    }
    else if (src->Role == EGraphNodeRole::Event)
    {
        // Event parameter output pin (e.g. 'dt' from on_update(float dt))
        const GraphPin *srcPin = src->FindPin(inLink->FromPinId);
        res = (srcPin && !srcPin->Name.IsEmpty()) ? srcPin->Name : src->SymbolName;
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
                          TESet<uint64> &globalReachable, GraphBuildReport &report, TEString &out,
                          bool insideBreakable = false)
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
            TEString resolved = StripOuterParens(ResolveDataPinExpr(graph, n->Id, *p, dataVis));
            return resolved.IsEmpty() ? fallback : resolved;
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
            const GraphNode *fc = n;
            if (fc->FlowKind == EFlowControlKind::Branch)
            {
                TEString cond = ResolveArg("Condition", "true");
                EmitIndent(out, indent);
                out += "if (" + cond + ") {\n";
                if (uint64 tId = FollowPin("True"))
                    EmitExecChain(graph, tId, indent + 1, execVisited, globalReachable, report, out, insideBreakable);
                EmitIndent(out, indent);
                if (uint64 fId = FollowPin("False"))
                {
                    out += "} else {\n";
                    EmitExecChain(graph, fId, indent + 1, execVisited, globalReachable, report, out, insideBreakable);
                    EmitIndent(out, indent);
                }
                out += "}\n";
                curId = FollowPin("Then");
                continue;
            }
            if (fc->FlowKind == EFlowControlKind::Switch)
            {
                TEString val = ResolveArg("Value", "0");
                EmitIndent(out, indent);
                out += "switch (" + val + ") {\n";
                for (size_t i = 0; i < fc->Outputs.Num(); ++i)
                {
                    const auto &op = fc->Outputs[i];
                    if (op.Kind != ENodePinKind::Exec || op.Name == "Completed")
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
                        EmitExecChain(graph, outs[0].ToNodeId, indent + 2, execVisited, globalReachable, report, out,
                                      true);
                }
                EmitIndent(out, indent);
                out += "}\n";
                curId = FollowPin("Completed");
                continue;
            }
            if (fc->FlowKind == EFlowControlKind::Parallel)
            {
                EmitIndent(out, indent);
                out += "parallel {\n";
                for (size_t i = 0; i < fc->Outputs.Num(); ++i)
                {
                    const auto &op = fc->Outputs[i];
                    if (op.Kind != ENodePinKind::Exec || op.Name == "Completed")
                        continue;
                    EmitIndent(out, indent + 1);
                    out += "branch {\n";
                    auto outs = graph.GetOutgoingLinks(fc->Id, op.Id);
                    if (!outs.IsEmpty())
                        EmitExecChain(graph, outs[0].ToNodeId, indent + 2, execVisited, globalReachable, report, out,
                                      insideBreakable);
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
                        EmitExecChain(graph, outs[0].ToNodeId, indent, execVisited, globalReachable, report, out,
                                      insideBreakable);
                }
                break;
            }
            if (fc->FlowKind == EFlowControlKind::While)
            {
                TEString cond = ResolveArg("Condition", "true");
                EmitIndent(out, indent);
                out += "while (" + cond + ") {\n";
                if (uint64 bId = FollowPin("Loop Body"))
                    EmitExecChain(graph, bId, indent + 1, execVisited, globalReachable, report, out, true);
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
                out += "for (var " + varName + " : " + col + ") {\n";
                if (uint64 bId = FollowPin("Loop Body"))
                    EmitExecChain(graph, bId, indent + 1, execVisited, globalReachable, report, out, true);
                EmitIndent(out, indent);
                out += "}\n";
                curId = FollowPin("Completed");
                continue;
            }
            if (fc->FlowKind == EFlowControlKind::Break)
            {
                if (!insideBreakable)
                    report.Warnings.Add("Break node is outside any loop or switch statement.");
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
        else if (n->Role == EGraphNodeRole::FunctionReturn)
        {
            TEString val;
            for (size_t i = 0; i < n->Inputs.Num(); ++i)
            {
                if (n->Inputs[i].Kind == ENodePinKind::Data)
                {
                    TESet<uint64> dataVis;
                    val = StripOuterParens(ResolveDataPinExpr(graph, n->Id, n->Inputs[i], dataVis));
                    break;
                }
            }
            EmitIndent(out, indent);
            out += val.IsEmpty() ? "return;\n" : ("return " + val + ";\n");
            break;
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
            note.Size = TEVector2(w < 120.0f ? 120.0f : w, h < 40.0f ? 40.0f : h);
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

void TScriptGraphModel::RegisterKnownFunction(const TEString &name)
{
    if (!name.IsEmpty())
        GetRegisteredKnownFunctions().Add(name);
}

GraphBuildReport TScriptGraphModel::BuildFromProgram(const TScriptProgram &program, const GraphLayoutData &layout,
                                                     UINodeGraph &outGraph, const TEString &sourceHint,
                                                     const TEMap<TEString, TEString> *variableTypes)
{
    (void)sourceHint;
    outGraph.Clear();
    outGraph.ClearUndoHistory();

    GraphBuildReport report;
    BuildCtx ctx;
    ctx.Graph = &outGraph;
    ctx.Layout = &layout;
    ctx.Report = &report;

    if (variableTypes)
    {
        variableTypes->ForEach([&](const TEString &k, const TEString &v) { ctx.VarTypes[k] = v; });
    }

    // Collect local function names and top-level variable types first
    for (const auto &stmt : program.topLevel)
    {
        if (!stmt)
            continue;
        if (stmt->type == ASTNodeType::EventFunc)
            ctx.LocalFunctions.Add(StaticCastRef<EventFuncNode>(stmt)->eventName);
        else if (stmt->type == ASTNodeType::VarDecl)
        {
            auto vd = StaticCastRef<VarDeclNode>(stmt);
            ctx.VarTypes[vd->name] = vd->type;
        }
        else if (stmt->type == ASTNodeType::PropertyDecl)
        {
            auto pd = StaticCastRef<PropertyDeclNode>(stmt);
            ctx.VarTypes[pd->name] = pd->type;
        }
    }
    for (const auto &cls : program.classes)
    {
        if (!cls)
            continue;
        for (const auto &m : cls->members)
        {
            if (!m)
                continue;
            if (m->type == ASTNodeType::EventFunc)
                ctx.LocalFunctions.Add(StaticCastRef<EventFuncNode>(m)->eventName);
            else if (m->type == ASTNodeType::VarDecl)
            {
                auto vd = StaticCastRef<VarDeclNode>(m);
                ctx.VarTypes[vd->name] = vd->type;
            }
            else if (m->type == ASTNodeType::PropertyDecl)
            {
                auto pd = StaticCastRef<PropertyDeclNode>(m);
                ctx.VarTypes[pd->name] = pd->type;
            }
        }
    }

    // Compute transitive IsLatent set across all Event/Function handlers (fixed-point loop)
    TEMap<TEString, TESet<TEString>> callGraph;
    auto GatherFunc = [&](const TERef<EventFuncNode> &evt)
    {
        if (!evt)
            return;
        bool directLatent = (evt->spec.ExecFlags & TEFuncExec_Async) != 0;
        TESet<TEString> calls;
        if (evt->body)
            for (size_t s = 0; s < evt->body->statements.Num(); ++s)
                CollectDirectLatentAndCalls(evt->body->statements[s], directLatent, calls);
        if (directLatent)
            ctx.LatentFunctions.Add(evt->eventName);
        callGraph[evt->eventName] = calls;
    };
    for (const auto &stmt : program.topLevel)
        if (stmt && stmt->type == ASTNodeType::EventFunc)
            GatherFunc(StaticCastRef<EventFuncNode>(stmt));
    for (const auto &cls : program.classes)
        if (cls)
            for (const auto &m : cls->members)
                if (m && m->type == ASTNodeType::EventFunc)
                    GatherFunc(StaticCastRef<EventFuncNode>(m));
    bool latentChanged = true;
    int32 latentIters = 0;
    while (latentChanged && latentIters < 32)
    {
        latentChanged = false;
        ++latentIters;
        callGraph.ForEach(
            [&](const TEString &fnName, const TESet<TEString> &callees)
            {
                if (ctx.LatentFunctions.Contains(fnName))
                    return;
                for (const auto &callee : callees)
                {
                    if (ctx.LatentFunctions.Contains(callee))
                    {
                        ctx.LatentFunctions.Add(fnName);
                        latentChanged = true;
                        break;
                    }
                }
            });
    }

    auto EmitEventNode = [&](const TERef<EventFuncNode> &evt, float y)
    {
        if (!evt)
            return;
        ctx.EventParamPins.Clear();
        const bool isEvent = IsEventFuncName(evt->eventName);
        const bool isPure = !isEvent && ((evt->spec.ExecFlags & TEFuncExec_Pure) != 0);
        const TEString retType = evt->returnType.IsEmpty() ? (isEvent ? "" : "void") : evt->returnType;
        ctx.InsideFunction = !isEvent;
        ctx.CurrentFunctionPure = isPure;
        ctx.CurrentFunctionReturnType = retType;

        auto node = CreateRef<GraphNode>();
        node->SymbolName = evt->eventName;
        node->IconPath = isEvent ? "Graph/EventNodeIcon" : "Graph/FunctionNodeIcon";
        node->Role = isEvent ? EGraphNodeRole::Event : EGraphNodeRole::FunctionEntry;
        node->Title = isEvent ? evt->eventName : (TEString("\xc6\x92 ") + evt->eventName);
        node->HeaderColor = GetHeaderColorForRole(node->Role);
        node->IsLatent = ctx.LatentFunctions.Contains(evt->eventName);
        node->IsPureFunction = isPure;
        node->ReturnType = retType;
        if (!isEvent)
        {
            node->Subtitle = isPure ? "Pure" : retType;
            if (!retType.IsEmpty() && retType != "void")
                node->FunctionReturns.Add(GraphLocalVar{"ReturnValue", retType, retType == "bool" ? "false" : "0"});
        }
        PlaceNode(ctx, *node, (isEvent ? "event:" : "fn:") + evt->eventName, 40.0f, y);

        uint64 execOutId = 0;
        if (!isPure)
            execOutId = outGraph.AddPin(*node, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Output).Id;

        TEArray<TEPair<TEString, uint64>> paramPinIds;
        for (size_t i = 0; i < evt->params.Num(); ++i)
        {
            const auto &pm = evt->params[i];
            TEString t = pm.type.IsEmpty() ? "float" : pm.type;
            GraphPin pp = outGraph.AddPin(*node, pm.name, t, ENodePinKind::Data, ENodePinDir::Output);
            paramPinIds.Add(TEPair<TEString, uint64>(pm.name, pp.Id));
            ctx.VarTypes[pm.name] = t;
            node->Metadata += (i > 0 ? ", " : "") + (pm.type.IsEmpty() ? pm.name : (pm.type + " " + pm.name));
        }

        // Extract leading var declarations into scoped FunctionEntry::LocalVariables
        size_t bodyStartIdx = 0;
        if (!isEvent && evt->body)
        {
            while (bodyStartIdx < evt->body->statements.Num())
            {
                const auto &st = evt->body->statements[bodyStartIdx];
                if (!st || st->type != ASTNodeType::VarDecl)
                    break;
                auto vd = StaticCastRef<VarDeclNode>(st);
                GraphLocalVar lv;
                lv.Name = vd->name;
                lv.TypeName = vd->type.IsEmpty() ? "float" : vd->type;
                lv.DefaultValue = vd->init ? ExprToInlineString(vd->init) : "0";
                node->LocalVariables.Add(lv);
                ctx.VarTypes[lv.Name] = lv.TypeName;
                ++bodyStartIdx;
            }
        }

        uint64 evtId = outGraph.AddNode(node);
        for (size_t i = 0; i < paramPinIds.Num(); ++i)
            ctx.EventParamPins[paramPinIds[i].Key] = TEPair<uint64, uint64>(evtId, paramPinIds[i].Value);
        if (evt->body && bodyStartIdx < evt->body->statements.Num())
        {
            if (bodyStartIdx == 0)
            {
                BuildBlockChain(ctx, *evt->body, (isEvent ? "event:" : "fn:") + evt->eventName, evtId, execOutId,
                                300.0f, y);
            }
            else
            {
                BlockNode remaining;
                for (size_t s = bodyStartIdx; s < evt->body->statements.Num(); ++s)
                    remaining.statements.push_back(evt->body->statements[s]);
                BuildBlockChain(ctx, remaining, "fn:" + evt->eventName, evtId, execOutId, 300.0f, y);
            }
        }
        ctx.InsideFunction = false;
        ctx.CurrentFunctionPure = false;
        ctx.CurrentFunctionReturnType = "";
    };

    float rowY = 40.0f;
    for (const auto &stmt : program.topLevel)
    {
        if (stmt && stmt->type == ASTNodeType::EventFunc)
        {
            EmitEventNode(StaticCastRef<EventFuncNode>(stmt), rowY);
            rowY += 200.0f;
        }
    }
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

    // Restore Custom Notes strictly from ---GRAPH_LAYOUT---
    for (size_t i = 0; i < layout.Notes.Num(); ++i)
    {
        const auto &nl = layout.Notes[i];
        auto note = GraphNode::MakeNote(nl.Text);
        note->LayoutKey = MakeUniqueLayoutKey(nl.Key.IsEmpty() ? "note:restored" : nl.Key, ctx.UsedKeys);
        note->Position = nl.Position;
        note->Size = nl.Size;
        outGraph.AddNode(note);
    }

    outGraph.PruneDanglingLinks();

    // Auto-arrange cleanly when no saved ---GRAPH_LAYOUT--- positions exist yet
    if (layout.NodePositions.IsEmpty() && !outGraph.GetNodes().IsEmpty())
        outGraph.AutoLayout();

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
            GraphNoteLayout nl;
            nl.Key = n->LayoutKey.IsEmpty() ? ("note:" + TEString::FromUInt64(n->Id)) : n->LayoutKey;
            nl.Position = n->Position;
            nl.Size = n->Size;
            nl.Text = n->NoteText;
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
        if (!n || (n->Role != EGraphNodeRole::Event && n->Role != EGraphNodeRole::FunctionEntry))
            continue;
        reachable.Add(n->Id);
        if (!firstEvt)
            outSource += "\n";
        firstEvt = false;

        if (n->Role == EGraphNodeRole::FunctionEntry)
        {
            if (n->IsPureFunction)
                outSource += "#[Pure]\n";
            TEString prefix = (!n->ReturnType.IsEmpty() && n->ReturnType != "void") ? (n->ReturnType + " ") : "";
            outSource += prefix + n->SymbolName + "(" + n->Metadata + ") {\n";
            for (size_t lv = 0; lv < n->LocalVariables.Num(); ++lv)
            {
                const auto &l = n->LocalVariables[lv];
                outSource += "    var " + l.Name + " = " + (l.DefaultValue.IsEmpty() ? "0" : l.DefaultValue) + ";\n";
            }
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
            else if (n->IsPureFunction)
            {
                for (size_t ri = 0; ri < nodes.Num(); ++ri)
                {
                    const auto &rn = nodes[ri];
                    if (rn && rn->Role == EGraphNodeRole::FunctionReturn &&
                        graph.FindOwningFunctionNodeId(rn->Id) == n->Id)
                    {
                        reachable.Add(rn->Id);
                        TEString val;
                        for (size_t ip = 0; ip < rn->Inputs.Num(); ++ip)
                        {
                            if (rn->Inputs[ip].Kind == ENodePinKind::Data)
                            {
                                TESet<uint64> dataVis;
                                val = StripOuterParens(ResolveDataPinExpr(graph, rn->Id, rn->Inputs[ip], dataVis));
                                break;
                            }
                        }
                        outSource += val.IsEmpty() ? "    return;\n" : ("    return " + val + ";\n");
                        break;
                    }
                }
            }
            outSource += "}\n";
            continue;
        }

        outSource += n->SymbolName + "(" + n->Metadata + ") {\n";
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
