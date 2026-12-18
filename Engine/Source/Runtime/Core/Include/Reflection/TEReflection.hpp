#pragma once

#include "EngineTypes/EngineTypes.hpp"
#include "Threading/Threading.hpp"
#include "TScriptValue.hpp"
#include <cstddef>
#include <type_traits>
#include <utility>

enum class TETypeKind
{
    Primitive,
    Class,
    Struct,
    Enum
};

class TE_API TEProperty
{
public:
    TEProperty() = default;
    TEProperty(const TEString &name, const TEString &typeName, size_t offset, size_t size,
               TEFunction<TEString(const void *)> toStringFn = nullptr,
               TEFunction<bool(void *, const TEString &)> fromStringFn = nullptr)
        : m_Name(name), m_TypeName(typeName), m_Offset(offset), m_Size(size), m_ToStringFn(toStringFn),
          m_FromStringFn(fromStringFn)
    {
    }

    const TEString &GetName() const { return m_Name; }
    const TEString &GetTypeName() const { return m_TypeName; }
    size_t GetOffset() const { return m_Offset; }
    size_t GetSize() const { return m_Size; }

    template <typename T> const T &GetValue(const void *instance) const
    {
        TE_CORE_ASSERT(instance != nullptr && sizeof(T) == m_Size, "TEProperty::GetValue type/instance mismatch");
        const uint8_t *bytePtr = reinterpret_cast<const uint8_t *>(instance);
        return *reinterpret_cast<const T *>(bytePtr + m_Offset);
    }

    template <typename T> void SetValue(void *instance, const T &val) const
    {
        if (!instance || sizeof(T) != m_Size)
            return;
        uint8_t *bytePtr = reinterpret_cast<uint8_t *>(instance);
        *reinterpret_cast<T *>(bytePtr + m_Offset) = val;
    }

    TEString ToString(const void *instance) const
    {
        if (m_ToStringFn)
            return m_ToStringFn(instance);
        return "";
    }

    bool FromString(void *instance, const TEString &str) const
    {
        if (m_FromStringFn)
            return m_FromStringFn(instance, str);
        return false;
    }

private:
    TEString m_Name;
    TEString m_TypeName;
    size_t m_Offset = 0;
    size_t m_Size = 0;
    TEFunction<TEString(const void *)> m_ToStringFn;
    TEFunction<bool(void *, const TEString &)> m_FromStringFn;
};

class TE_API TEClass
{
public:
    TEClass() = default;
    TEClass(const TEString &name, const TEString &parentName, size_t size,
            std::function<void *()> defaultConstructor = nullptr)
        : m_Name(name), m_ParentName(parentName), m_Size(size), m_Constructor(defaultConstructor)
    {
    }

    const TEString &GetName() const { return m_Name; }
    const TEString &GetParentName() const { return m_ParentName; }
    size_t GetSize() const { return m_Size; }

    void AddProperty(const TEProperty &prop) { m_Properties.Add(prop); }

    const TEArray<TEProperty> &GetProperties() const { return m_Properties; }

    const TEProperty *FindProperty(const TEString &name) const
    {
        for (size_t i = 0; i < m_Properties.Num(); ++i)
        {
            if (m_Properties[i].GetName() == name)
            {
                return &m_Properties[i];
            }
        }
        return nullptr;
    }

    bool IsChildOf(const TEString &parentClassName) const
    {
        if (m_ParentName.IsEmpty())
            return false;
        if (m_ParentName == parentClassName)
            return true;
        return false;
    }

    void *Instantiate() const
    {
        if (m_Constructor)
            return m_Constructor();
        return nullptr;
    }

private:
    TEString m_Name;
    TEString m_ParentName;
    size_t m_Size = 0;
    TEArray<TEProperty> m_Properties;
    std::function<void *()> m_Constructor;
};

// =============================================================================
// C++20 Variadic Reflection Function Converter & Thunk Generator
// =============================================================================
template <typename T>
struct TEValueConverter
{
    static T FromValue(const TScriptValue &val)
    {
        if constexpr (std::is_same_v<T, bool>)
            return val.IsBool() ? val.AsBool() : (val.IsNumber() ? (val.AsNumber() != 0.0) : false);
        else if constexpr (std::is_integral_v<T>)
            return static_cast<T>(val.IsNumber() ? val.AsNumber() : 0);
        else if constexpr (std::is_floating_point_v<T>)
            return static_cast<T>(val.IsNumber() ? val.AsNumber() : 0.0);
        else if constexpr (std::is_same_v<T, TEString>)
            return val.ToString();
        else if constexpr (std::is_same_v<T, TEVector2>)
            return val.IsVec2() ? val.AsVec2() : TEVector2(0.0f, 0.0f);
        else if constexpr (std::is_same_v<T, TScriptEntityRef>)
            return val.IsEntity() ? val.AsEntity() : TScriptEntityRef{0};
        else if constexpr (std::is_enum_v<T>)
            return static_cast<T>(static_cast<int>(val.IsNumber() ? val.AsNumber() : 0));
        else
            return T{};
    }

