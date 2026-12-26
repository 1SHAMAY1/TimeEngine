#pragma once

#include "PreRequisites.h"
#include "TScriptValue.hpp"
#include "TScriptLexer.hpp"
#include "Reflection/TETypeIds.hpp"

enum class ASTNodeType
{
    Literal,
    Variable,
    Assign,
    PropertyAccess,
    PropertySet,
    BinaryOp,
    UnaryOp,
    Call,
    If,
    Switch,
    Break,
    Parallel,
    While,
    ForRange,
    ForCStyle,
    Return,
    Block,
    VarDecl,
    PropertyDecl,
    AccessModifier,
    EventFunc,
    ClassDecl,
    StructDecl,
    EnumDecl
};

struct ASTNode
{
    ASTNodeType type;

    ASTNode(ASTNodeType t) : type(t) {}
    virtual ~ASTNode() = default;
};

using ExprNode = TERef<ASTNode>;
using StmtNode = TERef<ASTNode>;

struct LiteralNode : public ASTNode
{
    TScriptValue value;
    LiteralNode(TScriptValue val) : ASTNode(ASTNodeType::Literal), value(val) {}
};

struct VariableNode : public ASTNode
{
    TEString name;
    VariableNode(TEString n) : ASTNode(ASTNodeType::Variable), name(TEMove(n)) {}
};

struct AssignNode : public ASTNode
{
    TEString name;
    TEString op; // "=", "+=", "-=", "*=", "/="
    ExprNode value;
    AssignNode(TEString n, TEString o, ExprNode val)
        : ASTNode(ASTNodeType::Assign), name(TEMove(n)), op(TEMove(o)), value(TEMove(val))
    {
    }
};

struct PropertyAccessNode : public ASTNode
{
    ExprNode object;
    TEString field;
    PropertyAccessNode(ExprNode obj, TEString f)
        : ASTNode(ASTNodeType::PropertyAccess), object(TEMove(obj)), field(TEMove(f))
    {
    }
};

struct PropertySetNode : public ASTNode
{
    ExprNode object;
    TEString field;
    TEString op;
    ExprNode value;
    PropertySetNode(ExprNode obj, TEString f, TEString o, ExprNode val)
        : ASTNode(ASTNodeType::PropertySet), object(TEMove(obj)), field(TEMove(f)), op(TEMove(o)), value(TEMove(val))
    {
    }
};

struct BinaryOpNode : public ASTNode
{
    TEString op;
    ExprNode left;
    ExprNode right;
    BinaryOpNode(TEString o, ExprNode l, ExprNode r)
        : ASTNode(ASTNodeType::BinaryOp), op(TEMove(o)), left(TEMove(l)), right(TEMove(r))
    {
    }
};

struct UnaryOpNode : public ASTNode
{
    TEString op;
    ExprNode operand;
    UnaryOpNode(TEString o, ExprNode expr) : ASTNode(ASTNodeType::UnaryOp), op(TEMove(o)), operand(TEMove(expr)) {}
};

struct CallNode : public ASTNode
{
    TEString name;
    ExprNode callee; // Non-null if member call like obj.method()
    TEArray<ExprNode> args;
    CallNode(TEString n, TEArray<ExprNode> a, ExprNode c = nullptr)
        : ASTNode(ASTNodeType::Call), name(TEMove(n)), callee(TEMove(c)), args(TEMove(a))
    {
    }
};

struct BlockNode : public ASTNode
{
    TEArray<StmtNode> statements;
    BlockNode(TEArray<StmtNode> stmts = {}) : ASTNode(ASTNodeType::Block), statements(TEMove(stmts)) {}
};

struct IfNode : public ASTNode
{
    ExprNode condition;
    TERef<BlockNode> thenBlock;
    TERef<BlockNode> elseBlock;
    IfNode(ExprNode cond, TERef<BlockNode> t, TERef<BlockNode> e = nullptr)
        : ASTNode(ASTNodeType::If), condition(TEMove(cond)), thenBlock(TEMove(t)), elseBlock(TEMove(e))
    {
    }
};

struct SwitchCaseDecl
{
    TEArray<ExprNode> values; // Multiple stacked case labels share one body; empty if isDefault
    TERef<BlockNode> body;
    bool isDefault = false;
};

struct SwitchNode : public ASTNode
{
    ExprNode expr;
    TEArray<SwitchCaseDecl> cases;
    SwitchNode(ExprNode e, TEArray<SwitchCaseDecl> c = {})
        : ASTNode(ASTNodeType::Switch), expr(TEMove(e)), cases(TEMove(c))
    {
    }
};

struct BreakNode : public ASTNode
{
    BreakNode() : ASTNode(ASTNodeType::Break) {}
};

struct ParallelNode : public ASTNode
{
    TEArray<TERef<BlockNode>> branches;
    ParallelNode(TEArray<TERef<BlockNode>> b = {}) : ASTNode(ASTNodeType::Parallel), branches(TEMove(b)) {}
};

