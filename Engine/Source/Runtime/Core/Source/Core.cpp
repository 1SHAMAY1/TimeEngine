#include "PreRequisites.h"
#include "Core.h"
#include "Reflection/TEReflection.hpp"

static thread_local int32 s_PluginRegistrationDepth = 0;
static thread_local TEFixedArray<uint8, 256> s_CurrentRegistrationOwnerBuf{};

static TEString ReadCurrentRegistrationOwner()
{
    if (s_CurrentRegistrationOwnerBuf[0] == 0)
        return TEString();
    return TEString(reinterpret_cast<const char *>(s_CurrentRegistrationOwnerBuf.Data()));
}

bool TEValidateCategoryPath(TEStringView category, TEString *outError)
{
    if (category.empty())
        return true;

    // Preserve "Asset:<Type>" prefix used by asset class categories
    if (category.size() >= 6 && category.substr(0, 6) == TEStringView("Asset:"))
    {
        if (category.find('|') == TEStringView::npos)
        {
            TEStringView tail = category.substr(6);
            size_t s = 0;
            while (s < tail.size() && (tail[s] == ' ' || tail[s] == '\t'))
                ++s;
            if (s >= tail.size())
            {
                if (outError)
                    *outError = "Category 'Asset:' prefix requires a type name";
                return false;
            }
            return true;
        }
    }

    size_t start = 0;
    const size_t len = category.size();
    while (true)
    {
        size_t pipe = category.find('|', start);
        size_t end = (pipe == TEStringView::npos) ? len : pipe;
        size_t segStart = start;
        size_t segEnd = end;
        while (segStart < segEnd && (category[segStart] == ' ' || category[segStart] == '\t' ||
                                     category[segStart] == '\r' || category[segStart] == '\n'))
            ++segStart;
        while (segEnd > segStart && (category[segEnd - 1] == ' ' || category[segEnd - 1] == '\t' ||
                                     category[segEnd - 1] == '\r' || category[segEnd - 1] == '\n'))
            --segEnd;
        if (segEnd <= segStart)
        {
            if (outError)
                *outError = "Category contains empty pipe segment (e.g. 'A||B', '|A', or 'A|')";
            return false;
        }
        if (pipe == TEStringView::npos)
            break;
        start = pipe + 1;
    }
    return true;
}

static bool TEIsFiniteDoubleVal(double v) { return (v == v) && ((v - v) == 0.0); }

static bool TEIsWholeIntegerDouble(double v)
{
    if (!TEIsFiniteDoubleVal(v))
        return false;
    if (v > 9007199254740992.0 || v < -9007199254740992.0)
        return true;
    const int64_t truncVal = static_cast<int64_t>(v);
    return static_cast<double>(truncVal) == v;
}

enum class TEValidatedScalarKind : uint8_t
{
    Unknown = 0,
    Bool = 1,
    SignedInt = 2,
    UnsignedInt = 3,
    Float = 4,
    NonScalar = 5
};

static TEValidatedScalarKind TEClassifyPropertyTypeName(TEStringView rawType)
{
    size_t s = 0;
    size_t e = rawType.size();
    while (s < e && (rawType[s] == ' ' || rawType[s] == '\t' || rawType[s] == '\r' || rawType[s] == '\n'))
        ++s;
    while (e > s &&
           (rawType[e - 1] == ' ' || rawType[e - 1] == '\t' || rawType[e - 1] == '\r' || rawType[e - 1] == '\n'))
        --e;
    if (s >= e)
        return TEValidatedScalarKind::Unknown;

    TEString t(rawType.substr(s, e - s));
    if (t.StartsWith("const "))
        t = t.Mid(6).Trim();
    if (t.StartsWith("volatile "))
        t = t.Mid(9).Trim();

    if (t == "bool" || t == "Bool")
        return TEValidatedScalarKind::Bool;

    if (t == "int" || t == "Int" || t == "int8" || t == "int16" || t == "int32" || t == "int64" || t == "Int64" ||
        t == "int8_t" || t == "int16_t" || t == "int32_t" || t == "int64_t" || t == "short" || t == "long" ||
        t == "long long" || t == "signed" || t == "signed int" || t == "signed short" || t == "signed long" ||
        t == "signed char" || t == "intptr_t" || t == "ptrdiff_t")
        return TEValidatedScalarKind::SignedInt;

    if (t == "uint8" || t == "uint16" || t == "uint32" || t == "uint64" || t == "UInt" || t == "UInt64" ||
        t == "uint8_t" || t == "uint16_t" || t == "uint32_t" || t == "uint64_t" || t == "unsigned" ||
        t == "unsigned int" || t == "unsigned short" || t == "unsigned long" || t == "unsigned long long" ||
        t == "unsigned char" || t == "size_t" || t == "uintptr_t")
        return TEValidatedScalarKind::UnsignedInt;

    if (t == "float" || t == "Float" || t == "float32" || t == "double" || t == "Double" || t == "float64" ||
        t == "long double")
        return TEValidatedScalarKind::Float;

    if (t.Contains("<") || t.Contains("*") || t.Contains("&") || t == "TEString" || t == "String" || t == "TEVector2" ||
        t == "Vector2" || t == "TEVector" || t == "Vector3" || t == "TEVector4" || t == "Vector4" || t == "TEColor" ||
        t == "Color" || t == "TERotator" || t == "TEScale" || t == "TETransform" || t == "TEQuat" || t == "TEMatrix4" ||
        t == "Object" || t == "ObjectRef" || t == "Entity" || t == "Asset" || t == "AssetHandle" || t == "EntityID" ||
        t == "char" || t == "wchar_t" || t == "char16_t" || t == "char32_t")
        return TEValidatedScalarKind::NonScalar;

    return TEValidatedScalarKind::NonScalar;
}

