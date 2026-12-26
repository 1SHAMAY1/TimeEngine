#include "SkeletalDataAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

static AssetTypeDescriptor MakeSkeletal2DDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "SkeletalData";
    desc.OwnerModule = "Skeletal2DPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<SkeletalDataAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Plugins/Experimental/Skeletal2DPlugin/Resources/Icons/PluginIcon.png";
    desc.DefaultHoverDescription = "TimeEngine Native 2D Skeletal Animation & Rig (.teasset)";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<SkeletalDataAsset>();
        if (!asset->LoadFromFile(path))
            return false;
        w.SetPayloadRef<SkeletalDataAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<SkeletalDataAsset>(h);
        return asset && asset->SaveToFile(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<SkeletalDataAsset>(src);
        if (!srcAsset)
            return false;
        w.SetPayloadRef<SkeletalDataAsset>(dst, srcAsset->Clone());
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<SkeletalDataAsset>();
        asset->SetName(name.IsEmpty() ? "NewSkeleton" : name);
        w.SetPayloadRef<SkeletalDataAsset>(h, asset);
        return true;
    };
    desc.OnContentBrowserCreateFn = [](AssetWorld &w, AssetHandle h, const TEString &path)
    {
        auto asset = w.GetPayloadRef<SkeletalDataAsset>(h);
        if (!asset)
        {
            asset = CreateRef<SkeletalDataAsset>();
            w.SetPayloadRef<SkeletalDataAsset>(h, asset);
        }
        asset->OnContentBrowserCreate(path);
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(SkeletalData, MakeSkeletal2DDescriptor())

namespace
{
static TEString EscapeJsonString(const TEString &s)
{
    TEString out;
    for (size_t i = 0; i < s.Length(); ++i)
    {
        char c = s[i];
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
            out += c;
    }
    return out;
}

static const char *CurveToString(EasingCurve curve)
{
    switch (curve)
    {
    case EasingCurve::EaseIn:
        return "easeIn";
    case EasingCurve::EaseOut:
        return "easeOut";
    case EasingCurve::EaseInOut:
        return "easeInOut";
    case EasingCurve::Stepped:
        return "stepped";
    case EasingCurve::Linear:
    default:
        return "linear";
    }
}

static EasingCurve StringToCurve(const TEString &s)
{
    if (s == "easeIn")
        return EasingCurve::EaseIn;
    if (s == "easeOut")
        return EasingCurve::EaseOut;
    if (s == "easeInOut")
        return EasingCurve::EaseInOut;
    if (s == "stepped")
        return EasingCurve::Stepped;
    return EasingCurve::Linear;
}

// Minimal self-contained JSON DOM using only TimeEngine standalone types
enum class MiniJsonType
{
    Null,
    Bool,
    Number,
    String,
    Array,
    Object
};

struct MiniJsonValue
{
    MiniJsonType Type = MiniJsonType::Null;
    bool BoolVal = false;
    double NumVal = 0.0;
    TEString StrVal;
    TEArray<MiniJsonValue> ArrVal;
    TEMap<TEString, TERef<MiniJsonValue>> ObjVal;

    const MiniJsonValue *Get(const char *key) const
    {
        if (Type != MiniJsonType::Object)
            return nullptr;
        const auto *found = ObjVal.Find(TEString(key));
        return found ? found->get() : nullptr;
    }

    TEString AsString(const char *def = "") const { return (Type == MiniJsonType::String) ? StrVal : TEString(def); }

    double AsNumber(double def = 0.0) const { return (Type == MiniJsonType::Number) ? NumVal : def; }

    float AsFloat(float def = 0.0f) const { return TECast<float>(AsNumber(def)); }
    int AsInt(int def = 0) const { return TECast<int>(AsNumber(def)); }
    bool AsBool(bool def = false) const { return (Type == MiniJsonType::Bool) ? BoolVal : def; }
};

class MiniJsonParser
{
public:
    explicit MiniJsonParser(const TEString &src) : m_Src(src.c_str()), m_Len(src.Length()) {}

    bool Parse(MiniJsonValue &outRoot)
    {
        SkipWhitespace();
        return ParseValue(outRoot);
    }

private:
    void SkipWhitespace()
    {
        while (m_Pos < m_Len)
        {
            char c = m_Src[m_Pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n')
                ++m_Pos;
            else
                break;
        }
    }

    bool ParseValue(MiniJsonValue &out)
    {
        SkipWhitespace();
        if (m_Pos >= m_Len)
            return false;

        char c = m_Src[m_Pos];
        if (c == '{')
            return ParseObject(out);
        if (c == '[')
            return ParseArray(out);
        if (c == '"')
        {
            out.Type = MiniJsonType::String;
            return ParseString(out.StrVal);
        }
        if (c == 't' && m_Pos + 4 <= m_Len && m_Src[m_Pos + 1] == 'r' && m_Src[m_Pos + 2] == 'u' &&
            m_Src[m_Pos + 3] == 'e')
        {
            out.Type = MiniJsonType::Bool;
            out.BoolVal = true;
            m_Pos += 4;
            return true;
        }
        if (c == 'f' && m_Pos + 5 <= m_Len && m_Src[m_Pos + 1] == 'a' && m_Src[m_Pos + 2] == 'l' &&
            m_Src[m_Pos + 3] == 's' && m_Src[m_Pos + 4] == 'e')
        {
            out.Type = MiniJsonType::Bool;
            out.BoolVal = false;
            m_Pos += 5;
            return true;
        }
        if (c == 'n' && m_Pos + 4 <= m_Len && m_Src[m_Pos + 1] == 'u' && m_Src[m_Pos + 2] == 'l' &&
            m_Src[m_Pos + 3] == 'l')
        {
            out.Type = MiniJsonType::Null;
            m_Pos += 4;
            return true;
        }
        if (c == '-' || (c >= '0' && c <= '9'))
            return ParseNumber(out);
        return false;
    }

    bool ParseString(TEString &out)
    {
        if (m_Pos >= m_Len || m_Src[m_Pos] != '"')
            return false;
        ++m_Pos;
        out.Clear();
        while (m_Pos < m_Len)
        {
            char c = m_Src[m_Pos++];
            if (c == '"')
                return true;
            if (c == '\\' && m_Pos < m_Len)
            {
                char esc = m_Src[m_Pos++];
                if (esc == 'n')
                    out += '\n';
                else if (esc == 'r')
                    out += '\r';
                else if (esc == 't')
                    out += '\t';
                else
                    out += esc;
            }
            else
            {
                out += c;
            }
        }
        return false;
    }

    bool ParseNumber(MiniJsonValue &out)
    {
        size_t start = m_Pos;
        if (m_Src[m_Pos] == '-')
            ++m_Pos;
        while (m_Pos < m_Len && m_Src[m_Pos] >= '0' && m_Src[m_Pos] <= '9')
            ++m_Pos;
        if (m_Pos < m_Len && m_Src[m_Pos] == '.')
        {
            ++m_Pos;
            while (m_Pos < m_Len && m_Src[m_Pos] >= '0' && m_Src[m_Pos] <= '9')
                ++m_Pos;
        }
        if (m_Pos < m_Len && (m_Src[m_Pos] == 'e' || m_Src[m_Pos] == 'E'))
        {
            ++m_Pos;
            if (m_Pos < m_Len && (m_Src[m_Pos] == '+' || m_Src[m_Pos] == '-'))
                ++m_Pos;
            while (m_Pos < m_Len && m_Src[m_Pos] >= '0' && m_Src[m_Pos] <= '9')
                ++m_Pos;
        }
        if (m_Pos == start)
            return false;
        TEString numStr(m_Src + start, m_Pos - start);
        out.Type = MiniJsonType::Number;
        out.NumVal = ParseDoubleSimple(numStr);
        return true;
    }

    static double ParseDoubleSimple(const TEString &s)
    {
        double val = 0.0;
        size_t i = 0;
        size_t n = s.Length();
        bool neg = false;
        if (i < n && s[i] == '-')
        {
            neg = true;
            ++i;
        }
        while (i < n && s[i] >= '0' && s[i] <= '9')
        {
            val = val * 10.0 + (s[i] - '0');
            ++i;
        }
        if (i < n && s[i] == '.')
        {
            ++i;
            double frac = 0.1;
            while (i < n && s[i] >= '0' && s[i] <= '9')
            {
                val += (s[i] - '0') * frac;
                frac *= 0.1;
                ++i;
            }
        }
        if (i < n && (s[i] == 'e' || s[i] == 'E'))
        {
            ++i;
            bool expNeg = false;
            if (i < n && s[i] == '-')
            {
                expNeg = true;
                ++i;
            }
            else if (i < n && s[i] == '+')
            {
                ++i;
            }
            int exp = 0;
            while (i < n && s[i] >= '0' && s[i] <= '9')
            {
                exp = exp * 10 + (s[i] - '0');
                ++i;
            }
            double mult = 1.0;
            for (int k = 0; k < exp; ++k)
                mult *= 10.0;
            val = expNeg ? (val / mult) : (val * mult);
        }
        return neg ? -val : val;
    }

    bool ParseArray(MiniJsonValue &out)
    {
        out.Type = MiniJsonType::Array;
        ++m_Pos; // '['
        SkipWhitespace();
        if (m_Pos < m_Len && m_Src[m_Pos] == ']')
        {
            ++m_Pos;
            return true;
        }
        while (m_Pos < m_Len)
        {
            MiniJsonValue elem;
            if (!ParseValue(elem))
                return false;
            out.ArrVal.Add(elem);
            SkipWhitespace();
            if (m_Pos < m_Len && m_Src[m_Pos] == ',')
            {
                ++m_Pos;
                continue;
            }
            if (m_Pos < m_Len && m_Src[m_Pos] == ']')
            {
                ++m_Pos;
                return true;
            }
            return false;
        }
        return false;
    }

    bool ParseObject(MiniJsonValue &out)
    {
        out.Type = MiniJsonType::Object;
        ++m_Pos; // '{'
        SkipWhitespace();
        if (m_Pos < m_Len && m_Src[m_Pos] == '}')
        {
            ++m_Pos;
            return true;
        }
        while (m_Pos < m_Len)
        {
            SkipWhitespace();
            TEString key;
            if (!ParseString(key))
                return false;
            SkipWhitespace();
            if (m_Pos >= m_Len || m_Src[m_Pos] != ':')
                return false;
            ++m_Pos;
            MiniJsonValue val;
            if (!ParseValue(val))
                return false;
            out.ObjVal[key] = CreateRef<MiniJsonValue>(val);
            SkipWhitespace();
            if (m_Pos < m_Len && m_Src[m_Pos] == ',')
            {
                ++m_Pos;
                continue;
            }
            if (m_Pos < m_Len && m_Src[m_Pos] == '}')
            {
                ++m_Pos;
                return true;
            }
            return false;
        }
        return false;
    }

private:
    const char *m_Src = nullptr;
    size_t m_Len = 0;
    size_t m_Pos = 0;
};

static void WriteColorJson(TEString &json, const TEColor &c)
{
    json += "[" + TEString::FromFloat(c.r, 3) + ", " + TEString::FromFloat(c.g, 3) + ", " +
            TEString::FromFloat(c.b, 3) + ", " + TEString::FromFloat(c.a, 3) + "]";
}

static TEColor ReadColorJson(const MiniJsonValue *v, const TEColor &def = TEColor::White())
{
    if (!v || v->Type != MiniJsonType::Array || v->ArrVal.Num() < 4)
        return def;
    return TEColor(v->ArrVal[0].AsFloat(1.0f), v->ArrVal[1].AsFloat(1.0f), v->ArrVal[2].AsFloat(1.0f),
                   v->ArrVal[3].AsFloat(1.0f));
}

static TEVector2 ReadVec2Json(const MiniJsonValue *v, const TEVector2 &def = TEVector2(0.0f, 0.0f))
{
    if (!v || v->Type != MiniJsonType::Array || v->ArrVal.Num() < 2)
        return def;
    return TEVector2(v->ArrVal[0].AsFloat(def.x), v->ArrVal[1].AsFloat(def.y));
}
} // namespace

SkeletalDataAsset::SkeletalDataAsset() {}

TERef<SkeletalDataAsset> SkeletalDataAsset::Clone() const
{
    auto cloned = CreateRef<SkeletalDataAsset>();
    cloned->m_Name = m_Name;
    cloned->m_SourcePath = m_SourcePath;
    cloned->m_Hierarchy = m_Hierarchy;
    cloned->m_DefaultSkin = m_DefaultSkin;
    cloned->m_IKConstraints = m_IKConstraints;
    cloned->m_Sockets = m_Sockets;
    for (const auto &pair : m_Animations)
    {
        if (pair.second)
            cloned->m_Animations[pair.first] = pair.second->Clone();
    }
    return cloned;
}

void SkeletalDataAsset::AddAnimation(const TEString &name, TERef<AnimationClip> clip)
{
    if (clip)
    {
        clip->Name = name;
        m_Animations[name] = clip;
    }
}

bool SkeletalDataAsset::RemoveAnimation(const TEString &name)
{
    auto it = m_Animations.find(name);
    if (it != m_Animations.end())
    {
        m_Animations.erase(it);
        return true;
    }
    return false;
}

TERef<AnimationClip> SkeletalDataAsset::GetAnimation(const TEString &name) const
{
    auto it = m_Animations.find(name);
    if (it != m_Animations.end())
        return it->second;
    return nullptr;
}

TEString SkeletalDataAsset::BuildDefaultTemplateJson(const TEString &name)
{
    TEString json;
    json += "{\n";
    json += "  \"type\": \"TimeEngineSkeletalData\",\n";
    json += "  \"version\": \"2.0\",\n";
    json += "  \"name\": \"" + EscapeJsonString(name) + "\",\n";
    json += "  \"bones\": [\n";
    json += "    {\"index\": 0, \"name\": \"root\", \"parent\": -1, \"length\": 50.0, \"x\": 0.0, \"y\": -50.0, "
            "\"rotation\": 0.0, \"scaleX\": 1.0, \"scaleY\": 1.0, \"shear\": 0.0, \"color\": [1.0, 1.0, 1.0, 1.0]},\n";
    json += "    {\"index\": 1, \"name\": \"torso\", \"parent\": 0, \"length\": 60.0, \"x\": 0.0, \"y\": 50.0, "
            "\"rotation\": 0.0, \"scaleX\": 1.0, \"scaleY\": 1.0, \"shear\": 0.0, \"color\": [1.0, 1.0, 1.0, 1.0]}\n";
    json += "  ],\n";
    json += "  \"slots\": [],\n";
    json += "  \"sockets\": [],\n";
    json += "  \"ikConstraints\": [],\n";
    json += "  \"animations\": [\n";
    json += "    {\"name\": \"idle\", \"duration\": 1.0, \"loop\": true, \"boneTimelines\": [], \"ikTimelines\": [], "
            "\"events\": []}\n";
    json += "  ]\n";
    json += "}\n";
    return json;
}

bool SkeletalDataAsset::LoadFromFile(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("[SkeletalDataAsset] File does not exist: {0}", path.c_str());
        return false;
    }

    TEString content = TEFileSystem::ReadAllText(path);
    if (content.IsEmpty())
    {
        TE_CORE_ERROR("[SkeletalDataAsset] Failed to read content from: {0}", path.c_str());
        return false;
    }

    size_t jsonStart = content.Find("{");
    if (jsonStart != TEString::npos && jsonStart > 0)
    {
        content = content.Substr(jsonStart);
    }

    MiniJsonValue root;
    MiniJsonParser parser(content);
    if (!parser.Parse(root) || root.Type != MiniJsonType::Object)
    {
        TE_CORE_ERROR("[SkeletalDataAsset] Invalid JSON in: {0}", path.c_str());
        return false;
    }

    m_SourcePath = path;
    m_Hierarchy = BoneHierarchy();
    m_DefaultSkin = SkinData();
    m_IKConstraints.Clear();
    m_Sockets.Clear();
    m_Animations.Clear();

    if (const auto *nameV = root.Get("name"))
        m_Name = nameV->AsString("NewSkeleton");
    else if (const auto *nameVLegacy = root.Get("Name"))
        m_Name = nameVLegacy->AsString("NewSkeleton");

    // 1. Bones (supports v2.0, v1.0, and legacy capitalized keys)
    const MiniJsonValue *bonesArr = root.Get("bones");
    if (!bonesArr)
        bonesArr = root.Get("Bones");

    if (bonesArr && bonesArr->Type == MiniJsonType::Array)
    {
        for (size_t i = 0; i < bonesArr->ArrVal.Num(); ++i)
        {
            const auto &bObj = bonesArr->ArrVal[i];
            if (bObj.Type != MiniJsonType::Object)
                continue;

            TEString bName = "bone_" + TEString::FromInt(TECast<int>(i));
            if (const auto *v = bObj.Get("name"))
                bName = v->AsString(bName.c_str());
            else if (const auto *vL = bObj.Get("Name"))
                bName = vL->AsString(bName.c_str());

            int parent = -1;
            if (const auto *v = bObj.Get("parent"))
                parent = v->AsInt(-1);
            else if (const auto *vL = bObj.Get("Parent"))
                parent = vL->AsInt(-1);

            float len = 50.0f;
            if (const auto *v = bObj.Get("length"))
                len = v->AsFloat(50.0f);
            else if (const auto *vL = bObj.Get("Length"))
                len = vL->AsFloat(50.0f);

            BoneTransform restPose;
            if (const auto *posArr = bObj.Get("Pos"))
            {
                restPose.Position = ReadVec2Json(posArr);
            }
            else
            {
                restPose.Position.x = bObj.Get("x") ? bObj.Get("x")->AsFloat(0.0f) : 0.0f;
                restPose.Position.y = bObj.Get("y") ? bObj.Get("y")->AsFloat(0.0f) : 0.0f;
            }
            if (const auto *v = bObj.Get("rotation"))
                restPose.Rotation = v->AsFloat(0.0f);
            else if (const auto *vL = bObj.Get("Rot"))
                restPose.Rotation = vL->AsFloat(0.0f);

            restPose.Scale.x = bObj.Get("scaleX") ? bObj.Get("scaleX")->AsFloat(1.0f) : 1.0f;
            restPose.Scale.y = bObj.Get("scaleY") ? bObj.Get("scaleY")->AsFloat(1.0f) : 1.0f;
            restPose.Shear = bObj.Get("shear") ? bObj.Get("shear")->AsFloat(0.0f) : 0.0f;

            int idx = m_Hierarchy.AddBone(bName, parent, restPose, len);
            if (BoneNode *node = m_Hierarchy.GetBone(idx))
            {
                node->Color = ReadColorJson(bObj.Get("color"), TEColor::White());
            }
        }
    }

    // 2. Slots / Attachments (Texture2D .teasset references)
    if (const auto *slotsArr = root.Get("slots"))
    {
        if (slotsArr->Type == MiniJsonType::Array)
        {
            for (size_t i = 0; i < slotsArr->ArrVal.Num(); ++i)
            {
                const auto &sObj = slotsArr->ArrVal[i];
                if (sObj.Type != MiniJsonType::Object)
                    continue;

                SkinSlot slot;
                slot.Index = sObj.Get("index") ? sObj.Get("index")->AsInt(TECast<int>(i)) : TECast<int>(i);
                slot.Name =
                    sObj.Get("name") ? sObj.Get("name")->AsString() : ("slot_" + TEString::FromInt(TECast<int>(i)));
                slot.BoneIndex = sObj.Get("boneIndex") ? sObj.Get("boneIndex")->AsInt(0) : 0;
                slot.DrawOrder = sObj.Get("drawOrder") ? sObj.Get("drawOrder")->AsInt(TECast<int>(i)) : TECast<int>(i);
                slot.Color = ReadColorJson(sObj.Get("color"), TEColor::White());
                slot.ActiveAttachmentName =
                    sObj.Get("activeAttachment") ? sObj.Get("activeAttachment")->AsString() : TEString();

                if (const auto *attArr = sObj.Get("attachments"))
                {
                    if (attArr->Type == MiniJsonType::Array)
                    {
                        for (size_t a = 0; a < attArr->ArrVal.Num(); ++a)
                        {
                            const auto &aObj = attArr->ArrVal[a];
                            if (aObj.Type != MiniJsonType::Object)
                                continue;
                            SkinAttachment att;
                            att.Name = aObj.Get("name") ? aObj.Get("name")->AsString()
                                                        : ("att_" + TEString::FromInt(TECast<int>(a)));
                            att.Type = AttachmentType::Region;
                            att.Path = aObj.Get("texturePath") ? aObj.Get("texturePath")->AsString() : TEString();
                            att.Offset = ReadVec2Json(aObj.Get("offset"), TEVector2(0.0f, 0.0f));
                            att.Size = ReadVec2Json(aObj.Get("size"), TEVector2(64.0f, 64.0f));
                            att.Scale = ReadVec2Json(aObj.Get("scale"), TEVector2(1.0f, 1.0f));
                            att.Rotation = aObj.Get("rotation") ? aObj.Get("rotation")->AsFloat(0.0f) : 0.0f;
                            att.Color = ReadColorJson(aObj.Get("tint"), TEColor::White());
                            slot.Attachments[att.Name] = att;
                        }
                    }
                }
                m_DefaultSkin.Slots[slot.Name] = slot;
            }
        }
    }

    // 3. Bone Sockets
    if (const auto *socketsArr = root.Get("sockets"))
    {
        if (socketsArr->Type == MiniJsonType::Array)
        {
            for (size_t i = 0; i < socketsArr->ArrVal.Num(); ++i)
            {
                const auto &skObj = socketsArr->ArrVal[i];
                if (skObj.Type != MiniJsonType::Object)
                    continue;
                BoneSocketDef sk;
                sk.Name =
                    skObj.Get("name") ? skObj.Get("name")->AsString() : ("socket_" + TEString::FromInt(TECast<int>(i)));
                sk.BoneIndex = skObj.Get("boneIndex") ? skObj.Get("boneIndex")->AsInt(0) : 0;
                sk.LocalOffset.x = skObj.Get("x") ? skObj.Get("x")->AsFloat(0.0f) : 0.0f;
                sk.LocalOffset.y = skObj.Get("y") ? skObj.Get("y")->AsFloat(0.0f) : 0.0f;
                sk.LocalRotation = skObj.Get("rotation") ? skObj.Get("rotation")->AsFloat(0.0f) : 0.0f;
                m_Sockets.Add(sk);
            }
        }
    }

    // 4. IK Constraints
    if (const auto *ikArr = root.Get("ikConstraints"))
    {
        if (ikArr->Type == MiniJsonType::Array)
        {
            for (size_t i = 0; i < ikArr->ArrVal.Num(); ++i)
            {
                const auto &ikObj = ikArr->ArrVal[i];
                if (ikObj.Type != MiniJsonType::Object)
                    continue;
                IKConstraint ik;
                ik.Name =
                    ikObj.Get("name") ? ikObj.Get("name")->AsString() : ("ik_" + TEString::FromInt(TECast<int>(i)));
                ik.TargetBoneIndex = ikObj.Get("targetBoneIndex") ? ikObj.Get("targetBoneIndex")->AsInt(-1) : -1;
                ik.TargetPosition.x = ikObj.Get("targetX") ? ikObj.Get("targetX")->AsFloat(0.0f) : 0.0f;
                ik.TargetPosition.y = ikObj.Get("targetY") ? ikObj.Get("targetY")->AsFloat(0.0f) : 0.0f;
                ik.Mix = ikObj.Get("mix") ? ikObj.Get("mix")->AsFloat(1.0f) : 1.0f;
                ik.BendDirection = ikObj.Get("bendDirection") ? ikObj.Get("bendDirection")->AsInt(1) : 1;
                ik.MaxIterations = ikObj.Get("maxIterations") ? ikObj.Get("maxIterations")->AsInt(12) : 12;
                ik.Tolerance = ikObj.Get("tolerance") ? ikObj.Get("tolerance")->AsFloat(0.5f) : 0.5f;
                ik.Enabled = ikObj.Get("enabled") ? ikObj.Get("enabled")->AsBool(true) : true;
                if (const auto *chainArr = ikObj.Get("chainBoneIndices"))
                {
                    if (chainArr->Type == MiniJsonType::Array)
                    {
                        for (size_t c = 0; c < chainArr->ArrVal.Num(); ++c)
                            ik.ChainBoneIndices.Add(chainArr->ArrVal[c].AsInt(-1));
                    }
                }
                m_IKConstraints.Add(ik);
            }
        }
    }

    // 5. Animations (BoneTimelines, IKTimelines, Events)
    if (const auto *animArr = root.Get("animations"))
    {
        if (animArr->Type == MiniJsonType::Array)
        {
            for (size_t i = 0; i < animArr->ArrVal.Num(); ++i)
            {
                const auto &aObj = animArr->ArrVal[i];
                if (aObj.Type != MiniJsonType::Object)
                    continue;
                auto clip = CreateRef<AnimationClip>();
                clip->Name =
                    aObj.Get("name") ? aObj.Get("name")->AsString() : ("clip_" + TEString::FromInt(TECast<int>(i)));
                clip->Duration = aObj.Get("duration") ? Max(0.05f, aObj.Get("duration")->AsFloat(1.0f)) : 1.0f;
                clip->IsLooping = aObj.Get("loop") ? aObj.Get("loop")->AsBool(true) : true;

                if (const auto *btArr = aObj.Get("boneTimelines"))
                {
                    if (btArr->Type == MiniJsonType::Array)
                    {
                        for (size_t b = 0; b < btArr->ArrVal.Num(); ++b)
                        {
                            const auto &btObj = btArr->ArrVal[b];
                            if (btObj.Type != MiniJsonType::Object)
                                continue;
                            BoneTimeline tl;
                            tl.BoneName = btObj.Get("boneName") ? btObj.Get("boneName")->AsString() : TEString();
                            tl.BoneIndex = btObj.Get("boneIndex")
                                               ? btObj.Get("boneIndex")->AsInt(m_Hierarchy.FindBoneIndex(tl.BoneName))
                                               : m_Hierarchy.FindBoneIndex(tl.BoneName);

                            if (const auto *tkArr = btObj.Get("translationKeys"))
                            {
                                if (tkArr->Type == MiniJsonType::Array)
                                {
                                    for (size_t k = 0; k < tkArr->ArrVal.Num(); ++k)
                                    {
                                        const auto &kObj = tkArr->ArrVal[k];
                                        Keyframe<TEVector2> kf;
                                        kf.Time = kObj.Get("time") ? kObj.Get("time")->AsFloat(0.0f) : 0.0f;
                                        kf.Value = ReadVec2Json(kObj.Get("value"));
                                        kf.Curve = kObj.Get("curve") ? StringToCurve(kObj.Get("curve")->AsString())
                                                                     : EasingCurve::Linear;
                                        tl.TranslationKeys.Add(kf);
                                    }
                                }
                            }
                            if (const auto *rkArr = btObj.Get("rotationKeys"))
                            {
                                if (rkArr->Type == MiniJsonType::Array)
                                {
                                    for (size_t k = 0; k < rkArr->ArrVal.Num(); ++k)
                                    {
                                        const auto &kObj = rkArr->ArrVal[k];
                                        Keyframe<float> kf;
                                        kf.Time = kObj.Get("time") ? kObj.Get("time")->AsFloat(0.0f) : 0.0f;
                                        kf.Value = kObj.Get("value") ? kObj.Get("value")->AsFloat(0.0f) : 0.0f;
                                        kf.Curve = kObj.Get("curve") ? StringToCurve(kObj.Get("curve")->AsString())
                                                                     : EasingCurve::Linear;
                                        tl.RotationKeys.Add(kf);
                                    }
                                }
                            }
                            if (const auto *skArr = btObj.Get("scaleKeys"))
                            {
                                if (skArr->Type == MiniJsonType::Array)
                                {
                                    for (size_t k = 0; k < skArr->ArrVal.Num(); ++k)
                                    {
                                        const auto &kObj = skArr->ArrVal[k];
                                        Keyframe<TEVector2> kf;
                                        kf.Time = kObj.Get("time") ? kObj.Get("time")->AsFloat(0.0f) : 0.0f;
                                        kf.Value = ReadVec2Json(kObj.Get("value"), TEVector2(1.0f, 1.0f));
                                        kf.Curve = kObj.Get("curve") ? StringToCurve(kObj.Get("curve")->AsString())
                                                                     : EasingCurve::Linear;
                                        tl.ScaleKeys.Add(kf);
                                    }
                                }
                            }
                            BoneTimeline::SortKeys(tl.TranslationKeys);
                            BoneTimeline::SortKeys(tl.RotationKeys);
                            BoneTimeline::SortKeys(tl.ScaleKeys);
                            clip->BoneTimelines.Add(tl);
                        }
                    }
                }

                if (const auto *ikTlArr = aObj.Get("ikTimelines"))
                {
                    if (ikTlArr->Type == MiniJsonType::Array)
                    {
                        for (size_t t = 0; t < ikTlArr->ArrVal.Num(); ++t)
                        {
                            const auto &tlObj = ikTlArr->ArrVal[t];
                            if (tlObj.Type != MiniJsonType::Object)
                                continue;
                            IKTimeline tl;
                            tl.ConstraintName =
                                tlObj.Get("constraintName") ? tlObj.Get("constraintName")->AsString() : TEString();
                            if (const auto *mkArr = tlObj.Get("mixKeys"))
                            {
                                if (mkArr->Type == MiniJsonType::Array)
                                {
                                    for (size_t k = 0; k < mkArr->ArrVal.Num(); ++k)
                                    {
                                        const auto &kObj = mkArr->ArrVal[k];
                                        Keyframe<float> kf;
                                        kf.Time = kObj.Get("time") ? kObj.Get("time")->AsFloat(0.0f) : 0.0f;
                                        kf.Value = kObj.Get("value") ? kObj.Get("value")->AsFloat(1.0f) : 1.0f;
                                        kf.Curve = kObj.Get("curve") ? StringToCurve(kObj.Get("curve")->AsString())
                                                                     : EasingCurve::Linear;
                                        tl.MixKeys.Add(kf);
                                    }
                                }
                            }
                            if (const auto *okArr = tlObj.Get("targetOffsetKeys"))
                            {
                                if (okArr->Type == MiniJsonType::Array)
                                {
                                    for (size_t k = 0; k < okArr->ArrVal.Num(); ++k)
                                    {
                                        const auto &kObj = okArr->ArrVal[k];
                                        Keyframe<TEVector2> kf;
                                        kf.Time = kObj.Get("time") ? kObj.Get("time")->AsFloat(0.0f) : 0.0f;
                                        kf.Value = ReadVec2Json(kObj.Get("value"));
                                        kf.Curve = kObj.Get("curve") ? StringToCurve(kObj.Get("curve")->AsString())
                                                                     : EasingCurve::Linear;
                                        tl.TargetOffsetKeys.Add(kf);
                                    }
                                }
                            }
                            BoneTimeline::SortKeys(tl.MixKeys);
                            BoneTimeline::SortKeys(tl.TargetOffsetKeys);
                            clip->IKTimelines.Add(tl);
                        }
                    }
                }

                AddAnimation(clip->Name, clip);
            }
        }
    }

    if (m_Animations.IsEmpty())
    {
        auto idleClip = CreateRef<AnimationClip>();
        idleClip->Name = "idle";
        idleClip->Duration = 1.0f;
        idleClip->IsLooping = true;
        AddAnimation("idle", idleClip);
    }

    m_Hierarchy.CalculateBindPoseMatrices();
    TE_CORE_INFO("[SkeletalDataAsset] Loaded v2.0 skeleton '{0}' ({1} bones, {2} IK, {3} sockets, {4} clips) from {5}",
                 m_Name.c_str(), TECast<int>(m_Hierarchy.GetBoneCount()), TECast<int>(m_IKConstraints.Num()),
                 TECast<int>(m_Sockets.Num()), TECast<int>(m_Animations.size()), path.c_str());
    return true;
}

bool SkeletalDataAsset::SaveToFile(const TEString &path)
{
    TEString json;
    json += "// AssetType: Skeletal2D\n";
    json += "{\n";
    json += "  \"type\": \"TimeEngineSkeletalData\",\n";
    json += "  \"version\": \"2.0\",\n";
    json += "  \"name\": \"" + EscapeJsonString(m_Name) + "\",\n";

    // 1. Bones
    json += "  \"bones\": [\n";
    const auto &bones = m_Hierarchy.GetBones();
    for (size_t i = 0; i < bones.Num(); ++i)
    {
        const auto &b = bones[i];
        json += "    {\n";
        json += "      \"index\": " + TEString::FromInt(TECast<int>(i)) + ",\n";
        json += "      \"name\": \"" + EscapeJsonString(b.Name) + "\",\n";
        json += "      \"parent\": " + TEString::FromInt(b.ParentIndex) + ",\n";
        json += "      \"length\": " + TEString::FromFloat(b.Length, 3) + ",\n";
        json += "      \"x\": " + TEString::FromFloat(b.RestPose.Position.x, 3) + ",\n";
        json += "      \"y\": " + TEString::FromFloat(b.RestPose.Position.y, 3) + ",\n";
        json += "      \"rotation\": " + TEString::FromFloat(b.RestPose.Rotation, 5) + ",\n";
        json += "      \"scaleX\": " + TEString::FromFloat(b.RestPose.Scale.x, 3) + ",\n";
        json += "      \"scaleY\": " + TEString::FromFloat(b.RestPose.Scale.y, 3) + ",\n";
        json += "      \"shear\": " + TEString::FromFloat(b.RestPose.Shear, 4) + ",\n";
        json += "      \"color\": ";
        WriteColorJson(json, b.Color);
        json += "\n    }" + TEString(i + 1 < bones.Num() ? ",\n" : "\n");
    }
    json += "  ],\n";

    // 2. Slots / Attachments
    json += "  \"slots\": [\n";
    size_t slotIdx = 0;
    size_t slotTotal = m_DefaultSkin.Slots.size();
    for (const auto &slotPair : m_DefaultSkin.Slots)
    {
        const auto &slot = slotPair.second;
        json += "    {\n";
        json += "      \"index\": " + TEString::FromInt(slot.Index) + ",\n";
        json += "      \"name\": \"" + EscapeJsonString(slot.Name) + "\",\n";
        json += "      \"boneIndex\": " + TEString::FromInt(slot.BoneIndex) + ",\n";
        json += "      \"drawOrder\": " + TEString::FromInt(slot.DrawOrder) + ",\n";
        json += "      \"color\": ";
        WriteColorJson(json, slot.Color);
        json += ",\n";
        json += "      \"activeAttachment\": \"" + EscapeJsonString(slot.ActiveAttachmentName) + "\",\n";
        json += "      \"attachments\": [\n";
        size_t attIdx = 0;
        size_t attTotal = slot.Attachments.size();
        for (const auto &attPair : slot.Attachments)
        {
            const auto &att = attPair.second;
            json += "        {\n";
            json += "          \"name\": \"" + EscapeJsonString(att.Name) + "\",\n";
            json += "          \"texturePath\": \"" + EscapeJsonString(att.Path) + "\",\n";
            json += "          \"offset\": [" + TEString::FromFloat(att.Offset.x, 3) + ", " +
                    TEString::FromFloat(att.Offset.y, 3) + "],\n";
            json += "          \"size\": [" + TEString::FromFloat(att.Size.x, 3) + ", " +
                    TEString::FromFloat(att.Size.y, 3) + "],\n";
            json += "          \"scale\": [" + TEString::FromFloat(att.Scale.x, 3) + ", " +
                    TEString::FromFloat(att.Scale.y, 3) + "],\n";
            json += "          \"rotation\": " + TEString::FromFloat(att.Rotation, 5) + ",\n";
            json += "          \"tint\": ";
            WriteColorJson(json, att.Color);
            json += "\n        }" + TEString(attIdx + 1 < attTotal ? ",\n" : "\n");
            ++attIdx;
        }
        json += "      ]\n";
        json += "    }" + TEString(slotIdx + 1 < slotTotal ? ",\n" : "\n");
        ++slotIdx;
    }
    json += "  ],\n";

    // 3. Sockets
    json += "  \"sockets\": [\n";
    for (size_t i = 0; i < m_Sockets.Num(); ++i)
    {
        const auto &sk = m_Sockets[i];
        json += "    {\"name\": \"" + EscapeJsonString(sk.Name) +
                "\", \"boneIndex\": " + TEString::FromInt(sk.BoneIndex) +
                ", \"x\": " + TEString::FromFloat(sk.LocalOffset.x, 3) +
                ", \"y\": " + TEString::FromFloat(sk.LocalOffset.y, 3) +
                ", \"rotation\": " + TEString::FromFloat(sk.LocalRotation, 5) + "}" +
                TEString(i + 1 < m_Sockets.Num() ? ",\n" : "\n");
    }
    json += "  ],\n";

    // 4. IK Constraints
    json += "  \"ikConstraints\": [\n";
    for (size_t i = 0; i < m_IKConstraints.Num(); ++i)
    {
        const auto &ik = m_IKConstraints[i];
        json += "    {\n";
        json += "      \"name\": \"" + EscapeJsonString(ik.Name) + "\",\n";
        json += "      \"chainBoneIndices\": [";
        for (size_t c = 0; c < ik.ChainBoneIndices.Num(); ++c)
        {
            json += TEString::FromInt(ik.ChainBoneIndices[c]);
            if (c + 1 < ik.ChainBoneIndices.Num())
                json += ", ";
        }
        json += "],\n";
        json += "      \"targetBoneIndex\": " + TEString::FromInt(ik.TargetBoneIndex) + ",\n";
        json += "      \"targetX\": " + TEString::FromFloat(ik.TargetPosition.x, 3) + ",\n";
        json += "      \"targetY\": " + TEString::FromFloat(ik.TargetPosition.y, 3) + ",\n";
        json += "      \"mix\": " + TEString::FromFloat(ik.Mix, 4) + ",\n";
        json += "      \"bendDirection\": " + TEString::FromInt(ik.BendDirection) + ",\n";
        json += "      \"maxIterations\": " + TEString::FromInt(ik.MaxIterations) + ",\n";
        json += "      \"tolerance\": " + TEString::FromFloat(ik.Tolerance, 3) + ",\n";
        json += "      \"enabled\": " + TEString(ik.Enabled ? "true" : "false") + "\n";
        json += "    }" + TEString(i + 1 < m_IKConstraints.Num() ? ",\n" : "\n");
    }
    json += "  ],\n";

    // 5. Animations
    json += "  \"animations\": [\n";
    size_t animCount = 0;
    size_t animTotal = m_Animations.size();
    for (const auto &pair : m_Animations)
    {
        const auto &clip = pair.second;
        if (!clip)
        {
            ++animCount;
            continue;
        }
        json += "    {\n";
        json += "      \"name\": \"" + EscapeJsonString(pair.first) + "\",\n";
        json += "      \"duration\": " + TEString::FromFloat(clip->Duration, 4) + ",\n";
        json += "      \"loop\": " + TEString(clip->IsLooping ? "true" : "false") + ",\n";

        json += "      \"boneTimelines\": [\n";
        for (size_t b = 0; b < clip->BoneTimelines.Num(); ++b)
        {
            const auto &tl = clip->BoneTimelines[b];
            json += "        {\n";
            json += "          \"boneIndex\": " + TEString::FromInt(tl.BoneIndex) + ",\n";
            json += "          \"boneName\": \"" + EscapeJsonString(tl.BoneName) + "\",\n";

            json += "          \"translationKeys\": [";
            for (size_t k = 0; k < tl.TranslationKeys.Num(); ++k)
            {
                const auto &kf = tl.TranslationKeys[k];
                json += "{\"time\": " + TEString::FromFloat(kf.Time, 4) + ", \"value\": [" +
                        TEString::FromFloat(kf.Value.x, 3) + ", " + TEString::FromFloat(kf.Value.y, 3) +
                        "], \"curve\": \"" + CurveToString(kf.Curve) + "\"}";
                if (k + 1 < tl.TranslationKeys.Num())
                    json += ", ";
            }
            json += "],\n";

            json += "          \"rotationKeys\": [";
            for (size_t k = 0; k < tl.RotationKeys.Num(); ++k)
            {
                const auto &kf = tl.RotationKeys[k];
                json += "{\"time\": " + TEString::FromFloat(kf.Time, 4) +
                        ", \"value\": " + TEString::FromFloat(kf.Value, 5) + ", \"curve\": \"" +
                        CurveToString(kf.Curve) + "\"}";
                if (k + 1 < tl.RotationKeys.Num())
                    json += ", ";
            }
            json += "],\n";

            json += "          \"scaleKeys\": [";
            for (size_t k = 0; k < tl.ScaleKeys.Num(); ++k)
            {
                const auto &kf = tl.ScaleKeys[k];
                json += "{\"time\": " + TEString::FromFloat(kf.Time, 4) + ", \"value\": [" +
                        TEString::FromFloat(kf.Value.x, 3) + ", " + TEString::FromFloat(kf.Value.y, 3) +
                        "], \"curve\": \"" + CurveToString(kf.Curve) + "\"}";
                if (k + 1 < tl.ScaleKeys.Num())
                    json += ", ";
            }
            json += "]\n";
            json += "        }" + TEString(b + 1 < clip->BoneTimelines.Num() ? ",\n" : "\n");
        }
        json += "      ],\n";

        json += "      \"ikTimelines\": [\n";
        for (size_t t = 0; t < clip->IKTimelines.Num(); ++t)
        {
            const auto &tl = clip->IKTimelines[t];
            json += "        {\n";
            json += "          \"constraintName\": \"" + EscapeJsonString(tl.ConstraintName) + "\",\n";
            json += "          \"mixKeys\": [";
            for (size_t k = 0; k < tl.MixKeys.Num(); ++k)
            {
                const auto &kf = tl.MixKeys[k];
                json += "{\"time\": " + TEString::FromFloat(kf.Time, 4) +
                        ", \"value\": " + TEString::FromFloat(kf.Value, 4) + ", \"curve\": \"" +
                        CurveToString(kf.Curve) + "\"}";
                if (k + 1 < tl.MixKeys.Num())
                    json += ", ";
            }
            json += "],\n";
            json += "          \"targetOffsetKeys\": [";
            for (size_t k = 0; k < tl.TargetOffsetKeys.Num(); ++k)
            {
                const auto &kf = tl.TargetOffsetKeys[k];
                json += "{\"time\": " + TEString::FromFloat(kf.Time, 4) + ", \"value\": [" +
                        TEString::FromFloat(kf.Value.x, 3) + ", " + TEString::FromFloat(kf.Value.y, 3) +
                        "], \"curve\": \"" + CurveToString(kf.Curve) + "\"}";
                if (k + 1 < tl.TargetOffsetKeys.Num())
                    json += ", ";
            }
            json += "]\n";
            json += "        }" + TEString(t + 1 < clip->IKTimelines.Num() ? ",\n" : "\n");
        }
        json += "      ],\n";
        json += "      \"events\": []\n";
        json += "    }" + TEString(animCount + 1 < animTotal ? ",\n" : "\n");
        ++animCount;
    }
    json += "  ]\n";
    json += "}\n";

    if (!TEFileSystem::WriteAllText(path, json))
    {
        TE_CORE_ERROR("[SkeletalDataAsset] Failed to write file: {0}", path.c_str());
        return false;
    }

    m_SourcePath = path;
    TE_CORE_INFO("[SkeletalDataAsset] Saved v2.0 skeleton to {0}", path.c_str());
    return true;
}

void SkeletalDataAsset::OnContentBrowserCreate(const TEString &path)
{
    m_Name = "NewSkeleton";
    m_SourcePath = path;
    m_Hierarchy = BoneHierarchy();
    m_DefaultSkin = SkinData();
    m_IKConstraints.Clear();
    m_Sockets.Clear();
    m_Animations.Clear();

    BoneTransform rootPose;
    rootPose.Position = {0.0f, -50.0f};
    rootPose.Rotation = 0.0f;
    rootPose.Scale = {1.0f, 1.0f};
    int rootIdx = m_Hierarchy.AddBone("root", -1, rootPose, 50.0f);

    BoneTransform torsoPose;
    torsoPose.Position = {0.0f, 50.0f};
    torsoPose.Rotation = 0.0f;
    torsoPose.Scale = {1.0f, 1.0f};
    m_Hierarchy.AddBone("torso", rootIdx, torsoPose, 60.0f);

    m_Hierarchy.CalculateBindPoseMatrices();

    auto idleClip = CreateRef<AnimationClip>();
    idleClip->Name = "idle";
    idleClip->Duration = 1.0f;
    idleClip->IsLooping = true;
    AddAnimation("idle", idleClip);

    SaveToFile(path);
}
