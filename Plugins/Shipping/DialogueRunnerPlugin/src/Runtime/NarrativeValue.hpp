#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEString.hpp"

enum class NarrativeValueType : uint8_t
{
    Null = 0,
    Bool,
    Int,
    Float,
    String
};

class NarrativeValue
{
public:
    NarrativeValue() : m_Type(NarrativeValueType::Null), m_BoolVal(false) {}
    NarrativeValue(bool val) : m_Type(NarrativeValueType::Bool), m_BoolVal(val) {}
    NarrativeValue(int val) : m_Type(NarrativeValueType::Int), m_IntVal(val) {}
    NarrativeValue(int64_t val) : m_Type(NarrativeValueType::Int), m_IntVal(static_cast<int>(val)) {}
    NarrativeValue(float val) : m_Type(NarrativeValueType::Float), m_FloatVal(val) {}
    NarrativeValue(double val) : m_Type(NarrativeValueType::Float), m_FloatVal(static_cast<float>(val)) {}
    NarrativeValue(const char *val) : m_Type(NarrativeValueType::String), m_StringVal(val ? val : "") {}
    NarrativeValue(const TEString &val) : m_Type(NarrativeValueType::String), m_StringVal(val) {}

    NarrativeValueType GetType() const { return m_Type; }
    bool IsNull() const { return m_Type == NarrativeValueType::Null; }
    bool IsBool() const { return m_Type == NarrativeValueType::Bool; }
    bool IsInt() const { return m_Type == NarrativeValueType::Int; }
    bool IsFloat() const { return m_Type == NarrativeValueType::Float; }
    bool IsNumeric() const { return m_Type == NarrativeValueType::Int || m_Type == NarrativeValueType::Float; }
    bool IsString() const { return m_Type == NarrativeValueType::String; }

    bool AsBool() const;
    int AsInt() const;
    float AsFloat() const;
    TEString AsString() const;

    bool operator==(const NarrativeValue &other) const;
    bool operator!=(const NarrativeValue &other) const { return !(*this == other); }
    bool operator<(const NarrativeValue &other) const;
    bool operator<=(const NarrativeValue &other) const { return *this < other || *this == other; }
    bool operator>(const NarrativeValue &other) const { return !(*this <= other); }
    bool operator>=(const NarrativeValue &other) const { return !(*this < other); }

    NarrativeValue operator+(const NarrativeValue &other) const;
    NarrativeValue operator-(const NarrativeValue &other) const;
    NarrativeValue operator*(const NarrativeValue &other) const;

    static NarrativeValue Parse(const TEString &str);

private:
    NarrativeValueType m_Type = NarrativeValueType::Null;
    bool m_BoolVal = false;
    int m_IntVal = 0;
    float m_FloatVal = 0.0f;
    TEString m_StringVal;
};