bool TEValidatePropertySpec(const TEPropertySpec &spec, TEMemberModifiers modifiers, TEString *outError,
                            TEStringView typeName)
{
    if (!TEValidateCategoryPath(TEStringView(spec.Category.c_str(), spec.Category.Len()), outError))
        return false;

    if (spec.EditConditionHides && spec.EditCondition.IsEmpty())
    {
        if (outError)
            *outError = "EditConditionHides requires EditCondition";
        return false;
    }

    if (spec.RepType == TEPropertyRepType::OnRep && spec.OnRepFunc.IsEmpty())
    {
        if (outError)
            *outError = "OnRep requires a non-empty callback function name";
        return false;
    }

    if (spec.RepType != TEPropertyRepType::OnRep && !spec.OnRepFunc.IsEmpty())
    {
        if (outError)
            *outError = "OnRep callback name is only valid when Replication Type is OnRep";
        return false;
    }

    if (spec.RepType != TEPropertyRepType::None && modifiers.IsStatic())
    {
        if (outError)
            *outError = "static properties cannot be replicated";
        return false;
    }

    if (spec.RepMethod != TEPropertyRepMethod::Everyone && spec.RepType == TEPropertyRepType::None)
    {
        if (outError)
            *outError = "Replication method (RepOwnerOnly/SimulatedOnly/ServerOnly) requires Replicated or OnRep";
        return false;
    }

    if (spec.InitialOnly)
    {
        if (spec.RepType == TEPropertyRepType::None || spec.RepMethod == TEPropertyRepMethod::ServerOnly)
        {
            if (outError)
                *outError = "InitialOnly requires Replicated/OnRep and cannot be combined with ServerOnly";
            return false;
        }
    }

    if (spec.Reliability == TENetReliability::Unreliable)
    {
        if (spec.RepType == TEPropertyRepType::None || spec.RepMethod == TEPropertyRepMethod::ServerOnly)
        {
            if (outError)
                *outError = "Unreliable requires Replicated/OnRep and cannot be combined with ServerOnly";
            return false;
        }
    }

    // UI Metadata (ClampMin / ClampMax / Slider / Thumb / Checkbox) validation
    const bool hasNumericUI =
        spec.HasClampMin || spec.HasClampMax || spec.SliderType != TEPropertySliderType::None || spec.HasExplicitThumb;
    const bool hasCheckbox = (spec.BoolStyle == TEPropertyBoolStyle::Checkbox);

    if (spec.HasClampMin && !TEIsFiniteDoubleVal(spec.ClampMin))
    {
        if (outError)
            *outError = "ClampMin must be a finite numeric value";
        return false;
    }

    if (spec.HasClampMax && !TEIsFiniteDoubleVal(spec.ClampMax))
    {
        if (outError)
            *outError = "ClampMax must be a finite numeric value";
        return false;
    }

    if (hasCheckbox && hasNumericUI)
    {
        if (outError)
            *outError = "Checkbox cannot be combined with ClampMin, ClampMax, Slider, or Thumb";
        return false;
    }

    if (spec.HasClampMin && spec.HasClampMax && spec.ClampMin > spec.ClampMax)
    {
        if (outError)
            *outError = "ClampMin cannot exceed ClampMax";
        return false;
    }

    if (spec.SliderType != TEPropertySliderType::None && (!spec.HasClampMin || !spec.HasClampMax))
    {
        if (outError)
            *outError = "Slider requires both ClampMin and ClampMax";
        return false;
    }

    if (spec.HasExplicitThumb && spec.SliderType == TEPropertySliderType::None)
    {
        if (outError)
            *outError = "Thumb requires Slider to be set";
        return false;
    }

    if (!typeName.empty())
    {
        const TEValidatedScalarKind kind = TEClassifyPropertyTypeName(typeName);
        if (hasCheckbox && kind != TEValidatedScalarKind::Bool)
        {
            if (outError)
                *outError = "Checkbox specifier is only valid on Bool properties";
            return false;
        }
        if (hasNumericUI)
        {
            const bool isNumeric = (kind == TEValidatedScalarKind::SignedInt ||
                                    kind == TEValidatedScalarKind::UnsignedInt || kind == TEValidatedScalarKind::Float);
            if (!isNumeric)
            {
                if (outError)
                    *outError = "ClampMin/ClampMax/Slider/Thumb specifiers are only valid on numeric scalar properties";
                return false;
            }
            if (kind == TEValidatedScalarKind::UnsignedInt)
            {
                if ((spec.HasClampMin && spec.ClampMin < 0.0) || (spec.HasClampMax && spec.ClampMax < 0.0))
                {
                    if (outError)
                        *outError = "ClampMin/ClampMax cannot be negative on unsigned integer properties";
                    return false;
                }
            }
            if (kind == TEValidatedScalarKind::SignedInt || kind == TEValidatedScalarKind::UnsignedInt)
            {
                if ((spec.HasClampMin && !TEIsWholeIntegerDouble(spec.ClampMin)) ||
                    (spec.HasClampMax && !TEIsWholeIntegerDouble(spec.ClampMax)))
                {
                    if (outError)
                        *outError = "ClampMin/ClampMax must be whole integers on integral properties";
                    return false;
                }
            }
        }
    }

    return true;
}

bool TEValidateFunctionSpec(const TEFunctionSpec &spec, TEMemberModifiers modifiers, TEString *outError)
{
    if (!TEValidateCategoryPath(TEStringView(spec.Category.c_str(), spec.Category.Len()), outError))
        return false;

    const bool isPure = (spec.ExecFlags & TEFuncExec_Pure) != 0;
    const bool isMultiOut = (spec.ExecFlags & TEFuncExec_MultiOut) != 0;
    const bool isAsync = (spec.ExecFlags & TEFuncExec_Async) != 0;

    if (isPure && (isMultiOut || isAsync))
    {
        if (outError)
            *outError = "Pure cannot be combined with MultiOut or Async";
        return false;
    }

    if (spec.Net.HasCallWire())
    {
        if (modifiers.IsStatic())
        {
            if (outError)
                *outError = "static functions cannot be RPCs (Server/Client/Multicast)";
            return false;
        }
        if (isPure)
        {
            if (outError)
                *outError = "Pure functions cannot be RPCs (Server/Client/Multicast)";
            return false;
        }
        if (isMultiOut || isAsync)
        {
            if (outError)
                *outError = "MultiOut and Async cannot be combined with RPCs (Server/Client/Multicast)";
            return false;
        }
    }
    else if (spec.Net.IsUnreliable())
    {
        if (outError)
            *outError = "Reliable/Unreliable requires an RPC Call Wire (Server, Client, or Multicast)";
        return false;
    }

    if (spec.Net.IsServerOnly() && (spec.Net.IsClient() || spec.Net.IsMulticast()))
    {
        if (outError)
            *outError = "ServerOnly cannot be combined with Client or Multicast";
        return false;
    }

    if (spec.Net.IsLocalOnly() && (spec.Net.IsServer() || spec.Net.IsMulticast()))
    {
        if (outError)
            *outError = "LocalOnly cannot be combined with Server or Multicast";
        return false;
    }

    return true;
}

namespace
{
enum class CondTokKind : uint8_t
{
    Ident,
    Literal,
    Bang,
    And,
    Or,
    Eq,
    NotEq,
    LParen,
    RParen,
    End
};

struct CondTok
{
    CondTokKind Kind = CondTokKind::End;
    TEString Text;
};

struct CondParser
{
    TEArray<CondTok> Tokens;
    size_t Pos = 0;
    TECompiledCondition *Out = nullptr;
    const TEClass *Owner = nullptr;
    bool Failed = false;

    const CondTok &Peek() const
    {
        static const CondTok s_End{CondTokKind::End, ""};
        return Pos < Tokens.Num() ? Tokens[Pos] : s_End;
    }

    CondTok Advance()
    {
        if (Pos < Tokens.Num())
            return Tokens[Pos++];
        return CondTok{CondTokKind::End, ""};
    }

    void Emit(const TECondInstr &instr)
    {
        if (Out->Count >= 8)
        {
            Failed = true;
            return;
        }
        Out->Ops[Out->Count++] = instr;
    }

    void ParseOr()
    {
        ParseAnd();
        while (!Failed && Peek().Kind == CondTokKind::Or)
        {
            Advance();
            ParseAnd();
            TECondInstr op;
            op.Op = TECondOp::Or;
            Emit(op);
        }
    }

    void ParseAnd()
    {
        ParseEq();
        while (!Failed && Peek().Kind == CondTokKind::And)
        {
            Advance();
            ParseEq();
            TECondInstr op;
            op.Op = TECondOp::And;
            Emit(op);
        }
    }

    void ParseEq()
    {
        ParseUnary();
        while (!Failed && (Peek().Kind == CondTokKind::Eq || Peek().Kind == CondTokKind::NotEq))
        {
            CondTokKind k = Advance().Kind;
            ParseUnary();
            TECondInstr op;
            op.Op = (k == CondTokKind::Eq) ? TECondOp::Eq : TECondOp::NotEq;
            Emit(op);
        }
    }

