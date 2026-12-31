#pragma once

#include "TEHTTypes.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace TEHT
{
namespace ValidatorDetail
{
inline std::string TrimStr(const std::string &s)
{
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start])))
        ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1])))
        --end;
    return s.substr(start, end - start);
}

inline std::string UnquoteStr(const std::string &s)
{
    std::string t = TrimStr(s);
    if (t.size() >= 2 && t.front() == '"' && t.back() == '"')
        return t.substr(1, t.size() - 2);
    return t;
}

inline bool ValidateCategoryPath(const std::string &category, std::string &outErr)
{
    if (category.empty())
        return true;

    if (category.rfind("Asset:", 0) == 0 && category.find('|') == std::string::npos)
    {
        if (TrimStr(category.substr(6)).empty())
        {
            outErr = "Category 'Asset:' prefix requires a type name";
            return false;
        }
        return true;
    }

    size_t start = 0;
    const size_t len = category.size();
    while (true)
    {
        size_t pipe = category.find('|', start);
        size_t end = (pipe == std::string::npos) ? len : pipe;
        if (TrimStr(category.substr(start, end - start)).empty())
        {
            outErr = "Category '" + category + "' contains empty pipe segment (e.g. 'A||B', '|A', or 'A|')";
            return false;
        }
        if (pipe == std::string::npos)
            break;
        start = pipe + 1;
    }
    return true;
}

inline void AddError(std::vector<ParseDiagnostic> &diags, const std::string &file, int line, const std::string &msg)
{
    diags.push_back({file, line, "syntax error: " + msg});
}

inline bool ParseFiniteNumber(const std::string &raw, double &outVal)
{
    std::string s = TrimStr(raw);
    if (s.empty())
        return false;
    // Allow optional C++ float literal suffix ('f' / 'F')
    if (s.size() > 1 && (s.back() == 'f' || s.back() == 'F'))
        s.pop_back();
    if (s.empty())
        return false;
    char *endPtr = nullptr;
    const double val = std::strtod(s.c_str(), &endPtr);
    if (!endPtr || endPtr == s.c_str() || *endPtr != '\0')
        return false;
    if (!std::isfinite(val))
        return false;
    outVal = val;
    return true;
}

enum class KnownCppScalarKind : uint8_t
{
    Unknown = 0,
    Bool = 1,
    SignedInt = 2,
    UnsignedInt = 3,
    Float = 4,
    KnownNonScalar = 5
};

inline KnownCppScalarKind ClassifyKnownCppScalarType(const std::string &rawType)
{
    std::string t = TrimStr(rawType);
    while (true)
    {
        if (t.rfind("const ", 0) == 0)
            t = TrimStr(t.substr(6));
        else if (t.rfind("volatile ", 0) == 0)
            t = TrimStr(t.substr(9));
        else if (t.rfind("std::", 0) == 0)
            t = TrimStr(t.substr(5));
        else
            break;
    }
    if (t.empty())
        return KnownCppScalarKind::Unknown;

    if (t == "bool")
        return KnownCppScalarKind::Bool;

    if (t == "int" || t == "signed" || t == "signed int" || t == "short" || t == "short int" ||
        t == "signed short" || t == "signed short int" || t == "long" || t == "long int" || t == "signed long" ||
        t == "long long" || t == "long long int" || t == "signed long long" || t == "signed char" || t == "int8" ||
        t == "int16" || t == "int32" || t == "int64" || t == "int8_t" || t == "int16_t" || t == "int32_t" ||
        t == "int64_t" || t == "intptr_t" || t == "ptrdiff_t")
        return KnownCppScalarKind::SignedInt;

    if (t == "unsigned" || t == "unsigned int" || t == "unsigned short" || t == "unsigned short int" ||
        t == "unsigned long" || t == "unsigned long int" || t == "unsigned long long" ||
        t == "unsigned long long int" || t == "unsigned char" || t == "uint8" || t == "uint16" || t == "uint32" ||
        t == "uint64" || t == "uint8_t" || t == "uint16_t" || t == "uint32_t" || t == "uint64_t" || t == "size_t" ||
        t == "uintptr_t")
        return KnownCppScalarKind::UnsignedInt;

    if (t == "float" || t == "double" || t == "long double" || t == "float32" || t == "float64")
        return KnownCppScalarKind::Float;

    if (t.find('<') != std::string::npos || t.find('*') != std::string::npos || t.find('&') != std::string::npos ||
        t == "TEString" || t == "TEStringView" || t == "TEVector2" || t == "TEVector" || t == "TEVector4" ||
        t == "TEColor" || t == "TERotator" || t == "TEScale" || t == "TETransform" || t == "TEQuat" ||
        t == "TEMatrix4" || t == "char" || t == "wchar_t" || t == "char16_t" || t == "char32_t")
        return KnownCppScalarKind::KnownNonScalar;

    return KnownCppScalarKind::Unknown;
}
} // namespace ValidatorDetail