struct WhileNode : public ASTNode
{
    ExprNode condition;
    TERef<BlockNode> body;
    WhileNode(ExprNode cond, TERef<BlockNode> b) : ASTNode(ASTNodeType::While), condition(TEMove(cond)), body(TEMove(b))
    {
    }
};

struct ForRangeNode : public ASTNode
{
    TEString varName;
    ExprNode collection;
    TERef<BlockNode> body;
    ForRangeNode(TEString var, ExprNode coll, TERef<BlockNode> b)
        : ASTNode(ASTNodeType::ForRange), varName(TEMove(var)), collection(TEMove(coll)), body(TEMove(b))
    {
    }
};

struct ForCStyleNode : public ASTNode
{
    StmtNode init;
    ExprNode condition;
    StmtNode step;
    TERef<BlockNode> body;
    ForCStyleNode(StmtNode i, ExprNode c, StmtNode s, TERef<BlockNode> b)
        : ASTNode(ASTNodeType::ForCStyle), init(TEMove(i)), condition(TEMove(c)), step(TEMove(s)), body(TEMove(b))
    {
    }
};

struct ReturnNode : public ASTNode
{
    ExprNode value;
    ReturnNode(ExprNode val = nullptr) : ASTNode(ASTNodeType::Return), value(TEMove(val)) {}
};

struct VarDeclNode : public ASTNode
{
    TEString type;
    TEString name;
    ExprNode init;
    bool isStatic = false;
    VarDeclNode(TEString t, TEString n, ExprNode i = nullptr, bool stat = false)
        : ASTNode(ASTNodeType::VarDecl), type(TEMove(t)), name(TEMove(n)), init(TEMove(i)), isStatic(stat)
    {
    }
};

struct PropertyDeclNode : public ASTNode
{
    TEString type;
    TEString name;
    TScriptValue defaultValue;
    bool isStatic = false;
    bool isReadOnly = false;
    PropertyDeclNode(TEString t, TEString n, TScriptValue def, bool stat = false)
        : ASTNode(ASTNodeType::PropertyDecl), type(TEMove(t)), name(TEMove(n)), defaultValue(TEMove(def)),
          isStatic(stat)
    {
    }
};

enum class ScriptAccessModifier
{
    Public,
    Private,
    Protected
};

struct AccessModifierNode : public ASTNode
{
    ScriptAccessModifier modifier;
    AccessModifierNode(ScriptAccessModifier m) : ASTNode(ASTNodeType::AccessModifier), modifier(m) {}
};

struct ScriptParam
{
    TEString type;
    TEString name;
};

struct EventFuncNode : public ASTNode
{
    TEString eventName;
    TEArray<ScriptParam> params;
    TERef<BlockNode> body;
    AccessModifierNode access{ScriptAccessModifier::Public};
    bool isStatic = false;
    TEFunctionSpec spec;
    EventFuncNode(TEString name, TEArray<ScriptParam> p, TERef<BlockNode> b)
        : ASTNode(ASTNodeType::EventFunc), eventName(TEMove(name)), params(TEMove(p)), body(TEMove(b))
    {
    }
};

struct ClassDeclNode : public ASTNode
{
    TEString className;
    TEArray<TEString> baseClasses;
    TEArray<StmtNode> members; // VarDeclNode, PropertyDeclNode, EventFuncNode, AccessModifierNode
    ClassDeclNode(TEString name, TEArray<TEString> bases = {})
        : ASTNode(ASTNodeType::ClassDecl), className(TEMove(name)), baseClasses(TEMove(bases))
    {
    }
};

struct StructFieldDecl
{
    TEString type;
    TEString name;
    TEContainerKind container = TEContainerKind::Single;
    TEString defaultValue;
};

struct StructDeclNode : public ASTNode
{
    TEString structName;
    TEString parentName;
    TEArray<StructFieldDecl> fields;
    StructDeclNode(TEString name, TEString parent = "")
        : ASTNode(ASTNodeType::StructDecl), structName(TEMove(name)), parentName(TEMove(parent))
    {
    }
};

struct EnumEntryDecl
{
    TEString name;
    int64_t value = 0;
};

struct EnumDeclNode : public ASTNode
{
    TEString enumName;
    bool isBitmask = false;
    TEArray<EnumEntryDecl> entries;
    EnumDeclNode(TEString name) : ASTNode(ASTNodeType::EnumDecl), enumName(TEMove(name)) {}
};

struct TScriptProgram
{
    TEArray<TERef<ClassDeclNode>> classes;
    TEArray<TERef<StructDeclNode>> structs;
    TEArray<TERef<EnumDeclNode>> enums;
    TEArray<StmtNode> topLevel; // Fallback top-level statements / functions if outside class
};