    void ParseUnary()
    {
        if (Peek().Kind == CondTokKind::Bang)
        {
            Advance();
            ParseUnary();
            TECondInstr op;
            op.Op = TECondOp::Not;
            Emit(op);
            return;
        }
        ParsePrimary();
    }

    void ParsePrimary()
    {
        if (Peek().Kind == CondTokKind::LParen)
        {
            Advance();
            ParseOr();
            if (Peek().Kind == CondTokKind::RParen)
                Advance();
            else
                Failed = true;
            return;
        }
        if (Peek().Kind == CondTokKind::Literal)
        {
            CondTok t = Advance();
            TECondInstr op;
            op.Op = TECondOp::PushLiteral;
            op.Symbol = t.Text;
            Emit(op);
            return;
        }
        if (Peek().Kind == CondTokKind::Ident)
        {
            CondTok t = Advance();
            // Optional trailing () for zero-arg function syntax e.g. CanEdit()
            if (Peek().Kind == CondTokKind::LParen)
            {
                Advance();
                if (Peek().Kind == CondTokKind::RParen)
                    Advance();
                else
                {
                    Failed = true;
                    return;
                }
            }
            TECondInstr op;
            op.Op = TECondOp::LoadSymbol;
            op.Symbol = t.Text;
            if (Owner)
            {
                op.SlotIndex = Owner->FindPropertyIndexByHash(TEHashId(t.Text));
                if (op.SlotIndex < 0)
                {
                    if (const TEFunctionDesc *m = Owner->FindMethod(t.Text))
                        op.FuncId = m->FuncId;
                    else
                        op.FuncId = TEReflectionRegistry::Get().FindFuncId(Owner->GetName() + "." + t.Text);
                }
            }
            Emit(op);
            return;
        }
        Failed = true;
    }
};

static bool CondStringIsTruthy(const TEString &s)
{
    if (s.IsEmpty())
        return false;
    if (s.Equals("true", ESearchCase::IgnoreCase))
        return true;
    if (s.Equals("false", ESearchCase::IgnoreCase) || s == "0" || s == "0.0")
        return false;
    return s.ToDouble() != 0.0 || (!s.IsEmpty() && s[0] >= 'A');
}
} // namespace

bool TECompiledCondition::Compile(TEStringView expr, const TEClass *ownerClass)
{
    Count = 0;
    Valid = false;
    if (expr.empty())
        return false;

    CondParser parser;
    parser.Out = this;
    parser.Owner = ownerClass;

    size_t i = 0;
    const size_t n = expr.size();
    while (i < n)
    {
        char c = expr[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
        {
            ++i;
            continue;
        }
        if (c == '(')
        {
            parser.Tokens.Add({CondTokKind::LParen, "("});
            ++i;
            continue;
        }
        if (c == ')')
        {
            parser.Tokens.Add({CondTokKind::RParen, ")"});
            ++i;
            continue;
        }
        if (c == '&' && i + 1 < n && expr[i + 1] == '&')
        {
            parser.Tokens.Add({CondTokKind::And, "&&"});
            i += 2;
            continue;
        }
        if (c == '|' && i + 1 < n && expr[i + 1] == '|')
        {
            parser.Tokens.Add({CondTokKind::Or, "||"});
            i += 2;
            continue;
        }
        if (c == '=' && i + 1 < n && expr[i + 1] == '=')
        {
            parser.Tokens.Add({CondTokKind::Eq, "=="});
            i += 2;
            continue;
        }
        if (c == '!' && i + 1 < n && expr[i + 1] == '=')
        {
            parser.Tokens.Add({CondTokKind::NotEq, "!="});
            i += 2;
            continue;
        }
        if (c == '!')
        {
            parser.Tokens.Add({CondTokKind::Bang, "!"});
            ++i;
            continue;
        }
        if (c == '"' || c == '\'')
        {
            char quote = c;
            ++i;
            size_t start = i;
            while (i < n && expr[i] != quote)
                ++i;
            TEString lit(expr.substr(start, i - start));
            if (i < n)
                ++i;
            parser.Tokens.Add({CondTokKind::Literal, lit});
            continue;
        }
        if ((c >= '0' && c <= '9') || (c == '-' && i + 1 < n && expr[i + 1] >= '0' && expr[i + 1] <= '9'))
        {
            size_t start = i++;
            while (i < n && ((expr[i] >= '0' && expr[i] <= '9') || expr[i] == '.'))
                ++i;
            parser.Tokens.Add({CondTokKind::Literal, TEString(expr.substr(start, i - start))});
            continue;
        }
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')
        {
            size_t start = i++;
            while (i < n && ((expr[i] >= 'a' && expr[i] <= 'z') || (expr[i] >= 'A' && expr[i] <= 'Z') ||
                             (expr[i] >= '0' && expr[i] <= '9') || expr[i] == '_'))
                ++i;
            TEString word(expr.substr(start, i - start));
            if (word.Equals("true", ESearchCase::IgnoreCase) || word.Equals("false", ESearchCase::IgnoreCase))
                parser.Tokens.Add({CondTokKind::Literal, word});
            else
                parser.Tokens.Add({CondTokKind::Ident, word});
            continue;
        }
        return false;
    }

    if (parser.Tokens.IsEmpty())
        return false;

    parser.ParseOr();
    if (parser.Failed || parser.Pos != parser.Tokens.Num() || Count == 0)
    {
        Count = 0;
        Valid = false;
        return false;
    }
    Valid = true;
    return true;
}

bool TECompiledCondition::EvaluateWithResolver(
    const TEFunction<bool(const TEString &, TEString &outVal)> &resolver) const
{
    if (!Valid || Count == 0)
        return true;

    TEFixedArray<TEString, 8> stack{};
    uint8_t sp = 0;

    for (uint8_t i = 0; i < Count; ++i)
    {
        const TECondInstr &ins = Ops[i];
        switch (ins.Op)
        {
        case TECondOp::LoadSymbol:
        {
            TEString val;
            if (resolver)
                resolver(ins.Symbol, val);
            if (sp < 8)
                stack[sp++] = val;
            break;
        }
        case TECondOp::PushLiteral:
            if (sp < 8)
                stack[sp++] = ins.Symbol;
            break;
        case TECondOp::Not:
            if (sp >= 1)
                stack[sp - 1] = CondStringIsTruthy(stack[sp - 1]) ? TEString("false") : TEString("true");
            break;
        case TECondOp::And:
            if (sp >= 2)
            {
                bool b = CondStringIsTruthy(stack[sp - 2]) && CondStringIsTruthy(stack[sp - 1]);
                --sp;
                stack[sp - 1] = b ? TEString("true") : TEString("false");
            }
            break;
        case TECondOp::Or:
            if (sp >= 2)
            {
                bool b = CondStringIsTruthy(stack[sp - 2]) || CondStringIsTruthy(stack[sp - 1]);
                --sp;
                stack[sp - 1] = b ? TEString("true") : TEString("false");
            }
            break;
        case TECondOp::Eq:
        case TECondOp::NotEq:
            if (sp >= 2)
            {
                const TEString &lhs = stack[sp - 2];
                const TEString &rhs = stack[sp - 1];
                bool eq = lhs.Equals(rhs, ESearchCase::IgnoreCase);
                if (!eq && !lhs.IsEmpty() && !rhs.IsEmpty())
                {
                    // Numeric comparison fallback (e.g. "2.0" == "2")
                    bool lhsNum = (lhs[0] >= '0' && lhs[0] <= '9') || lhs[0] == '-';
                    bool rhsNum = (rhs[0] >= '0' && rhs[0] <= '9') || rhs[0] == '-';
                    if (lhsNum && rhsNum)
                        eq = (lhs.ToDouble() == rhs.ToDouble());
                }
                if (ins.Op == TECondOp::NotEq)
                    eq = !eq;
                --sp;
                stack[sp - 1] = eq ? TEString("true") : TEString("false");
            }
            break;
        }
    }
    return sp > 0 ? CondStringIsTruthy(stack[sp - 1]) : true;
}

bool TECompiledCondition::Evaluate(const TEClass *ownerClass, void *instance) const
{
    if (!Valid || Count == 0)
        return true;

    TEFixedArray<TEString, 8> stack{};
    uint8_t sp = 0;

    for (uint8_t i = 0; i < Count; ++i)
    {
        const TECondInstr &ins = Ops[i];
        if (ins.Op == TECondOp::LoadSymbol)
        {
            TEString val;
            if (ownerClass)
            {
                const TEProperty *prop = nullptr;
                if (ins.SlotIndex >= 0)
                    prop = ownerClass->FindPropertyByIndex(ins.SlotIndex);
                else
                    prop = ownerClass->FindProperty(ins.Symbol);

                if (prop)
                {
                    if (prop->IsStatic() || instance)
                        val = prop->ToString(prop->IsStatic() ? nullptr : instance);
                }
                else
                {
                    const TEFunctionDesc *fn = nullptr;
                    if (ins.FuncId != TE_INVALID_FUNC_ID)
                        fn = TEReflectionRegistry::Get().FindFunctionById(ins.FuncId);
                    else
                        fn = ownerClass->FindMethod(ins.Symbol);

                    if (fn && fn->IsValid())
                    {
                        TScriptValue res = fn->IsStatic() ? fn->Call({}) : fn->CallOn(instance, {});
                        val = res.IsBool() ? (res.AsBool() ? TEString("true") : TEString("false")) : res.ToString();
                    }
                }
            }
            if (sp < 8)
                stack[sp++] = val;
            continue;
        }

        // Reuse the same stack ops for literals & operators
        switch (ins.Op)
        {
        case TECondOp::PushLiteral:
            if (sp < 8)
                stack[sp++] = ins.Symbol;
            break;
        case TECondOp::Not:
            if (sp >= 1)
                stack[sp - 1] = CondStringIsTruthy(stack[sp - 1]) ? TEString("false") : TEString("true");
            break;
        case TECondOp::And:
            if (sp >= 2)
            {
                bool b = CondStringIsTruthy(stack[sp - 2]) && CondStringIsTruthy(stack[sp - 1]);
                --sp;
                stack[sp - 1] = b ? TEString("true") : TEString("false");
            }
            break;
        case TECondOp::Or:
            if (sp >= 2)
            {
                bool b = CondStringIsTruthy(stack[sp - 2]) || CondStringIsTruthy(stack[sp - 1]);
                --sp;
                stack[sp - 1] = b ? TEString("true") : TEString("false");
            }
            break;
        case TECondOp::Eq:
        case TECondOp::NotEq:
            if (sp >= 2)
            {
                const TEString &lhs = stack[sp - 2];
                const TEString &rhs = stack[sp - 1];
                bool eq = lhs.Equals(rhs, ESearchCase::IgnoreCase);
                if (!eq && !lhs.IsEmpty() && !rhs.IsEmpty())
                {
                    bool lhsNum = (lhs[0] >= '0' && lhs[0] <= '9') || lhs[0] == '-';
                    bool rhsNum = (rhs[0] >= '0' && rhs[0] <= '9') || rhs[0] == '-';
                    if (lhsNum && rhsNum)
                        eq = (lhs.ToDouble() == rhs.ToDouble());
                }
                if (ins.Op == TECondOp::NotEq)
                    eq = !eq;
                --sp;
                stack[sp - 1] = eq ? TEString("true") : TEString("false");
            }
            break;
        default:
            break;
        }
    }
    return sp > 0 ? CondStringIsTruthy(stack[sp - 1]) : true;
}

TScriptValue TEFunctionDesc::Call(TESpan<const TScriptValue> args) const
{
    if (!Thunk)
        return TScriptValue::Nil();
    if (Net.HasAuthorityGuard() &&
        !TEReflectionRegistry::Get().CheckNetAuthority(Net.GetAuthorityGuard(), nullptr, Name))
        return TScriptValue::Nil();
    return Thunk(nullptr, args);
}

TScriptValue TEFunctionDesc::CallOn(void *instance, TESpan<const TScriptValue> args) const
{
    if (!Thunk)
        return TScriptValue::Nil();
    if (Net.HasAuthorityGuard() &&
        !TEReflectionRegistry::Get().CheckNetAuthority(Net.GetAuthorityGuard(), instance, Name))
        return TScriptValue::Nil();
    return Thunk(instance, args);
}

void TEReflectionRegistry::SetNetAuthorityHook(TENetAuthorityHook hook)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_NetAuthorityHook = TEMove(hook);
}