inline void ParseAndValidatePropertyArgs(const std::vector<std::string> &args, ReflectedProperty &prop,
                                         const std::string &file, int line, std::vector<ParseDiagnostic> &diags)
{
    using namespace ValidatorDetail;

    uint32_t seenMask = 0;
    constexpr uint32_t kDisplayName = 1u << 0;
    constexpr uint32_t kTooltip = 1u << 1;
    constexpr uint32_t kCategory = 1u << 2;
    constexpr uint32_t kEditability = 1u << 3;
    constexpr uint32_t kEditCond = 1u << 4;
    constexpr uint32_t kEditCondHides = 1u << 5;
    constexpr uint32_t kPersistence = 1u << 6;
    constexpr uint32_t kRepType = 1u << 7;
    constexpr uint32_t kRepMethod = 1u << 8;
    constexpr uint32_t kInitialOnly = 1u << 9;
    constexpr uint32_t kReliability = 1u << 10;
    constexpr uint32_t kClampMin = 1u << 11;
    constexpr uint32_t kClampMax = 1u << 12;
    constexpr uint32_t kSlider = 1u << 13;
    constexpr uint32_t kThumb = 1u << 14;
    constexpr uint32_t kCheckbox = 1u << 15;

    // Reject positional inline declaration form early with a clear diagnostic
    if (args.size() >= 4 && args[0].find('=') == std::string::npos && args[1].find('=') == std::string::npos &&
        TrimStr(args[2]).size() >= 2 && TrimStr(args[2]).front() == '"')
    {
        AddError(diags, file, line,
                 "TE_PROPERTY takes named specifiers only; declare the member on the next line");
        return;
    }

    for (const auto &raw : args)
    {
        std::string tok = TrimStr(raw);
        if (tok.empty())
            continue;

        size_t eq = tok.find('=');
        std::string key = (eq != std::string::npos) ? TrimStr(tok.substr(0, eq)) : tok;
        std::string val = (eq != std::string::npos) ? UnquoteStr(tok.substr(eq + 1)) : "";

        // Access & storage specifiers are strictly forbidden inside TE_PROPERTY(...)
        if (key == "Public" || key == "Protected" || key == "Private" || key == "Static")
        {
            AddError(diags, file, line,
                     "'" + key + "' is inferred from C++ declaration syntax and cannot be specified in TE_PROPERTY");
            continue;
        }

        if (key == "DisplayName")
        {
            if (eq == std::string::npos)
                AddError(diags, file, line, "DisplayName requires '= \"...\"'");
            else if (seenMask & kDisplayName)
                AddError(diags, file, line, "duplicate DisplayName specifier");
            else
            {
                seenMask |= kDisplayName;
                prop.DisplayName = val;
            }
        }
        else if (key == "Tooltip")
        {
            if (eq == std::string::npos)
                AddError(diags, file, line, "Tooltip requires '= \"...\"'");
            else if (seenMask & kTooltip)
                AddError(diags, file, line, "duplicate Tooltip specifier");
            else
            {
                seenMask |= kTooltip;
                prop.Tooltip = val;
            }
        }
        else if (key == "Category")
        {
            if (eq == std::string::npos)
                AddError(diags, file, line, "Category requires '= \"...\"'");
            else if (seenMask & kCategory)
                AddError(diags, file, line, "duplicate Category specifier");
            else
            {
                seenMask |= kCategory;
                prop.Category = val;
            }
        }
        else if (key == "EditAnywhere" || key == "ReadOnly")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "'" + key + "' does not accept a value");
            else if (seenMask & kEditability)
                AddError(diags, file, line, "conflicting or duplicate Editability specifier (EditAnywhere vs ReadOnly)");
            else
            {
                seenMask |= kEditability;
                prop.Editability = (key == "ReadOnly") ? PropertyEditability::ReadOnly
                                                       : PropertyEditability::EditAnywhere;
            }
        }
        else if (key == "EditCondition")
        {
            if (eq == std::string::npos || val.empty())
                AddError(diags, file, line, "EditCondition requires a non-empty '= \"...\"' expression");
            else if (seenMask & kEditCond)
                AddError(diags, file, line, "duplicate EditCondition specifier");
            else
            {
                seenMask |= kEditCond;
                prop.EditCondition = val;
            }
        }
        else if (key == "EditConditionHides")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "EditConditionHides does not accept a value");
            else if (seenMask & kEditCondHides)
                AddError(diags, file, line, "duplicate EditConditionHides specifier");
            else
            {
                seenMask |= kEditCondHides;
                prop.EditConditionHides = true;
            }
        }
        else if (key == "Transient" || key == "Config")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "'" + key + "' does not accept a value");
            else if (seenMask & kPersistence)
                AddError(diags, file, line, "conflicting or duplicate Persistence specifier (Transient vs Config)");
            else
            {
                seenMask |= kPersistence;
                prop.Persistence = (key == "Transient") ? PropertyPersistence::Transient : PropertyPersistence::Config;
            }
        }
        else if (key == "Replicated")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "Replicated does not accept a value");
            else if (seenMask & kRepType)
                AddError(diags, file, line, "pick either Replicated or OnRep = \"Func\", not both");
            else
            {
                seenMask |= kRepType;
                prop.RepType = PropertyRepType::Replicated;
            }
        }
        else if (key == "OnRep")
        {
            if (eq == std::string::npos || val.empty())
                AddError(diags, file, line, "OnRep requires a non-empty '= \"FuncName\"'");
            else if (seenMask & kRepType)
                AddError(diags, file, line, "pick either Replicated or OnRep = \"Func\", not both");
            else
            {
                seenMask |= kRepType;
                prop.RepType = PropertyRepType::OnRep;
                prop.OnRepFunc = val;
            }
        }
        else if (key == "RepOwnerOnly" || key == "SimulatedOnly" || key == "ServerOnly")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "'" + key + "' does not accept a value");
            else if (seenMask & kRepMethod)
                AddError(diags, file, line,
                         "conflicting or duplicate Replication Method (RepOwnerOnly / SimulatedOnly / ServerOnly)");
            else
            {
                seenMask |= kRepMethod;
                if (key == "RepOwnerOnly")
                    prop.RepMethod = PropertyRepMethod::RepOwnerOnly;
                else if (key == "SimulatedOnly")
                    prop.RepMethod = PropertyRepMethod::SimulatedOnly;
                else
                    prop.RepMethod = PropertyRepMethod::ServerOnly;
            }
        }
        else if (key == "InitialOnly")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "InitialOnly does not accept a value");
            else if (seenMask & kInitialOnly)
                AddError(diags, file, line, "duplicate InitialOnly specifier");
            else
            {
                seenMask |= kInitialOnly;
                prop.InitialOnly = true;
            }
        }
        else if (key == "Reliable" || key == "Unreliable")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "'" + key + "' does not accept a value");
            else if (seenMask & kReliability)
                AddError(diags, file, line, "conflicting or duplicate Reliability specifier (Reliable vs Unreliable)");
            else
            {
                seenMask |= kReliability;
                prop.ExplicitReliability = true;
                prop.Reliability = (key == "Unreliable") ? NetReliability::Unreliable : NetReliability::Reliable;
            }
        }
        else if (key == "ClampMin")
        {
            double parsed = 0.0;
            if (eq == std::string::npos || !ParseFiniteNumber(val, parsed))
                AddError(diags, file, line, "ClampMin requires a finite numeric '= <number>'");
            else if (seenMask & kClampMin)
                AddError(diags, file, line, "duplicate ClampMin specifier");
            else
            {
                seenMask |= kClampMin;
                prop.HasClampMin = true;
                prop.ClampMin = parsed;
            }
        }
        else if (key == "ClampMax")
        {
            double parsed = 0.0;
            if (eq == std::string::npos || !ParseFiniteNumber(val, parsed))
                AddError(diags, file, line, "ClampMax requires a finite numeric '= <number>'");
            else if (seenMask & kClampMax)
                AddError(diags, file, line, "duplicate ClampMax specifier");
            else
            {
                seenMask |= kClampMax;
                prop.HasClampMax = true;
                prop.ClampMax = parsed;
            }
        }
        else if (key == "Slider")
        {
            if (eq == std::string::npos || val.empty())
                AddError(diags, file, line, "Slider requires '= Overlay|LabelLeft|LabelRight|LabelAbove|Bare'");
            else if (seenMask & kSlider)
                AddError(diags, file, line, "duplicate Slider specifier");
            else if (val == "Overlay")
            {
                seenMask |= kSlider;
                prop.SliderType = PropertySliderType::Overlay;
            }
            else if (val == "LabelLeft")
            {
                seenMask |= kSlider;
                prop.SliderType = PropertySliderType::LabelLeft;
            }
            else if (val == "LabelRight")
            {
                seenMask |= kSlider;
                prop.SliderType = PropertySliderType::LabelRight;
            }
            else if (val == "LabelAbove")
            {
                seenMask |= kSlider;
                prop.SliderType = PropertySliderType::LabelAbove;
            }
            else if (val == "Bare")
            {
                seenMask |= kSlider;
                prop.SliderType = PropertySliderType::Bare;
            }
            else
            {
                AddError(diags, file, line,
                         "unknown Slider type '" + val +
                             "' (expected Overlay, LabelLeft, LabelRight, LabelAbove, or Bare)");
            }
        }
        else if (key == "Thumb")
        {
            if (eq == std::string::npos || val.empty())
                AddError(diags, file, line, "Thumb requires '= Pill|Circle|Rect|Image'");
            else if (seenMask & kThumb)
                AddError(diags, file, line, "duplicate Thumb specifier");
            else if (val == "Pill")
            {
                seenMask |= kThumb;
                prop.SliderThumb = PropertySliderThumb::Pill;
                prop.HasExplicitThumb = true;
            }
            else if (val == "Circle")
            {
                seenMask |= kThumb;
                prop.SliderThumb = PropertySliderThumb::Circle;
                prop.HasExplicitThumb = true;
            }
            else if (val == "Rect")
            {
                seenMask |= kThumb;
                prop.SliderThumb = PropertySliderThumb::Rect;
                prop.HasExplicitThumb = true;
            }
            else if (val == "Image")
            {
                seenMask |= kThumb;
                prop.SliderThumb = PropertySliderThumb::Image;
                prop.HasExplicitThumb = true;
            }
            else
            {
                AddError(diags, file, line, "unknown Thumb shape '" + val + "' (expected Pill, Circle, Rect, or Image)");
            }
        }
        else if (key == "Checkbox")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "Checkbox does not accept a value");
            else if (seenMask & kCheckbox)
                AddError(diags, file, line, "duplicate Checkbox specifier");
            else
            {
                seenMask |= kCheckbox;
                prop.BoolStyle = PropertyBoolStyle::Checkbox;
            }
        }
        else
        {
            AddError(diags, file, line, "unknown TE_PROPERTY specifier '" + tok + "'");
        }
    }
}