    static TScriptValue ToValue(const T &val)
    {
        if constexpr (std::is_same_v<T, bool>)
            return TScriptValue::Bool(val);
        else if constexpr (std::is_integral_v<T>)
            return TScriptValue::Number(static_cast<double>(val));
        else if constexpr (std::is_floating_point_v<T>)
            return TScriptValue::Number(static_cast<double>(val));
        else if constexpr (std::is_same_v<T, TEString>)
            return TScriptValue::String(val);
        else if constexpr (std::is_same_v<T, TEVector2>)
            return TScriptValue::Vec2(val);
        else if constexpr (std::is_same_v<T, TScriptEntityRef>)
            return TScriptValue::Entity(val.entityID);
        else if constexpr (std::is_enum_v<T>)
            return TScriptValue::Number(static_cast<double>(static_cast<int>(val)));
        else
            return TScriptValue::Nil();
    }
};

using TEFunctionThunk = TEFunction<TScriptValue(const TEArray<TScriptValue> &)>;

template <typename Ret, typename... Args>
inline TEFunctionThunk CreateFunctionThunk(Ret (*func)(Args...))
{
    return [func](const TEArray<TScriptValue> &rawArgs) -> TScriptValue
    {
        return [&]<std::size_t... I>(std::index_sequence<I...>) -> TScriptValue
        {
            if constexpr (std::is_void_v<Ret>)
            {
                func(TEValueConverter<std::decay_t<Args>>::FromValue(I < rawArgs.Size() ? rawArgs[I] : TScriptValue())...);
                return TScriptValue::Nil();
            }
            else
            {
                auto res = func(TEValueConverter<std::decay_t<Args>>::FromValue(I < rawArgs.Size() ? rawArgs[I] : TScriptValue())...);
                return TEValueConverter<std::decay_t<Ret>>::ToValue(res);
            }
        }(std::index_sequence_for<Args...>{});
    };
}

class TE_API TEReflectionRegistry
{
public:
    static TEReflectionRegistry &Get();

    void RegisterType(const TEClass &cls)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        m_Classes[cls.GetName()] = cls;
        if (m_RegistrationOwnerIsPlugin)
            m_PluginOwnedClasses.Add(cls.GetName());
    }
    void AddClass(const TEClass &cls) { RegisterType(cls); }

    const TEClass *FindClass(const TEString &name) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Classes.Find(name);
    }

    const TEMap<TEString, TEClass> &GetAllClasses() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Classes;
    }

    void Clear()
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        m_Classes.Clear();
        m_Functions.Clear();
        m_PluginOwnedClasses.Clear();
        m_PluginOwnedFunctions.Clear();
    }

    void SetRegistrationOwnerIsPlugin(bool isPlugin)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        m_RegistrationOwnerIsPlugin = isPlugin;
    }
    bool IsRegistrationOwnerPlugin() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_RegistrationOwnerIsPlugin;
    }

    void ClearPluginRegistrations()
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        for (const auto &clsName : m_PluginOwnedClasses)
        {
            m_Classes.Remove(clsName);
        }
        for (const auto &fnName : m_PluginOwnedFunctions)
        {
            m_Functions.Remove(fnName);
        }
        m_PluginOwnedClasses.Clear();
        m_PluginOwnedFunctions.Clear();
    }

    // Function Registration & Lookup
    void RegisterFunction(const TEString &name, TEFunctionThunk fn)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        m_Functions[name] = fn;
        if (m_RegistrationOwnerIsPlugin)
            m_PluginOwnedFunctions.Add(name);
    }

    const TEFunctionThunk *FindFunction(const TEString &name) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Functions.Find(name);
    }

    const TEMap<TEString, TEFunctionThunk> &GetAllFunctions() const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return m_Functions;
    }

private:
    mutable TEMutex m_Mutex;
    TEMap<TEString, TEClass> m_Classes;
    TEMap<TEString, TEFunctionThunk> m_Functions;
    TESet<TEString> m_PluginOwnedClasses;
    TESet<TEString> m_PluginOwnedFunctions;
    bool m_RegistrationOwnerIsPlugin = false;
};

#define TE_REFLECT_TYPE_NAME(Type) #Type