bool TEReflectionRegistry::CheckNetAuthority(TEFunctionAuthorityGuard guard, void *instance,
                                             const TEString &funcName) const
{
    if (guard == TEFunctionAuthorityGuard::Unset)
        return true;
    TENetAuthorityHook hookCopy;
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        hookCopy = m_NetAuthorityHook;
    }
    if (!hookCopy)
        return true;
    return hookCopy(guard, instance, funcName);
}

bool TEClass::IsChildOf(const TEString &parentClassName) const
{
    if (parentClassName.IsEmpty())
        return false;
    if (m_ParentName == parentClassName)
        return true;
    return TEReflectionRegistry::Get().IsTypeAssignableTo(m_Name, parentClassName);
}

TEReflectionRegistry &TEReflectionRegistry::Get()
{
    static TEReflectionRegistry s_Instance;
    return s_Instance;
}

void TEReflectionRegistry::SetRegistrationOwnerIsPlugin(bool isPlugin)
{
    if (isPlugin)
    {
        ++s_PluginRegistrationDepth;
    }
    else if (s_PluginRegistrationDepth > 0)
    {
        --s_PluginRegistrationDepth;
    }
}

bool TEReflectionRegistry::IsRegistrationOwnerPlugin() const { return s_PluginRegistrationDepth > 0; }

void TEReflectionRegistry::SetRegistrationOwner(const TEString &ownerName)
{
    if (ownerName.IsEmpty())
    {
        s_CurrentRegistrationOwnerBuf[0] = 0;
        return;
    }
    const size_t copyLen = ownerName.Length() < (s_CurrentRegistrationOwnerBuf.Size() - 1)
                               ? ownerName.Length()
                               : (s_CurrentRegistrationOwnerBuf.Size() - 1);
    const char *src = ownerName.c_str();
    for (size_t i = 0; i < copyLen; ++i)
        s_CurrentRegistrationOwnerBuf[i] = static_cast<uint8>(src[i]);
    s_CurrentRegistrationOwnerBuf[copyLen] = 0;
}

TEString TEReflectionRegistry::GetRegistrationOwner() const { return ReadCurrentRegistrationOwner(); }

