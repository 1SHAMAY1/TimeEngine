#include "NarrativeValue.hpp"
#include "MathUtils.hpp"

bool NarrativeValue::AsBool() const
{
    switch (m_Type)
    {
    case NarrativeValueType::Bool:
        return m_BoolVal;
    case NarrativeValueType::Int:
        return m_IntVal != 0;
    case NarrativeValueType::Float:
        return Abs(m_FloatVal) > 1e-6f;
    case NarrativeValueType::String:
    {
        if (m_StringVal == "true" || m_StringVal == "True" || m_StringVal == "1")
            return true;
        return !m_StringVal.empty() && m_StringVal != "false" && m_StringVal != "False" && m_StringVal != "0";
    }
    default:
        return false;
    }
}

int NarrativeValue::AsInt() const
{
    switch (m_Type)
    {
    case NarrativeValueType::Bool:
        return m_BoolVal ? 1 : 0;
    case NarrativeValueType::Int:
        return m_IntVal;
    case NarrativeValueType::Float:
        return static_cast<int>(m_FloatVal);
    case NarrativeValueType::String:
        return m_StringVal.ToInt();
    default:
        return 0;
    }
}

float NarrativeValue::AsFloat() const
{
    switch (m_Type)
    {
    case NarrativeValueType::Bool:
        return m_BoolVal ? 1.0f : 0.0f;
    case NarrativeValueType::Int:
        return static_cast<float>(m_IntVal);
    case NarrativeValueType::Float:
        return m_FloatVal;
    case NarrativeValueType::String:
        return m_StringVal.ToFloat();
    default:
        return 0.0f;
    }
}

TEString NarrativeValue::AsString() const
{
    switch (m_Type)
    {
    case NarrativeValueType::Bool:
        return m_BoolVal ? "true" : "false";
    case NarrativeValueType::Int:
        return TEString::FromInt(m_IntVal);
    case NarrativeValueType::Float:
    {
        TEString s = TEString::FromFloat(m_FloatVal);
        // Strip trailing zeros if fractional
        if (s.Find(".") != TEString::npos)
        {
            while (s.Length() > 0 && s[s.Length() - 1] == '0')
                s = s.Substr(0, s.Length() - 1);
            if (s.Length() > 0 && s[s.Length() - 1] == '.')
                s = s.Substr(0, s.Length() - 1);
        }
        return s;
    }
    case NarrativeValueType::String:
        return m_StringVal;
    default:
        return "";
    }
}

bool NarrativeValue::operator==(const NarrativeValue &other) const
{
    if (m_Type == NarrativeValueType::Null && other.m_Type == NarrativeValueType::Null)
        return true;

    if (IsNumeric() && other.IsNumeric())
    {
        return Abs(AsFloat() - other.AsFloat()) < 1e-6f;
    }

    if (m_Type == NarrativeValueType::Bool || other.m_Type == NarrativeValueType::Bool)
    {
        return AsBool() == other.AsBool();
    }

    return AsString() == other.AsString();
}

bool NarrativeValue::operator<(const NarrativeValue &other) const
{
    if (IsNumeric() && other.IsNumeric())
    {
        return AsFloat() < other.AsFloat();
    }
    return AsString() < other.AsString();
}

NarrativeValue NarrativeValue::operator+(const NarrativeValue &other) const
{
    if (m_Type == NarrativeValueType::String || other.m_Type == NarrativeValueType::String)
    {
        return NarrativeValue(AsString() + other.AsString());
    }
    if (m_Type == NarrativeValueType::Float || other.m_Type == NarrativeValueType::Float)
    {
        return NarrativeValue(AsFloat() + other.AsFloat());
    }
    return NarrativeValue(AsInt() + other.AsInt());
}

NarrativeValue NarrativeValue::operator-(const NarrativeValue &other) const
{
    if (m_Type == NarrativeValueType::Float || other.m_Type == NarrativeValueType::Float)
    {
        return NarrativeValue(AsFloat() - other.AsFloat());
    }
    return NarrativeValue(AsInt() - other.AsInt());
}

NarrativeValue NarrativeValue::operator*(const NarrativeValue &other) const
{
    if (m_Type == NarrativeValueType::Float || other.m_Type == NarrativeValueType::Float)
    {
        return NarrativeValue(AsFloat() * other.AsFloat());
    }
    return NarrativeValue(AsInt() * other.AsInt());
}

NarrativeValue NarrativeValue::Parse(const TEString &str)
{
    if (str.empty() || str == "null")
        return NarrativeValue();
    if (str == "true" || str == "True")
        return NarrativeValue(true);
    if (str == "false" || str == "False")
        return NarrativeValue(false);

    // Check if integer or float
    bool hasDot = false;
    bool isNumeric = true;
    size_t start = 0;
    if (str[0] == '-' || str[0] == '+')
        start = 1;

    for (size_t i = start; i < str.size(); ++i)
    {
        if (str[i] == '.')
        {
            if (hasDot)
            {
                isNumeric = false;
                break;
            }
            hasDot = true;
        }
        else if (str[i] < '0' || str[i] > '9')
        {
            isNumeric = false;
            break;
        }
    }

    if (isNumeric && str.size() > start)
    {
        if (hasDot)
            return NarrativeValue(str.ToFloat());
        return NarrativeValue(str.ToInt());
    }

    // Default to string
    return NarrativeValue(str);
}