inline void ValidatePropertyFinal(ReflectedProperty &prop, const std::string &file, int line,
                                  std::vector<ParseDiagnostic> &diags)
{
    using namespace ValidatorDetail;

    if (prop.IsConst)
        prop.Editability = PropertyEditability::ReadOnly;

    std::string catErr;
    if (!ValidateCategoryPath(prop.Category, catErr))
        AddError(diags, file, line, catErr);

    if (prop.EditConditionHides && prop.EditCondition.empty())
        AddError(diags, file, line, "EditConditionHides requires EditCondition = \"...\"");

    if (prop.RepType != PropertyRepType::None && prop.IsStatic)
        AddError(diags, file, line, "static property '" + prop.Name + "' cannot be replicated");

    if (prop.RepMethod != PropertyRepMethod::Everyone && prop.RepType == PropertyRepType::None)
        AddError(diags, file, line,
                 "Replication method (RepOwnerOnly/SimulatedOnly/ServerOnly) requires Replicated or OnRep");

    if (prop.InitialOnly && (prop.RepType == PropertyRepType::None || prop.RepMethod == PropertyRepMethod::ServerOnly))
        AddError(diags, file, line, "InitialOnly requires Replicated/OnRep and cannot be combined with ServerOnly");

    if (prop.ExplicitReliability &&
        (prop.RepType == PropertyRepType::None || prop.RepMethod == PropertyRepMethod::ServerOnly))
        AddError(diags, file, line,
                 "Reliable/Unreliable requires Replicated/OnRep and cannot be combined with ServerOnly");

    // UI Metadata (ClampMin / ClampMax / Slider / Thumb / Checkbox) validation
    const bool hasNumericUI = prop.HasClampMin || prop.HasClampMax || prop.SliderType != PropertySliderType::None ||
                              prop.HasExplicitThumb;
    const bool hasCheckbox = (prop.BoolStyle == PropertyBoolStyle::Checkbox);

    if (hasCheckbox && hasNumericUI)
        AddError(diags, file, line, "Checkbox cannot be combined with ClampMin, ClampMax, Slider, or Thumb");

    if (prop.HasClampMin && prop.HasClampMax && prop.ClampMin > prop.ClampMax)
        AddError(diags, file, line, "ClampMin cannot exceed ClampMax on property '" + prop.Name + "'");

    if (prop.SliderType != PropertySliderType::None && (!prop.HasClampMin || !prop.HasClampMax))
        AddError(diags, file, line, "Slider requires both ClampMin and ClampMax on property '" + prop.Name + "'");

    if (prop.HasExplicitThumb && prop.SliderType == PropertySliderType::None)
        AddError(diags, file, line, "Thumb requires Slider = <type> on property '" + prop.Name + "'");

    if (hasCheckbox || hasNumericUI)
    {
        const KnownCppScalarKind kind = ClassifyKnownCppScalarType(prop.Type);
        if (hasCheckbox && kind != KnownCppScalarKind::Bool && kind != KnownCppScalarKind::Unknown)
        {
            AddError(diags, file, line,
                     "Checkbox specifier on '" + prop.Name + "' is only valid on 'bool' properties (found '" +
                         prop.Type + "')");
        }
        if (hasNumericUI)
        {
            if (kind == KnownCppScalarKind::Bool || kind == KnownCppScalarKind::KnownNonScalar)
            {
                AddError(diags, file, line,
                         "ClampMin/ClampMax/Slider/Thumb specifiers on '" + prop.Name +
                             "' are only valid on numeric scalar properties (found '" + prop.Type + "')");
            }
            if (kind == KnownCppScalarKind::UnsignedInt)
            {
                if ((prop.HasClampMin && prop.ClampMin < 0.0) || (prop.HasClampMax && prop.ClampMax < 0.0))
                {
                    AddError(diags, file, line,
                             "ClampMin/ClampMax cannot be negative on unsigned integer property '" + prop.Name + "' (" +
                                 prop.Type + ")");
                }
            }
            if (kind == KnownCppScalarKind::SignedInt || kind == KnownCppScalarKind::UnsignedInt)
            {
                if ((prop.HasClampMin && std::floor(prop.ClampMin) != prop.ClampMin) ||
                    (prop.HasClampMax && std::floor(prop.ClampMax) != prop.ClampMax))
                {
                    AddError(diags, file, line,
                             "ClampMin/ClampMax must be whole integers on integral property '" + prop.Name + "' (" +
                                 prop.Type + ")");
                }
            }
        }
    }
}