TETypeId TEReflectionRegistry::InternTypeIdLocked(const TEString &typeName)
{
    if (m_Descriptors.Num() == 0)
    {
        TETypeDescriptor invalid;
        invalid.TypeId = TE_INVALID_TYPE_ID;
        invalid.Name = "";
        invalid.IsAssignableVariable = false;
        m_Descriptors.Add(invalid);
    }

    if (const TETypeId *existing = m_NameToTypeId.Find(typeName))
        return *existing;

    TETypeId newId = TE_INVALID_TYPE_ID;
    if (!m_FreeTypeIds.IsEmpty())
    {
        newId = m_FreeTypeIds[m_FreeTypeIds.Num() - 1];
        m_FreeTypeIds.RemoveAt(m_FreeTypeIds.Num() - 1);
        m_Descriptors[newId] = TETypeDescriptor{};
    }
    else
    {
        newId = static_cast<TETypeId>(m_Descriptors.Num());
        m_Descriptors.Add(TETypeDescriptor{});
    }

    TETypeDescriptor &desc = m_Descriptors[newId];
    desc.TypeId = newId;
    desc.Name = typeName;
    desc.DisplayName = typeName;
    desc.IsAssignableVariable = false;
    m_NameToTypeId[typeName] = newId;
    return newId;
}

TEFuncId TEReflectionRegistry::AllocFuncIdLocked()
{
    if (m_Functions.Num() == 0)
    {
        m_Functions.Add(TEFunctionDesc{});
    }
    if (!m_FreeFuncIds.IsEmpty())
    {
        TEFuncId reused = m_FreeFuncIds[m_FreeFuncIds.Num() - 1];
        m_FreeFuncIds.RemoveAt(m_FreeFuncIds.Num() - 1);
        m_Functions[reused] = TEFunctionDesc{};
        return reused;
    }
    TEFuncId id = static_cast<TEFuncId>(m_Functions.Num());
    m_Functions.Add(TEFunctionDesc{});
    return id;
}

TETypeId TEReflectionRegistry::InternTypeId(const TEString &typeName)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return InternTypeIdLocked(typeName);
}

TETypeId TEReflectionRegistry::FindTypeId(const TEString &typeName) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TETypeId *existing = m_NameToTypeId.Find(typeName))
        return *existing;
    return TE_INVALID_TYPE_ID;
}

const TEString &TEReflectionRegistry::GetTypeName(TETypeId typeId) const
{
    static const TEString s_Empty = "";
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId > 0 && typeId < m_Descriptors.Num())
        return m_Descriptors[typeId].Name;
    return s_Empty;
}

void TEReflectionRegistry::RebuildDescriptorAncestorsLocked(TETypeId typeId)
{
    if (typeId == TE_INVALID_TYPE_ID || typeId >= m_Descriptors.Num())
        return;

    TETypeDescriptor &desc = m_Descriptors[typeId];
    desc.AncestorIds.Clear();

    TETypeId current = desc.ParentTypeId;
    uint32_t guard = 0;
    while (current != TE_INVALID_TYPE_ID && current < m_Descriptors.Num() && guard < 64)
    {
        desc.AncestorIds.Add(current);
        current = m_Descriptors[current].ParentTypeId;
        ++guard;
    }
}

void TEReflectionRegistry::RebuildAllAncestorsLocked()
{
    for (size_t i = 1; i < m_Descriptors.Num(); ++i)
    {
        RebuildDescriptorAncestorsLocked(static_cast<TETypeId>(i));
    }
}

void TEReflectionRegistry::UpsertDescriptorLocked(const TETypeDescriptor &desc, const TEString &parentName)
{
    TETypeId id = InternTypeIdLocked(desc.Name);
    TETypeDescriptor &slot = m_Descriptors[id];
    slot = desc;
    slot.TypeId = id;
    slot.ParentTypeId = parentName.IsEmpty() ? TE_INVALID_TYPE_ID : InternTypeIdLocked(parentName);
    RebuildAllAncestorsLocked();
}

void TEReflectionRegistry::RemoveDescriptorLocked(const TEString &name)
{
    if (const TETypeId *idPtr = m_NameToTypeId.Find(name))
    {
        TETypeId id = *idPtr;
        m_NameToTypeId.Remove(name);
        if (id > 0 && id < m_Descriptors.Num())
        {
            m_Descriptors[id] = TETypeDescriptor{};
            if (id < m_NetSerializers.Num())
                m_NetSerializers[id] = TENetTypeSerializer{};
            m_FreeTypeIds.Add(id);
        }
    }
}

void TEReflectionRegistry::RegisterPrimitives()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_PrimitivesRegistered)
        return;

    const char *kPrimitives[] = {"Int",    "Int64",   "UInt",    "UInt64",  "Float", "Double", "Bool",
                                 "String", "Vector2", "Vector3", "Vector4", "Color", "Entity"};
    const size_t count = sizeof(kPrimitives) / sizeof(kPrimitives[0]);
    for (size_t i = 0; i < count; ++i)
    {
        TETypeDescriptor desc;
        desc.Name = kPrimitives[i];
        desc.DisplayName = kPrimitives[i];
        desc.Category = "Primitives";
        desc.Kind = TETypeKind::Primitive;
        desc.Source = TETypeSource::Native;
        desc.IsAssignableVariable = true;
        UpsertDescriptorLocked(desc, "");
    }
    m_PrimitivesRegistered = true;
    ++m_Generation;
}

void TEReflectionRegistry::RegisterNativeType(const TEString &typeName, const TEString &category)
{
    if (typeName.IsEmpty())
        return;
    TELockGuard<TEMutex> lock(m_Mutex);
    TETypeDescriptor desc;
    desc.Name = typeName;
    desc.DisplayName = typeName;
    desc.Category = category.IsEmpty() ? TEString("Native Types") : category;
    desc.Kind = TETypeKind::Primitive;
    desc.Source = IsRegistrationOwnerPlugin() ? TETypeSource::Plugin : TETypeSource::Native;
    desc.IsAssignableVariable = true;
    UpsertDescriptorLocked(desc, "");
    ++m_Generation;
}

TENativeTypeRegistry &TENativeTypeRegistry::Get()
{
    static TENativeTypeRegistry s_Instance;
    return s_Instance;
}

