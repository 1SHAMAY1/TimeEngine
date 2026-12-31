#include "TEHTCodegen.hpp"
#include "TEHTCache.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>

namespace TEHT
{
namespace
{
std::string EscapeStr(const std::string &s)
{
    std::string out;
    out.reserve(s.size());
    for (char c : s)
    {
        if (c == '\\')
            out += "\\\\";
        else if (c == '"')
            out += "\\\"";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            out += "\\r";
        else if (c == '\t')
            out += "\\t";
        else
            out.push_back(c);
    }
    return out;
}

uint32_t BuildPropFlagMask(const ReflectedProperty &p)
{
    // Emitted as symbolic expressions in EmitProperty; helper used for ComponentRegistry flags too.
    (void)p;
    return 0;
}

std::string BuildPropFlagsExpr(const ReflectedProperty &p)
{
    const bool readOnly = (p.Editability == PropertyEditability::ReadOnly) || p.IsConst;
    std::string expr =
        readOnly ? "(TEProp_ReadOnly | TEProp_ScriptReadOnly)" : "(TEProp_EditAnywhere | TEProp_ScriptReadWrite)";
    if (p.Persistence == PropertyPersistence::Transient)
        expr += " | TEProp_Transient";
    else if (p.Persistence == PropertyPersistence::Config)
        expr += " | TEProp_Config";
    if (p.RepType == PropertyRepType::Replicated)
        expr += " | TEProp_Replicated";
    else if (p.RepType == PropertyRepType::OnRep)
        expr += " | TEProp_Replicated | TEProp_OnRep";
    if (p.RepMethod == PropertyRepMethod::RepOwnerOnly)
        expr += " | TEProp_OwnerOnly";
    else if (p.RepMethod == PropertyRepMethod::SimulatedOnly)
        expr += " | TEProp_SkipOwner";
    else if (p.RepMethod == PropertyRepMethod::ServerOnly)
        expr += " | TEProp_ServerOnly";
    if (p.InitialOnly)
        expr += " | TEProp_InitialOnly";
    if (p.Reliability == NetReliability::Unreliable)
        expr += " | TEProp_Unreliable";
    return expr;
}

const char *SliderTypeEnumExpr(PropertySliderType sliderType)
{
    switch (sliderType)
    {
    case PropertySliderType::None:
        return "TEPropertySliderType::None";
    case PropertySliderType::Overlay:
        return "TEPropertySliderType::Overlay";
    case PropertySliderType::LabelLeft:
        return "TEPropertySliderType::LabelLeft";
    case PropertySliderType::LabelRight:
        return "TEPropertySliderType::LabelRight";
    case PropertySliderType::LabelAbove:
        return "TEPropertySliderType::LabelAbove";
    case PropertySliderType::Bare:
        return "TEPropertySliderType::Bare";
    }
    return "TEPropertySliderType::None";
}

const char *SliderThumbEnumExpr(PropertySliderThumb thumb)
{
    switch (thumb)
    {
    case PropertySliderThumb::Pill:
        return "TEPropertySliderThumb::Pill";
    case PropertySliderThumb::Circle:
        return "TEPropertySliderThumb::Circle";
    case PropertySliderThumb::Rect:
        return "TEPropertySliderThumb::Rect";
    case PropertySliderThumb::Image:
        return "TEPropertySliderThumb::Image";
    }
    return "TEPropertySliderThumb::Pill";
}

std::string FormatDoubleLiteral(double v)
{
    std::ostringstream ss;
    ss << std::setprecision(17) << v;
    std::string out = ss.str();
    if (out.find('.') == std::string::npos && out.find('e') == std::string::npos && out.find('E') == std::string::npos)
        out += ".0";
    return out;
}

void EmitProperty(std::ostringstream &out, const std::string &ownerName, const ReflectedProperty &p,
                  const char *targetVar)
{
    const std::string flagsExpr = BuildPropFlagsExpr(p);
    const bool readOnly = (p.Editability == PropertyEditability::ReadOnly) || p.IsConst;
    const bool hasNumericUI = p.HasClampMin || p.HasClampMax || p.SliderType != PropertySliderType::None ||
                              p.HasExplicitThumb;
    const bool hasCheckbox = (p.BoolStyle == PropertyBoolStyle::Checkbox);

    out << "        {\n";
    // Layer 2: True C++ compiler static_assert type checks (catches typedef/using aliases too)
    if (hasCheckbox)
    {
        out << "            static_assert(TEIsReflectedBool_v<decltype(" << ownerName << "::" << p.Name
            << ")>, \"TE_PROPERTY(Checkbox) on " << ownerName << "::" << p.Name
            << " requires a bool member.\");\n";
    }
    if (hasNumericUI)
    {
        out << "            static_assert(TEIsReflectedNumeric_v<decltype(" << ownerName << "::" << p.Name
            << ")>, \"TE_PROPERTY(ClampMin/ClampMax/Slider/Thumb) on " << ownerName << "::" << p.Name
            << " requires a numeric scalar member (int/uint/float/double, not bool).\");\n";
        if ((p.HasClampMin && p.ClampMin < 0.0) || (p.HasClampMax && p.ClampMax < 0.0))
        {
            out << "            static_assert(!TEIsUnsigned_v<TERemoveCV_t<decltype(" << ownerName << "::" << p.Name
                << ")>>, \"TE_PROPERTY(ClampMin/ClampMax) on " << ownerName << "::" << p.Name
                << " cannot use negative bounds on an unsigned integer member.\");\n";
        }
        if ((p.HasClampMin && std::floor(p.ClampMin) != p.ClampMin) ||
            (p.HasClampMax && std::floor(p.ClampMax) != p.ClampMax))
        {
            out << "            static_assert(!TEIsIntegral_v<TERemoveCV_t<decltype(" << ownerName << "::" << p.Name
                << ")>>, \"TE_PROPERTY(ClampMin/ClampMax) on " << ownerName << "::" << p.Name
                << " cannot use fractional bounds on an integral member.\");\n";
        }
    }

    if (p.IsStatic)
    {
        out << "            TEProperty prop = TEProperty::MakeNative(\"" << p.Name << "\", \"" << p.Type
            << "\", 0, sizeof(" << p.Type << "), &TEPropertyStringCodec<" << p.Type << ">::ToStringAt, ";
        if (readOnly)
            out << "nullptr";
        else
            out << "&TEPropertyStringCodec<" << p.Type << ">::FromStringAt";
        out << ", const_cast<void *>(static_cast<const void *>(&" << ownerName << "::" << p.Name << ")));\n";
    }
    else
    {
        out << "            TEProperty prop = TEProperty::MakeNative(\"" << p.Name << "\", \"" << p.Type
            << "\", offsetof(" << ownerName << ", " << p.Name << "), sizeof(" << p.Type
            << "), &TEPropertyStringCodec<" << p.Type << ">::ToStringAt, ";
        if (p.IsConst)
            out << "nullptr";
        else
            out << "&TEPropertyStringCodec<" << p.Type << ">::FromStringAt";
        out << ");\n";
    }

    if (!p.DisplayName.empty() && p.DisplayName != p.Name)
        out << "            prop.SetDisplayName(\"" << EscapeStr(p.DisplayName) << "\");\n";
    if (!p.Category.empty())
        out << "            prop.SetCategory(\"" << EscapeStr(p.Category) << "\");\n";
    if (p.IsStatic)
        out << "            prop.SetModifiers(TEMemberModifiers::Public(true));\n";
    if (flagsExpr != "(TEProp_EditAnywhere | TEProp_ScriptReadWrite)")
        out << "            prop.SetFlags(" << flagsExpr << ");\n";
    if (!p.Tooltip.empty())
        out << "            prop.SetTooltip(\"" << EscapeStr(p.Tooltip) << "\");\n";
    if (!p.OnRepFunc.empty())
        out << "            prop.SetOnRepFunc(\"" << EscapeStr(p.OnRepFunc) << "\");\n";
    if (!p.EditCondition.empty())
        out << "            prop.SetEditConditionExpr(\"" << EscapeStr(p.EditCondition) << "\", "
            << (p.EditConditionHides ? "true" : "false") << ");\n";
    if (p.HasClampMin || p.HasClampMax)
    {
        out << "            prop.SetClampRange(" << (p.HasClampMin ? "true" : "false") << ", "
            << FormatDoubleLiteral(p.HasClampMin ? p.ClampMin : 0.0) << ", " << (p.HasClampMax ? "true" : "false")
            << ", " << FormatDoubleLiteral(p.HasClampMax ? p.ClampMax : 0.0) << ");\n";
    }
    if (p.SliderType != PropertySliderType::None || p.HasExplicitThumb)
    {
        out << "            prop.SetSliderStyle(" << SliderTypeEnumExpr(p.SliderType) << ", "
            << SliderThumbEnumExpr(p.SliderThumb) << ", " << (p.HasExplicitThumb ? "true" : "false") << ");\n";
    }
    if (hasCheckbox)
        out << "            prop.SetBoolStyle(TEPropertyBoolStyle::Checkbox);\n";
    out << "            " << targetVar << ".AddProperty(TEMove(prop));\n";
    out << "        }\n";
}

void EmitFunction(std::ostringstream &out, const std::string &ownerName, const ReflectedFunction &f)
{
    out << "        {\n";
    out << "            TEFunctionDesc methodDesc = ::MakeFunctionDesc(\"" << f.Name << "\", &" << ownerName
        << "::" << f.Name << ", TEFunc_ScriptCallable);\n";
    if (f.IsStatic)
        out << "            methodDesc.Modifiers = TEMemberModifiers::Public(true);\n";
    if (!f.DisplayName.empty() && f.DisplayName != f.Name)
        out << "            methodDesc.DisplayName = \"" << EscapeStr(f.DisplayName) << "\";\n";
    if (!f.Category.empty())
        out << "            methodDesc.Category = \"" << EscapeStr(f.Category) << "\";\n";
    if (!f.Tooltip.empty())
        out << "            methodDesc.SetTooltip(\"" << EscapeStr(f.Tooltip) << "\");\n";

    uint8_t execBits = 0;
    if (f.IsPure || f.IsConst)
        execBits |= 1u << 0;
    if (f.IsMultiOut)
        execBits |= 1u << 1;
    if (f.IsAsync)
        execBits |= 1u << 2;
    if (f.IsCallInEditor)
        execBits |= 1u << 3;
    if (execBits != 0)
        out << "            methodDesc.ExecFlags = " << static_cast<int>(execBits) << ";\n";

    uint8_t netBits = static_cast<uint8_t>(f.CallWire) & 0x03u;
    if (f.Reliability == NetReliability::Unreliable)
        netBits |= (1u << 2);
    netBits |= static_cast<uint8_t>((static_cast<uint8_t>(f.AuthorityGuard) & 0x03u) << 3);
    if (netBits != 0)
        out << "            methodDesc.Net = TEFunctionNetConfig(" << static_cast<int>(netBits) << ");\n";
    if (execBits != 0 || netBits != 0)
        out << "            methodDesc.SyncFlagsFromSpec();\n";

    if (f.IsStatic)
    {
        out << "            TEFunctionDesc globalDesc = methodDesc;\n";
        out << "            globalDesc.Name = \"" << ownerName << "." << f.Name << "\";\n";
        out << "            reflReg.RegisterFunctionDesc(globalDesc);\n";
    }
    out << "            cls.AddMethod(TEMove(methodDesc));\n";
    out << "        }\n";
}
} // namespace

std::string EmitHeaderUnitCpp(const HeaderReflectionUnit &unit)
{
    std::ostringstream out;
    out << "// Auto-generated by TEHT (TimeEngine Header Tool). Do not edit manually.\n";
    out << "#include \"PreRequisites.h\"\n";
    out << "#include \"Reflection/TEReflection.hpp\"\n";
    bool hasAnyComponent = false;
    for (const auto &c : unit.Classes)
    {
        if (c.IsComponent)
        {
            hasAnyComponent = true;
            break;
        }
    }
    if (hasAnyComponent)
        out << "#include \"ComponentRegistry.hpp\"\n";
    out << "#include \"" << unit.HeaderInclude << "\"\n\n";

    for (const auto &c : unit.Classes)
    {
        out << "struct TEHT_" << c.Name << "_Reflector\n{\n";
        out << "    TEHT_" << c.Name << "_Reflector()\n    {\n";
        out << "        auto &reflReg = TEReflectionRegistry::Get();\n";
        if (c.IsStruct)
        {
            out << "        TEStruct st(\"" << c.Name << "\", \"" << c.ParentName << "\", sizeof(" << c.Name
                << "), TETypeSource::Native);\n";
            if (c.Properties.size() > 1)
                out << "        st.ReserveProperties(" << c.Properties.size() << ");\n";
            for (const auto &p : c.Properties)
                EmitProperty(out, c.Name, p, "st");
            out << "        reflReg.RegisterStruct(st);\n";
        }
        else
        {
            out << "        TEClass cls(\"" << c.Name << "\", \"" << c.ParentName << "\", sizeof(" << c.Name
                << "), nullptr);\n";
            if (c.Properties.size() > 1)
                out << "        cls.ReserveProperties(" << c.Properties.size() << ");\n";
            if (c.Functions.size() > 1)
                out << "        cls.ReserveMethods(" << c.Functions.size() << ");\n";
            for (const auto &p : c.Properties)
                EmitProperty(out, c.Name, p, "cls");
            for (const auto &f : c.Functions)
                EmitFunction(out, c.Name, f);
            out << "        reflReg.RegisterType(cls);\n";
            if (c.IsComponent)
            {
                const std::string dispName = c.DisplayName.empty() ? c.Name : c.DisplayName;
                out << "        auto &compReg = ComponentRegistry::Get();\n";
                out << "        compReg.RegisterComponent<" << c.Name << ">(\"" << c.Name << "\", \"" << dispName
                    << "\");\n";
                if (!c.Category.empty())
                    out << "        compReg.SetComponentCategory(\"" << c.Name << "\", \"" << c.Category << "\");\n";
                if (!c.IconKey.empty())
                    out << "        compReg.SetComponentIconKey(\"" << c.Name << "\", \"" << EscapeStr(c.IconKey)
                        << "\");\n";
                if (c.IsInternal)
                    out << "        compReg.MarkInternal(\"" << c.Name << "\");\n";

                auto emitCompProps = [&](const std::vector<ReflectedProperty> &props)
                {
                    for (const auto &p : props)
                    {
                        if (p.IsStatic)
                            continue;
                        const std::string pDisp = p.DisplayName.empty() ? p.Name : p.DisplayName;
                        out << "        compReg.RegisterProperty<" << c.Name << ", " << p.Type << ">(\"" << c.Name
                            << "\", \"" << p.Name << "\", \"" << EscapeStr(pDisp) << "\", \"" << p.Type << "\", &"
                            << c.Name << "::" << p.Name << ", nullptr, " << BuildPropFlagsExpr(p) << ");\n";
                    }
                };

                // Register own properties first, then any inherited properties from base classes in the same header.
                emitCompProps(c.Properties);
                std::string parent = c.ParentName;
                int guard = 0;
                while (!parent.empty() && guard++ < 8)
                {
                    const ReflectedClass *parentCls = nullptr;
                    for (const auto &cand : unit.Classes)
                    {
                        if (cand.Name == parent)
                        {
                            parentCls = &cand;
                            break;
                        }
                    }
                    if (!parentCls)
                        break;
                    emitCompProps(parentCls->Properties);
                    parent = parentCls->ParentName;
                }
            }
        }
        out << "    }\n};\n";
        out << "static TEHT_" << c.Name << "_Reflector s_TEHT_" << c.Name << "_Instance;\n\n";
    }

    for (const auto &e : unit.Enums)
    {
        out << "struct TEHT_" << e.Name << "_EnumReflector\n{\n";
        out << "    TEHT_" << e.Name << "_EnumReflector()\n    {\n";
        out << "        TEReflectedEnum en(\"" << e.Name << "\", TETypeSource::Native);\n";
        if (e.IsBitmask)
            out << "        en.IsBitmask = true;\n";
        for (const auto &v : e.Values)
        {
            out << "        en.AddEntry(\"" << v.Name << "\", static_cast<int64_t>(" << e.Name << "::" << v.Name
                << "), \"" << v.Name << "\");\n";
        }
        out << "        TEReflectionRegistry::Get().RegisterEnum(en);\n";
        out << "    }\n};\n";
        out << "static TEHT_" << e.Name << "_EnumReflector s_TEHT_" << e.Name << "_Instance;\n\n";
    }

    return out.str();
}

bool WriteFileIfChanged(const fs::path &path, const std::string &content)
{
    std::error_code ec;
    if (fs::exists(path, ec) && ReadWholeFile(path) == content)
        return false;
    fs::create_directories(path.parent_path(), ec);
    std::ofstream out(path, std::ios::trunc | std::ios::binary);
    out << content;
    return true;
}

void WriteModuleManifest(const TEHTConfig &cfg, const std::vector<std::string> &relativeUnitPaths)
{
    std::vector<std::string> sorted = relativeUnitPaths;
    std::sort(sorted.begin(), sorted.end());

    std::ostringstream out;
    out << "// Auto-generated module manifest by TEHT (TimeEngine Header Tool). Do not edit manually.\n";
    out << "// Includes one organized .gen.cpp file per reflected header.\n";
    out << "#include \"PreRequisites.h\"\n";
    out << "#include \"Reflection/TEReflection.hpp\"\n\n";
    for (const auto &rel : sorted)
    {
        out << "#include \"" << cfg.ModuleName << "/" << rel << "\"\n";
    }

    out << "\n#ifdef TE_PLATFORM_WINDOWS\n";
    out << "#define TEHT_MODULE_EXPORT extern \"C\" __declspec(dllexport)\n";
    out << "#else\n";
    out << "#define TEHT_MODULE_EXPORT extern \"C\" __attribute__((visibility(\"default\")))\n";
    out << "#endif\n\n";
    out << "TEHT_MODULE_EXPORT void TEHT_UnregisterModule_" << cfg.ModuleName << "()\n";
    out << "{\n";
    out << "    TEReflectionRegistry::Get().UnregisterByOwner(\"" << cfg.ModuleName << "\");\n";
    out << "}\n";

    const fs::path manifestPath = cfg.OutputDir / (cfg.ModuleName + ".gen.cpp");
    WriteFileIfChanged(manifestPath, out.str());
}

void PruneStaleGeneratedFiles(const fs::path &moduleOutDir, const std::unordered_set<std::string> &validRelPaths)
{
    std::error_code ec;
    if (!fs::exists(moduleOutDir, ec))
        return;

    std::vector<fs::path> toRemove;
    for (const auto &entry : fs::recursive_directory_iterator(moduleOutDir, ec))
    {
        if (!entry.is_regular_file(ec))
            continue;
        if (entry.path().extension() != ".cpp")
            continue;
        const std::string rel = NormalizeSlashes(fs::relative(entry.path(), moduleOutDir, ec).string());
        if (validRelPaths.find(rel) == validRelPaths.end())
            toRemove.push_back(entry.path());
    }
    for (const auto &p : toRemove)
        fs::remove(p, ec);
}
} // namespace TEHT