inline void ParseAndValidateFunctionArgs(const std::vector<std::string> &args, ReflectedFunction &fn,
                                         const std::string &file, int line, std::vector<ParseDiagnostic> &diags)
{
    using namespace ValidatorDetail;

    uint32_t seenMask = 0;
    constexpr uint32_t kDisplayName = 1u << 0;
    constexpr uint32_t kTooltip = 1u << 1;
    constexpr uint32_t kCategory = 1u << 2;
    constexpr uint32_t kPure = 1u << 3;
    constexpr uint32_t kMultiOut = 1u << 4;
    constexpr uint32_t kAsync = 1u << 5;
    constexpr uint32_t kCallWire = 1u << 6;
    constexpr uint32_t kReliability = 1u << 7;
    constexpr uint32_t kAuthorityGuard = 1u << 8;
    constexpr uint32_t kCallInEditor = 1u << 9;

    for (const auto &raw : args)
    {
        std::string tok = TrimStr(raw);
        if (tok.empty())
            continue;

        size_t eq = tok.find('=');
        std::string key = (eq != std::string::npos) ? TrimStr(tok.substr(0, eq)) : tok;
        std::string val = (eq != std::string::npos) ? UnquoteStr(tok.substr(eq + 1)) : "";

        if (key == "Public" || key == "Protected" || key == "Private" || key == "Static")
        {
            AddError(diags, file, line,
                     "'" + key + "' is inferred from C++ declaration syntax and cannot be specified in TE_FUNCTION");
            continue;
        }

        if (key == "DisplayName")
        {
            if (eq == std::string::npos)
                AddError(diags, file, line, "DisplayName requires '= \"...\"'");
            else if (seenMask & kDisplayName)
                AddError(diags, file, line, "duplicate DisplayName specifier");
            else
            {
                seenMask |= kDisplayName;
                fn.DisplayName = val;
            }
        }
        else if (key == "Tooltip")
        {
            if (eq == std::string::npos)
                AddError(diags, file, line, "Tooltip requires '= \"...\"'");
            else if (seenMask & kTooltip)
                AddError(diags, file, line, "duplicate Tooltip specifier");
            else
            {
                seenMask |= kTooltip;
                fn.Tooltip = val;
            }
        }
        else if (key == "Category")
        {
            if (eq == std::string::npos)
                AddError(diags, file, line, "Category requires '= \"...\"'");
            else if (seenMask & kCategory)
                AddError(diags, file, line, "duplicate Category specifier");
            else
            {
                seenMask |= kCategory;
                fn.Category = val;
            }
        }
        else if (key == "Pure")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "Pure does not accept a value");
            else if (seenMask & kPure)
                AddError(diags, file, line, "duplicate Pure specifier");
            else
            {
                seenMask |= kPure;
                fn.IsPure = true;
            }
        }
        else if (key == "MultiOut")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "MultiOut does not accept a value");
            else if (seenMask & kMultiOut)
                AddError(diags, file, line, "duplicate MultiOut specifier");
            else
            {
                seenMask |= kMultiOut;
                fn.IsMultiOut = true;
            }
        }
        else if (key == "Async")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "Async does not accept a value");
            else if (seenMask & kAsync)
                AddError(diags, file, line, "duplicate Async specifier");
            else
            {
                seenMask |= kAsync;
                fn.IsAsync = true;
            }
        }
        else if (key == "CallInEditor")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "CallInEditor does not accept a value");
            else if (seenMask & kCallInEditor)
                AddError(diags, file, line, "duplicate CallInEditor specifier");
            else
            {
                seenMask |= kCallInEditor;
                fn.IsCallInEditor = true;
            }
        }
        else if (key == "Server" || key == "Client" || key == "Multicast")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "'" + key + "' does not accept a value");
            else if (seenMask & kCallWire)
                AddError(diags, file, line, "conflicting or duplicate RPC Call Wire (Server / Client / Multicast)");
            else
            {
                seenMask |= kCallWire;
                if (key == "Server")
                    fn.CallWire = FunctionCallWire::Server;
                else if (key == "Client")
                    fn.CallWire = FunctionCallWire::Client;
                else
                    fn.CallWire = FunctionCallWire::Multicast;
            }
        }
        else if (key == "Reliable" || key == "Unreliable")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "'" + key + "' does not accept a value");
            else if (seenMask & kReliability)
                AddError(diags, file, line, "conflicting or duplicate Reliability specifier (Reliable vs Unreliable)");
            else
            {
                seenMask |= kReliability;
                fn.ExplicitReliability = true;
                fn.Reliability = (key == "Unreliable") ? NetReliability::Unreliable : NetReliability::Reliable;
            }
        }
        else if (key == "ServerOnly" || key == "LocalOnly")
        {
            if (eq != std::string::npos)
                AddError(diags, file, line, "'" + key + "' does not accept a value");
            else if (seenMask & kAuthorityGuard)
                AddError(diags, file, line, "conflicting or duplicate Authority Guard (ServerOnly vs LocalOnly)");
            else
            {
                seenMask |= kAuthorityGuard;
                fn.AuthorityGuard =
                    (key == "ServerOnly") ? FunctionAuthorityGuard::ServerOnly : FunctionAuthorityGuard::LocalOnly;
            }
        }
        else
        {
            AddError(diags, file, line, "unknown TE_FUNCTION specifier '" + tok + "'");
        }
    }
}