void TEReflectionRegistry::RegisterType(const TEClass &cls)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEClass copy = cls;
    const TEString className = copy.GetName();
    TETypeId id = InternTypeIdLocked(className);
    copy.SetTypeId(id);

    // Batch-resolve unset property TypeIds under this single lock (avoids per-property mutex locks at static init).
    TEArray<TEProperty> &props = copy.GetProperties();
    for (size_t i = 0; i < props.Num(); ++i)
    {
        if (props[i].GetTypeId() == TE_INVALID_TYPE_ID && !props[i].GetTypeName().IsEmpty())
            props[i].SetTypeId(InternTypeIdLocked(props[i].GetTypeName()));
    }

    if (IsRegistrationOwnerPlugin() && copy.GetSource() == TETypeSource::Native)
    {
        copy.SetSource(TETypeSource::Plugin);
        m_PluginOwnedClasses.Add(className);
    }
    if (s_CurrentRegistrationOwnerBuf[0] != 0)
        m_ClassOwners[className] = ReadCurrentRegistrationOwner();

    TETypeDescriptor desc;
    desc.Name = className;
    desc.DisplayName = className;
    desc.Category = "Classes";
    desc.Kind = TETypeKind::Class;
    desc.Source = copy.GetSource();
    desc.SourceAssetPath = copy.GetSourceAssetPath();
    desc.IsAssignableVariable = true;
    if (const TEAssetTypeInfo *assetInfo = m_AssetTypes.Find(className))
    {
        desc.Kind = TETypeKind::Asset;
        desc.Category = "Assets";
        if (assetInfo->Extensions.Num() > 0)
            desc.AssetExtension = assetInfo->Extensions[0];
    }
    const TEString parentName = copy.GetParentName();
    m_Classes[className] = TEMove(copy);

    UpsertDescriptorLocked(desc, parentName);
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterClass(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_Classes.Remove(name))
    {
        RemoveDescriptorLocked(name);
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::RegisterStruct(const TEStruct &st)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEStruct copy = st;
    const TEString structName = copy.Name;
    TETypeId id = InternTypeIdLocked(structName);
    copy.TypeId = id;

    // Batch-resolve unset property TypeIds under this single lock.
    for (size_t i = 0; i < copy.Properties.Num(); ++i)
    {
        if (copy.Properties[i].GetTypeId() == TE_INVALID_TYPE_ID && !copy.Properties[i].GetTypeName().IsEmpty())
            copy.Properties[i].SetTypeId(InternTypeIdLocked(copy.Properties[i].GetTypeName()));
    }

    if (IsRegistrationOwnerPlugin() && copy.Source == TETypeSource::Native)
    {
        copy.Source = TETypeSource::Plugin;
        m_PluginOwnedStructs.Add(structName);
    }
    if (s_CurrentRegistrationOwnerBuf[0] != 0)
        m_StructOwners[structName] = ReadCurrentRegistrationOwner();

    TETypeDescriptor desc;
    desc.Name = structName;
    desc.DisplayName = structName;
    desc.Category = "Structs";
    desc.Kind = TETypeKind::Struct;
    desc.Source = copy.Source;
    desc.SourceAssetPath = copy.SourceAssetPath;
    desc.IsAssignableVariable = true;
    if (const TEAssetTypeInfo *assetInfo = m_AssetTypes.Find(structName))
    {
        desc.Kind = TETypeKind::Asset;
        desc.Category = "Assets";
        if (assetInfo->Extensions.Num() > 0)
            desc.AssetExtension = assetInfo->Extensions[0];
    }
    const TEString parentName = copy.ParentName;
    m_Structs[structName] = TEMove(copy);

    UpsertDescriptorLocked(desc, parentName);
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterStruct(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_Structs.Remove(name))
    {
        RemoveDescriptorLocked(name);
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::RegisterEnum(const TEReflectedEnum &en)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEReflectedEnum copy = en;
    TETypeId id = InternTypeIdLocked(copy.Name);
    copy.TypeId = id;

    if (IsRegistrationOwnerPlugin() && copy.Source == TETypeSource::Native)
    {
        copy.Source = TETypeSource::Plugin;
        m_PluginOwnedEnums.Add(copy.Name);
    }
    if (s_CurrentRegistrationOwnerBuf[0] != 0)
        m_EnumOwners[copy.Name] = ReadCurrentRegistrationOwner();

    m_Enums[copy.Name] = copy;

    TETypeDescriptor desc;
    desc.Name = copy.Name;
    desc.DisplayName = copy.Name;
    desc.Category = "Enums";
    desc.Kind = TETypeKind::Enum;
    desc.Source = copy.Source;
    desc.SourceAssetPath = copy.SourceAssetPath;
    desc.IsAssignableVariable = true;
    desc.IsBitmask = copy.IsBitmask;
    UpsertDescriptorLocked(desc, "");
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterEnum(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_Enums.Remove(name))
    {
        RemoveDescriptorLocked(name);
        ++m_Generation;
    }
}

void TEReflectionRegistry::RegisterAssetType(const TEString &typeName, const TEArray<TEString> &extensions,
                                             const TEString &iconPath, const TEString &parentType, TETypeSource source,
                                             const TEString &sourceAssetPath)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEAssetTypeInfo info;
    auto *existing = m_AssetTypes.Find(typeName);
    if (existing)
    {
        info = *existing;
    }
    else
    {
        info.TypeId = InternTypeIdLocked(typeName);
        info.TypeName = typeName;
        info.ParentType = parentType;
        info.IconPath = iconPath;
        info.Source = IsRegistrationOwnerPlugin() && source == TETypeSource::Native ? TETypeSource::Plugin : source;
        info.SourceAssetPath = sourceAssetPath;
    }

    if (info.ParentType.IsEmpty() && !parentType.IsEmpty())
        info.ParentType = parentType;
    if (info.IconPath.IsEmpty() && !iconPath.IsEmpty())
        info.IconPath = iconPath;
    if (info.SourceAssetPath.IsEmpty() && !sourceAssetPath.IsEmpty())
        info.SourceAssetPath = sourceAssetPath;

    // Merge extensions without wiping previously registered aliases
    for (size_t i = 0; i < extensions.Num(); ++i)
    {
        const TEString &ext = extensions[i];
        if (ext.IsEmpty())
            continue;
        bool exists = false;
        for (size_t j = 0; j < info.Extensions.Num(); ++j)
        {
            if (info.Extensions[j].Equals(ext, ESearchCase::IgnoreCase))
            {
                exists = true;
                break;
            }
        }
        if (!exists)
            info.Extensions.Add(ext);
    }

    if (info.Source == TETypeSource::Plugin && !m_PluginOwnedAssetTypes.Contains(typeName))
        m_PluginOwnedAssetTypes.Add(typeName);
    if (s_CurrentRegistrationOwnerBuf[0] != 0)
        m_AssetTypeOwners[typeName] = ReadCurrentRegistrationOwner();

    m_AssetTypes[typeName] = info;

    TETypeDescriptor desc;
    desc.Name = typeName;
    desc.DisplayName = typeName;
    desc.Category = "Assets";
    desc.Kind = TETypeKind::Asset;
    desc.Source = info.Source;
    desc.SourceAssetPath = info.SourceAssetPath;
    desc.AssetExtension = info.Extensions.Num() > 0 ? info.Extensions[0] : "";
    desc.IsAssignableVariable = true;
    UpsertDescriptorLocked(desc, info.ParentType);
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterAssetType(const TEString &typeName)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (m_AssetTypes.Remove(typeName))
    {
        RemoveDescriptorLocked(typeName);
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::UnregisterTypesBySourcePath(const TEString &assetPath)
{
    if (assetPath.IsEmpty())
        return;

    TELockGuard<TEMutex> lock(m_Mutex);
    bool changed = false;

    TEArray<TEString> removeClasses;
    for (const auto &kv : m_Classes)
    {
        if (kv.second.GetSourceAssetPath() == assetPath)
            removeClasses.Add(kv.first);
    }
    for (const auto &name : removeClasses)
    {
        m_Classes.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> removeStructs;
    for (const auto &kv : m_Structs)
    {
        if (kv.second.SourceAssetPath == assetPath)
            removeStructs.Add(kv.first);
    }
    for (const auto &name : removeStructs)
    {
        m_Structs.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> removeEnums;
    for (const auto &kv : m_Enums)
    {
        if (kv.second.SourceAssetPath == assetPath)
            removeEnums.Add(kv.first);
    }
    for (const auto &name : removeEnums)
    {
        m_Enums.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> removeAssets;
    for (const auto &kv : m_AssetTypes)
    {
        if (kv.second.SourceAssetPath == assetPath)
            removeAssets.Add(kv.first);
    }
    for (const auto &name : removeAssets)
    {
        m_AssetTypes.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    if (changed)
    {
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

const TEClass *TEReflectionRegistry::FindClass(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Classes.Find(name);
}

TEClass *TEReflectionRegistry::FindClassMutable(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Classes.Find(name);
}

const TEStruct *TEReflectionRegistry::FindStruct(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Structs.Find(name);
}

const TEReflectedEnum *TEReflectionRegistry::FindEnum(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_Enums.Find(name);
}

const TEAssetTypeInfo *TEReflectionRegistry::FindAssetType(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    return m_AssetTypes.Find(name);
}

const TETypeDescriptor *TEReflectionRegistry::FindDescriptor(TETypeId typeId) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId > 0 && typeId < m_Descriptors.Num() && m_Descriptors[typeId].TypeId != TE_INVALID_TYPE_ID)
        return &m_Descriptors[typeId];
    return nullptr;
}

const TETypeDescriptor *TEReflectionRegistry::FindDescriptor(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TETypeId *id = m_NameToTypeId.Find(name))
    {
        if (*id > 0 && *id < m_Descriptors.Num())
            return &m_Descriptors[*id];
    }
    return nullptr;
}

TEArray<TETypeDescriptor> TEReflectionRegistry::GetAssignableTypes(uint32_t filterFlags) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<TETypeDescriptor> result;
    for (size_t i = 1; i < m_Descriptors.Num(); ++i)
    {
        const TETypeDescriptor &desc = m_Descriptors[i];
        if (desc.TypeId != TE_INVALID_TYPE_ID && desc.IsAssignableVariable && desc.MatchesFilter(filterFlags))
        {
            result.Add(desc);
        }
    }
    return result;
}

void TETypePickerFilter::AddAllowedType(const TEString &typeName)
{
    if (typeName.IsEmpty())
        return;
    for (size_t i = 0; i < AllowedTypes.Num(); ++i)
    {
        if (AllowedTypes[i].Equals(typeName, ESearchCase::IgnoreCase))
            return;
    }
    AllowedTypes.Add(typeName);
}

bool TETypePickerFilter::Matches(const TETypeDescriptor &desc, const TEReflectionRegistry &reg) const
{
    if (!desc.MatchesFilter(KindFlags))
        return false;

    if (!AllowedTypes.IsEmpty())
    {
        bool found = false;
        for (size_t i = 0; i < AllowedTypes.Num(); ++i)
        {
            const TEString &allowed = AllowedTypes[i];
            if (desc.Name.Equals(allowed, ESearchCase::IgnoreCase) ||
                desc.DisplayName.Equals(allowed, ESearchCase::IgnoreCase))
            {
                found = true;
                break;
            }
            if (AllowDerivedTypes && reg.IsTypeAssignableTo(desc.Name, allowed))
            {
                found = true;
                break;
            }
        }
        if (!found)
            return false;
    }

    if (PredicateFn && !PredicateFn(desc))
        return false;

    return true;
}

TEArray<TEString> TEReflectionRegistry::GetExtensionsForAssetType(const TEString &typeName) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    TEArray<TEString> result;
    TESet<TEString> seen;

    auto addExts = [&](const TEArray<TEString> &exts)
    {
        for (size_t i = 0; i < exts.Num(); ++i)
        {
            TEString e = exts[i];
            if (!e.IsEmpty() && !seen.Contains(e))
            {
                seen.Add(e);
                result.Add(e);
            }
        }
    };

    const TETypeId *baseIdPtr = m_NameToTypeId.Find(typeName);
    bool matchAllAssets = typeName.IsEmpty() || typeName == "Asset" || typeName == "Any";

    for (const auto &kv : m_AssetTypes)
    {
        const TEAssetTypeInfo &info = kv.second;
        if (matchAllAssets || info.TypeName == typeName)
        {
            addExts(info.Extensions);
            continue;
        }
        if (baseIdPtr && info.TypeId > 0 && info.TypeId < m_Descriptors.Num())
        {
            const TETypeDescriptor &desc = m_Descriptors[info.TypeId];
            for (size_t a = 0; a < desc.AncestorIds.Num(); ++a)
            {
                if (desc.AncestorIds[a] == *baseIdPtr)
                {
                    addExts(info.Extensions);
                    break;
                }
            }
        }
    }
    return result;
}

bool TEReflectionRegistry::IsTypeAssignableTo(TETypeId derivedType, TETypeId baseType) const
{
    if (derivedType == TE_INVALID_TYPE_ID || baseType == TE_INVALID_TYPE_ID)
        return false;
    if (derivedType == baseType)
        return true;

    TELockGuard<TEMutex> lock(m_Mutex);
    if (derivedType >= m_Descriptors.Num())
        return false;

    const TETypeDescriptor &desc = m_Descriptors[derivedType];
    for (size_t i = 0; i < desc.AncestorIds.Num(); ++i)
    {
        if (desc.AncestorIds[i] == baseType)
            return true;
    }
    return false;
}

bool TEReflectionRegistry::IsTypeAssignableTo(const TEString &derivedType, const TEString &baseType) const
{
    if (derivedType == baseType)
        return !derivedType.IsEmpty();

    TELockGuard<TEMutex> lock(m_Mutex);
    const TETypeId *dId = m_NameToTypeId.Find(derivedType);
    const TETypeId *bId = m_NameToTypeId.Find(baseType);
    if (!dId || !bId || *dId >= m_Descriptors.Num())
        return false;

    const TETypeDescriptor &desc = m_Descriptors[*dId];
    for (size_t i = 0; i < desc.AncestorIds.Num(); ++i)
    {
        if (desc.AncestorIds[i] == *bId)
            return true;
    }
    return false;
}

void TEReflectionRegistry::RegisterNetSerializer(TETypeId typeId, TENetTypeSerializer serializer)
{
    if (typeId == TE_INVALID_TYPE_ID)
        return;
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId >= m_NetSerializers.Num())
        m_NetSerializers.Resize(typeId + 1);
    m_NetSerializers[typeId] = TEMove(serializer);
}

const TENetTypeSerializer *TEReflectionRegistry::FindNetSerializer(TETypeId typeId) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (typeId > 0 && typeId < m_NetSerializers.Num() &&
        (m_NetSerializers[typeId].SerializeFn || m_NetSerializers[typeId].DeserializeFn))
    {
        return &m_NetSerializers[typeId];
    }
    return nullptr;
}

TEFuncId TEReflectionRegistry::RegisterFunctionDesc(const TEFunctionDesc &desc)
{
    if (desc.Name.IsEmpty())
        return TE_INVALID_FUNC_ID;

    TELockGuard<TEMutex> lock(m_Mutex);
    TEFuncId id = TE_INVALID_FUNC_ID;
    if (const TEFuncId *existing = m_NameToFuncId.Find(desc.Name))
    {
        id = *existing;
    }
    else
    {
        id = AllocFuncIdLocked();
        m_NameToFuncId[desc.Name] = id;
    }

    TEFunctionDesc copy = desc;
    copy.FuncId = id;
    if (copy.DisplayName.IsEmpty())
        copy.DisplayName = copy.Name;
    m_Functions[id] = copy;

    if (copy.OwnerTypeId != TE_INVALID_TYPE_ID && copy.OwnerTypeId < m_Descriptors.Num())
    {
        const TEString &ownerName = m_Descriptors[copy.OwnerTypeId].Name;
        if (TEClass *cls = m_Classes.Find(ownerName))
        {
            bool replaced = false;
            auto &methods = const_cast<TEArray<TEFunctionDesc> &>(cls->GetMethods());
            for (size_t i = 0; i < methods.Num(); ++i)
            {
                if (methods[i].Name == copy.Name)
                {
                    methods[i] = copy;
                    replaced = true;
                    break;
                }
            }
            if (!replaced)
                cls->AddMethod(copy);
        }
    }

    if (IsRegistrationOwnerPlugin())
        m_PluginOwnedFunctions.Add(copy.Name);
    if (s_CurrentRegistrationOwnerBuf[0] != 0)
        m_FunctionOwners[copy.Name] = ReadCurrentRegistrationOwner();
    ++m_Generation;
    return id;
}

void TEReflectionRegistry::RegisterFunction(const TEString &name, TEFunctionThunk fn, uint32_t flags)
{
    TEFunctionDesc desc;
    desc.Name = name;
    desc.DisplayName = name;
    desc.Flags = flags;
    desc.Thunk = TEMove(fn);
    RegisterFunctionDesc(desc);
}

void TEReflectionRegistry::UnregisterFunction(const TEString &name)
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TEFuncId *idPtr = m_NameToFuncId.Find(name))
    {
        TEFuncId id = *idPtr;
        m_NameToFuncId.Remove(name);
        if (id > 0 && id < m_Functions.Num())
        {
            m_Functions[id] = TEFunctionDesc{};
            m_FreeFuncIds.Add(id);
        }
        ++m_Generation;
    }
}