#define TE_REGISTER_CLASS_BEGIN(ClassType)                                                                             \
    struct ClassType##_Reflector                                                                                       \
    {                                                                                                                  \
        ClassType##_Reflector()                                                                                        \
        {                                                                                                              \
            TEClass cls(#ClassType, "", sizeof(ClassType),                                                             \
                        []() -> void * { return static_cast<void *>(new ClassType()); });

#define TE_REGISTER_CLASS_BEGIN_DERIVED(ClassType, ParentType)                                                         \
    struct ClassType##_Reflector                                                                                       \
    {                                                                                                                  \
        ClassType##_Reflector()                                                                                        \
        {                                                                                                              \
            TEClass cls(#ClassType, #ParentType, sizeof(ClassType),                                                    \
                        []() -> void * { return static_cast<void *>(new ClassType()); });

#define TE_REGISTER_PROPERTY(ClassType, MemberName, MemberType)                                                        \
    cls.AddProperty(TEProperty(                                                                                        \
        #MemberName, #MemberType, offsetof(ClassType, MemberName), sizeof(MemberType),                                 \
        [](const void *inst) -> TEString                                                                               \
        {                                                                                                              \
            const ClassType *obj = reinterpret_cast<const ClassType *>(inst);                                          \
            return TEString::Format("{0}", obj->MemberName);                                                           \
        },                                                                                                             \
        [](void *inst, const TEString &str) -> bool                                                                    \
        {                                                                                                              \
            ClassType *obj = reinterpret_cast<ClassType *>(inst);                                                      \
            return true;                                                                                               \
        }));

#define TE_REGISTER_CLASS_END(ClassType)                                                                               \
    TEReflectionRegistry::Get().RegisterType(cls);                                                                     \
    }                                                                                                                  \
    }                                                                                                                  \
    ;                                                                                                                  \
    static inline ClassType##_Reflector s_##ClassType##_Reflector_Instance;

#define TE_EXPAND_MACRO(x) x
#define TE_STRINGIFY_MACRO(x) #x
#define TE_CONCAT_INNER(a, b) a##b
#define TE_CONCAT(a, b) TE_CONCAT_INNER(a, b)

// -----------------------------------------------------------------------------
// Declarative Function Registration (Matching TEPROPERTY / T_REGISTER_PROPERTY)
// -----------------------------------------------------------------------------
#define TE_FUNCTION_IMPL(NameStr, FuncPtr, Line)                                                                      \
    namespace {                                                                                                        \
    struct TE_CONCAT(TEFuncAutoReg_, Line)                                                                             \
    {                                                                                                                  \
        TE_CONCAT(TEFuncAutoReg_, Line)()                                                                             \
        {                                                                                                              \
            ::TEReflectionRegistry::Get().RegisterFunction(NameStr, ::CreateFunctionThunk(FuncPtr));                   \
        }                                                                                                              \
    };                                                                                                                 \
    static TE_CONCAT(TEFuncAutoReg_, Line) TE_CONCAT(s_TEFuncAutoRegInst_, Line);                                      \
    }

#define TE_FUNCTION(NameStr, FuncPtr) TE_FUNCTION_IMPL(NameStr, FuncPtr, __LINE__)

// Lambda registration macro for custom multi-parameter UI layouts / legacy bindings
#define TE_FUNCTION_LAMBDA_IMPL(NameStr, LambdaFn, Line)                                                              \
    namespace {                                                                                                        \
    struct TE_CONCAT(TEFuncCustomReg_, Line)                                                                           \
    {                                                                                                                  \
        TE_CONCAT(TEFuncCustomReg_, Line)()                                                                            \
        {                                                                                                              \
            ::TEReflectionRegistry::Get().RegisterFunction(NameStr, LambdaFn);                                        \
        }                                                                                                              \
    };                                                                                                                 \
    static TE_CONCAT(TEFuncCustomReg_, Line) TE_CONCAT(s_TEFuncCustomRegInst_, Line);                                 \
    }

#define TE_FUNCTION_LAMBDA(NameStr, LambdaFn) TE_FUNCTION_LAMBDA_IMPL(NameStr, LambdaFn, __LINE__)

// Overload macro dispatcher for T_REGISTER_FUNCTION: supports T_REGISTER_FUNCTION(Class, Method) and T_REGISTER_FUNCTION(NameStr, Lambda)
#define T_REGISTER_FUNCTION_MEMBER(Class, Method) TE_FUNCTION(#Class "." #Method, &Class::Method)
#define T_REGISTER_FUNCTION_LAMBDA(NameStr, Lambda) TE_FUNCTION_LAMBDA(NameStr, Lambda)
#define T_REGISTER_FUNCTION(Arg1, Arg2) T_REGISTER_FUNCTION_LAMBDA(Arg1, Arg2)