inline void ValidateFunctionFinal(ReflectedFunction &fn, const std::string &file, int line,
                                  std::vector<ParseDiagnostic> &diags)
{
    using namespace ValidatorDetail;

    std::string catErr;
    if (!ValidateCategoryPath(fn.Category, catErr))
        AddError(diags, file, line, catErr);

    if (fn.IsPure && (fn.IsMultiOut || fn.IsAsync))
        AddError(diags, file, line, "Pure cannot be combined with MultiOut or Async");

    if (fn.CallWire != FunctionCallWire::Unset)
    {
        if (fn.IsStatic)
            AddError(diags, file, line, "static function '" + fn.Name + "' cannot be an RPC (Server/Client/Multicast)");
        if (fn.IsPure)
            AddError(diags, file, line, "Pure function '" + fn.Name + "' cannot be an RPC (Server/Client/Multicast)");
        if (fn.IsMultiOut || fn.IsAsync)
            AddError(diags, file, line,
                     "MultiOut and Async cannot be combined with RPCs (Server/Client/Multicast)");
    }
    else if (fn.ExplicitReliability)
    {
        AddError(diags, file, line, "Reliable/Unreliable requires an RPC Call Wire (Server, Client, or Multicast)");
    }

    if (fn.AuthorityGuard == FunctionAuthorityGuard::ServerOnly &&
        (fn.CallWire == FunctionCallWire::Client || fn.CallWire == FunctionCallWire::Multicast))
        AddError(diags, file, line, "ServerOnly cannot be combined with Client or Multicast");

    if (fn.AuthorityGuard == FunctionAuthorityGuard::LocalOnly &&
        (fn.CallWire == FunctionCallWire::Server || fn.CallWire == FunctionCallWire::Multicast))
        AddError(diags, file, line, "LocalOnly cannot be combined with Server or Multicast");

    if (fn.IsCallInEditor)
    {
        if (fn.IsStatic)
            AddError(diags, file, line, "static function '" + fn.Name + "' cannot be marked CallInEditor");
        if (fn.HasParams)
            AddError(diags, file, line, "CallInEditor function '" + fn.Name + "' must take zero parameters");
        if (fn.CallWire != FunctionCallWire::Unset)
            AddError(diags, file, line, "CallInEditor cannot be combined with RPCs (Server/Client/Multicast)");
        if (fn.IsAsync)
            AddError(diags, file, line, "CallInEditor cannot be combined with Async");
    }
}
} // namespace TEHT