const TEFunctionDesc *TEReflectionRegistry::FindFunction(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TEFuncId *idPtr = m_NameToFuncId.Find(name))
    {
        if (*idPtr > 0 && *idPtr < m_Functions.Num())
            return &m_Functions[*idPtr];
    }
    return nullptr;
}

const TEFunctionDesc *TEReflectionRegistry::FindFunctionById(TEFuncId funcId) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (funcId > 0 && funcId < m_Functions.Num() && m_Functions[funcId].FuncId != TE_INVALID_FUNC_ID)
        return &m_Functions[funcId];
    return nullptr;
}

TEFuncId TEReflectionRegistry::FindFuncId(const TEString &name) const
{
    TELockGuard<TEMutex> lock(m_Mutex);
    if (const TEFuncId *idPtr = m_NameToFuncId.Find(name))
        return *idPtr;
    return TE_INVALID_FUNC_ID;
}

TScriptValue TEReflectionRegistry::CallUnifiedFunction(const TEString &name, TESpan<const TScriptValue> args) const
{
    const TEFunctionDesc *fn = FindFunction(name);
    return fn ? fn->Call(args) : TScriptValue::Nil();
}

TScriptValue TEReflectionRegistry::CallFunctionById(TEFuncId funcId, void *instance,
                                                    TESpan<const TScriptValue> args) const
{
    const TEFunctionDesc *fn = FindFunctionById(funcId);
    return fn ? fn->CallOn(instance, args) : TScriptValue::Nil();
}

void TEReflectionRegistry::Clear()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    m_Classes.Clear();
    m_Structs.Clear();
    m_Enums.Clear();
    m_AssetTypes.Clear();
    m_Functions.Clear();
    m_NameToFuncId.Clear();
    m_FreeFuncIds.Clear();
    m_NetSerializers.Clear();
    m_PluginOwnedClasses.Clear();
    m_PluginOwnedStructs.Clear();
    m_PluginOwnedEnums.Clear();
    m_PluginOwnedAssetTypes.Clear();
    m_PluginOwnedFunctions.Clear();
    m_ClassOwners.Clear();
    m_StructOwners.Clear();
    m_EnumOwners.Clear();
    m_AssetTypeOwners.Clear();
    m_FunctionOwners.Clear();
    m_NameToTypeId.Clear();
    m_Descriptors.Clear();
    m_FreeTypeIds.Clear();
    m_PrimitivesRegistered = false;
    ++m_Generation;
}

void TEReflectionRegistry::UnregisterByOwner(const TEString &ownerName)
{
    if (ownerName.IsEmpty())
        return;

    TELockGuard<TEMutex> lock(m_Mutex);
    bool changed = false;

    TEArray<TEString> remClasses;
    for (const auto &kv : m_ClassOwners)
    {
        if (kv.second == ownerName)
            remClasses.Add(kv.first);
    }
    for (const auto &name : remClasses)
    {
        m_Classes.Remove(name);
        m_ClassOwners.Remove(name);
        m_PluginOwnedClasses.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remStructs;
    for (const auto &kv : m_StructOwners)
    {
        if (kv.second == ownerName)
            remStructs.Add(kv.first);
    }
    for (const auto &name : remStructs)
    {
        m_Structs.Remove(name);
        m_StructOwners.Remove(name);
        m_PluginOwnedStructs.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remEnums;
    for (const auto &kv : m_EnumOwners)
    {
        if (kv.second == ownerName)
            remEnums.Add(kv.first);
    }
    for (const auto &name : remEnums)
    {
        m_Enums.Remove(name);
        m_EnumOwners.Remove(name);
        m_PluginOwnedEnums.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remAssets;
    for (const auto &kv : m_AssetTypeOwners)
    {
        if (kv.second == ownerName)
            remAssets.Add(kv.first);
    }
    for (const auto &name : remAssets)
    {
        m_AssetTypes.Remove(name);
        m_AssetTypeOwners.Remove(name);
        m_PluginOwnedAssetTypes.Remove(name);
        RemoveDescriptorLocked(name);
        changed = true;
    }

    TEArray<TEString> remFuncs;
    for (const auto &kv : m_FunctionOwners)
    {
        if (kv.second == ownerName)
            remFuncs.Add(kv.first);
    }
    for (const auto &fnName : remFuncs)
    {
        if (const TEFuncId *idPtr = m_NameToFuncId.Find(fnName))
        {
            TEFuncId id = *idPtr;
            m_NameToFuncId.Remove(fnName);
            if (id > 0 && id < m_Functions.Num())
            {
                m_Functions[id] = TEFunctionDesc{};
                m_FreeFuncIds.Add(id);
            }
        }
        m_FunctionOwners.Remove(fnName);
        m_PluginOwnedFunctions.Remove(fnName);
        changed = true;
    }

    if (changed)
    {
        RebuildAllAncestorsLocked();
        ++m_Generation;
    }
}

void TEReflectionRegistry::ClearPluginRegistrations()
{
    TELockGuard<TEMutex> lock(m_Mutex);
    for (const auto &clsName : m_PluginOwnedClasses)
    {
        m_Classes.Remove(clsName);
        RemoveDescriptorLocked(clsName);
    }
    for (const auto &stName : m_PluginOwnedStructs)
    {
        m_Structs.Remove(stName);
        RemoveDescriptorLocked(stName);
    }
    for (const auto &enName : m_PluginOwnedEnums)
    {
        m_Enums.Remove(enName);
        RemoveDescriptorLocked(enName);
    }
    for (const auto &atName : m_PluginOwnedAssetTypes)
    {
        m_AssetTypes.Remove(atName);
        RemoveDescriptorLocked(atName);
    }
    for (const auto &fnName : m_PluginOwnedFunctions)
    {
        if (const TEFuncId *idPtr = m_NameToFuncId.Find(fnName))
        {
            TEFuncId id = *idPtr;
            m_NameToFuncId.Remove(fnName);
            if (id > 0 && id < m_Functions.Num())
            {
                m_Functions[id] = TEFunctionDesc{};
                m_FreeFuncIds.Add(id);
            }
        }
    }
    m_PluginOwnedClasses.Clear();
    m_PluginOwnedStructs.Clear();
    m_PluginOwnedEnums.Clear();
    m_PluginOwnedAssetTypes.Clear();
    m_PluginOwnedFunctions.Clear();
    RebuildAllAncestorsLocked();
    ++m_Generation;
}
