#include "PreRequisites.h"
#include "PropertyDrawers.hpp"
#include "TimeGUIScopes.hpp"
#include "Math/TECurve.hpp"

// ====================================================================================
// TEPropertyDrawerRegistry Implementation (Flat TETypeId-Indexed 3-Tier Dispatch)
// ====================================================================================
TEPropertyDrawerRegistry &TEPropertyDrawerRegistry::Get()
{
    static TEPropertyDrawerRegistry s_Instance;
    return s_Instance;
}

void TEPropertyDrawerRegistry::RegisterTypeDrawer(TETypeId typeId, TEPropertyDrawFn drawFn,
                                                  TEPropertyDrawFn dataValueDrawFn)
{
    if (typeId == TE_INVALID_TYPE_ID)
        return;
    if (typeId >= m_DrawersByTypeId.Num())
        m_DrawersByTypeId.Resize(typeId + 1);
    m_DrawersByTypeId[typeId].NativeFn = TEMove(drawFn);
    if (dataValueDrawFn)
        m_DrawersByTypeId[typeId].DataValueFn = TEMove(dataValueDrawFn);
}

void TEPropertyDrawerRegistry::RegisterTypeDrawerByName(const TEString &typeName, TEPropertyDrawFn drawFn,
                                                        TEPropertyDrawFn dataValueDrawFn)
{
    if (typeName.IsEmpty())
        return;
    TETypeId id = TEReflectionRegistry::Get().InternTypeId(typeName);
    RegisterTypeDrawer(id, TEMove(drawFn), TEMove(dataValueDrawFn));
}

void TEPropertyDrawerRegistry::UnregisterTypeDrawer(TETypeId typeId)
{
    if (typeId > 0 && typeId < m_DrawersByTypeId.Num())
    {
        m_DrawersByTypeId[typeId].NativeFn = nullptr;
        m_DrawersByTypeId[typeId].DataValueFn = nullptr;
    }
}

void TEPropertyDrawerRegistry::UnregisterTypeDrawerByName(const TEString &typeName)
{
    if (typeName.IsEmpty())
        return;
    TETypeId id = TEReflectionRegistry::Get().FindTypeId(typeName);
    if (id != TE_INVALID_TYPE_ID)
        UnregisterTypeDrawer(id);
}

void TEPropertyDrawerRegistry::RegisterKindDrawer(uint8_t typeKind, TEPropertyKindDrawFn drawFn, int32 priority)
{
    if (typeKind < 5 && priority >= m_KindDrawerPriorities[typeKind])
    {
        m_KindDrawers[typeKind] = TEMove(drawFn);
        m_KindDrawerPriorities[typeKind] = priority;
    }
}

void TEPropertyDrawerRegistry::RegisterKindDrawer(TETypeKind typeKind, TEPropertyKindDrawFn drawFn, int32 priority)
{
    RegisterKindDrawer(static_cast<uint8_t>(typeKind), TEMove(drawFn), priority);
}

void TEPropertyDrawerRegistry::RegisterContainerDrawer(TEContainerKind containerKind, TEPropertyContainerDrawFn drawFn,
                                                       int32 priority)
{
    uint8_t idx = static_cast<uint8_t>(containerKind);
    if (idx < 4 && priority >= m_ContainerDrawerPriorities[idx])
    {
        m_ContainerDrawers[idx] = TEMove(drawFn);
        m_ContainerDrawerPriorities[idx] = priority;
    }
}

static thread_local TEArray<const TEPropertyDrawContext *> s_ActiveDrawContextStack;

const TEPropertyDrawContext *TEPropertyDrawerRegistry::GetActiveDrawContext()
{
    return s_ActiveDrawContextStack.IsEmpty() ? nullptr : s_ActiveDrawContextStack.Back();
}

void TEPropertyDrawerRegistry::PushActiveDrawContext(const TEPropertyDrawContext *ctx)
{
    s_ActiveDrawContextStack.Add(ctx);
}

void TEPropertyDrawerRegistry::PopActiveDrawContext()
{
    if (!s_ActiveDrawContextStack.IsEmpty())
        s_ActiveDrawContextStack.PopBack();
}

bool TEPropertyDrawerRegistry::DrawByTypeId(const TEPropertyDrawContext &ctx, void *addr,
                                            const TEString &displayName) const
{
    if (!addr)
        return false;

    const bool readOnly = (ctx.Flags & TEPropertyDraw_ReadOnly) != 0;
    ScopedDisabled disabledGuard(readOnly);
    ScopedPropertyDrawContext ctxGuard(&ctx);

    // Tier 1: ContainerDrawers (Array / Map / Set)
    if (ctx.Container != TEContainerKind::Single)
    {
        uint8_t cIdx = static_cast<uint8_t>(ctx.Container);
        if (cIdx < 4 && m_ContainerDrawers[cIdx])
            return m_ContainerDrawers[cIdx](ctx.KeyTypeId, ctx.TypeId, addr, displayName, ctx);
        return false;
    }

    // Tier 2: Exact TypeDrawers (leaf scalars + decentralized custom overrides)
    if (ctx.TypeId > 0 && ctx.TypeId < m_DrawersByTypeId.Num())
    {
        const TypeDrawerEntry &entry = m_DrawersByTypeId[ctx.TypeId];
        if ((ctx.Flags & TEPropertyDraw_DataValue) != 0 && entry.DataValueFn)
            return entry.DataValueFn(addr, displayName);
        if (entry.NativeFn)
            return entry.NativeFn(addr, displayName);
    }

    // Tier 3: Generic Reflection KindDrawers (Enum / BitmaskEnum / Struct / Class / Asset)
    const TETypeDescriptor *desc = TEReflectionRegistry::Get().FindDescriptor(ctx.TypeId);
    if (desc)
    {
        uint8_t kIdx = static_cast<uint8_t>(desc->Kind);
        if (kIdx < 5 && m_KindDrawers[kIdx])
            return m_KindDrawers[kIdx](ctx.TypeId, addr, displayName, ctx);
    }
    return false;
}

bool TEPropertyDrawerRegistry::DrawByTypeId(TETypeId typeId, void *addr, const TEString &displayName,
                                            TEContainerKind container, TETypeId keyTypeId, uint32_t drawFlags,
                                            size_t fieldSize) const
{
    TEPropertyDrawContext ctx;
    ctx.TypeId = typeId;
    ctx.KeyTypeId = keyTypeId;
    ctx.Container = container;
    ctx.Flags = drawFlags;
    ctx.FieldSize = fieldSize;
    return DrawByTypeId(ctx, addr, displayName);
}

bool TEPropertyDrawerRegistry::DrawByTypeName(const TEString &typeName, void *addr, const TEString &displayName,
                                              TEContainerKind container, TETypeId keyTypeId, uint32_t drawFlags,
                                              size_t fieldSize) const
{
    if (typeName.IsEmpty())
        return false;
    TETypeId id = TEReflectionRegistry::Get().FindTypeId(typeName);
    if (id == TE_INVALID_TYPE_ID)
        return false;
    return DrawByTypeId(id, addr, displayName, container, keyTypeId, drawFlags, fieldSize);
}

bool TEPropertyDrawerRegistry::DrawReflectedStruct(const TEString &typeName, void *instance,
                                                   const TEString &filterQuery, bool drawEditorActions) const
{
    if (!instance || typeName.IsEmpty())
        return false;

    auto &reg = TEReflectionRegistry::Get();
    const TEArray<TEProperty> *props = nullptr;
    const TEClass *ownerClass = reg.FindClass(typeName);
    const TEStruct *ownerStruct = nullptr;
    if (ownerClass)
    {
        props = &ownerClass->GetProperties();
    }
    else if (const TEStruct *st = reg.FindStruct(typeName))
    {
        ownerStruct = st;
        props = &st->Properties;
    }

    if (!props || props->IsEmpty())
        return drawEditorActions ? DrawEditorActions(typeName, instance, filterQuery) : false;

    bool changed = false;
    TEString lastCategory;
    const TEString lowerFilter = filterQuery.ToLower();

    auto resolveStructSymbol = [ownerStruct, instance](const TEString &symbol, TEString &outVal) -> bool
    {
        if (!ownerStruct || !instance)
            return false;
        for (size_t pi = 0; pi < ownerStruct->Properties.Num(); ++pi)
        {
            const TEProperty &sp = ownerStruct->Properties[pi];
            if (sp.GetName() != symbol)
                continue;
            const uint8 *base = TECast<const uint8 *>(instance);
            const void *ptr = base + sp.GetOffset();
            const TEString &tName = sp.GetTypeName();
            if (tName == "bool")
            {
                outVal = (*TECast<const bool *>(ptr)) ? "true" : "false";
                return true;
            }
            if (tName == "int" || tName == "int32" || tName == "int32_t")
            {
                outVal = TEString::FromInt(*TECast<const int32 *>(ptr));
                return true;
            }
            if (tName == "float" || tName == "float32")
            {
                outVal = TEString::FromFloat(*TECast<const float32 *>(ptr), 4);
                return true;
            }
            if (tName == "TEString")
            {
                outVal = *TECast<const TEString *>(ptr);
                return true;
            }
            return false;
        }
        return false;
    };

    for (size_t i = 0; i < props->Num(); ++i)
    {
        const TEProperty &prop = (*props)[i];
        const TEString &disp = prop.GetDisplayName().IsEmpty() ? prop.GetName() : prop.GetDisplayName();
        if (!lowerFilter.IsEmpty())
        {
            if (!disp.ToLower().Contains(lowerFilter) && !prop.GetName().ToLower().Contains(lowerFilter) &&
                !prop.GetCategory().ToLower().Contains(lowerFilter))
                continue;
        }

        const bool condMet = ownerClass ? prop.EvaluateEditCondition(ownerClass, instance)
                                        : prop.EvaluateEditConditionWithResolver(resolveStructSymbol, instance);
        if (!condMet && prop.IsEditConditionHides())
            continue;

        if (!prop.GetCategory().IsEmpty() && prop.GetCategory() != lastCategory)
        {
            lastCategory = prop.GetCategory();
            TimeGUIToolkit::SectionHeader(lastCategory);
        }

        uint8 *basePtr = TECast<uint8 *>(instance);
        void *fieldPtr = basePtr + prop.GetOffset();
        const uint32_t flags = (prop.IsReadOnly() || !condMet) ? TEPropertyDraw_ReadOnly : TEPropertyDraw_None;
        TEPropertyDrawContext propCtx = TEPropertyDrawContext::FromProperty(prop, flags);
        if (propCtx.TypeId == TE_INVALID_TYPE_ID && !prop.GetTypeName().IsEmpty())
            propCtx.TypeId = reg.FindTypeId(prop.GetTypeName());

        ScopedID propScope(prop.GetName());
        bool propEdited = false;
        if (prop.HasDrawFunc())
        {
            ScopedDisabled dis(flags & TEPropertyDraw_ReadOnly);
            ScopedPropertyDrawContext ctxGuard(&propCtx);
            propEdited = prop.Draw(instance, disp);
        }
        else if (propCtx.TypeId != TE_INVALID_TYPE_ID)
        {
            propEdited = DrawByTypeId(propCtx, fieldPtr, disp);
        }
        if (!prop.GetTooltip().IsEmpty() && TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip(prop.GetTooltip());
        if (propEdited)
            changed = true;
    }

    if (drawEditorActions && DrawEditorActions(typeName, instance, filterQuery))
        changed = true;

    return changed;
}

bool TEPropertyDrawerRegistry::DrawEditorActions(const TEString &typeName, void *instance,
                                                 const TEString &filterQuery,
                                                 const TEFunction<void(const TEString &)> &onBeforeInvoke,
                                                 const TEFunction<void(const TEString &)> &onAfterInvoke) const
{
    if (!instance || typeName.IsEmpty())
        return false;

    const TEClass *ownerClass = TEReflectionRegistry::Get().FindClass(typeName);
    if (!ownerClass || !ownerClass->HasEditorMethods())
        return false;

    const TEArray<TEFunctionDesc> &methods = ownerClass->GetMethods();
    const TEArray<uint32_t> &indices = ownerClass->GetEditorMethodIndices();
    const TEString lowerFilter = filterQuery.ToLower();

    ScopedID actionScope("__CallInEditor");
    bool invoked = false;
    bool rowOpen = false;
    int32 rowCount = 0;
    TEString lastCategory;

    auto closeRow = [&]()
    {
        if (rowOpen)
        {
            TimeGUI::EndRow();
            rowOpen = false;
            rowCount = 0;
        }
    };

    for (size_t i = 0; i < indices.Num(); ++i)
    {
        const uint32_t methodIdx = indices[i];
        if (methodIdx >= methods.Num())
            continue;
        const TEFunctionDesc &method = methods[methodIdx];
        if (!method.IsValid() || !method.Params.IsEmpty() || method.IsStatic())
            continue;

        const TEString &label = method.DisplayName.IsEmpty() ? method.Name : method.DisplayName;
        const TEString &tooltip = method.GetTooltip();
        if (!lowerFilter.IsEmpty())
        {
            if (!label.ToLower().Contains(lowerFilter) && !method.Name.ToLower().Contains(lowerFilter) &&
                !method.Category.ToLower().Contains(lowerFilter) && !tooltip.ToLower().Contains(lowerFilter))
                continue;
        }

        if (!method.Category.IsEmpty() && method.Category != lastCategory)
        {
            closeRow();
            lastCategory = method.Category;
            TimeGUIToolkit::SectionHeader(lastCategory);
        }

        if (!rowOpen)
        {
            TimeGUI::Spacer(TEVector2(0.0f, 4.0f));
            TimeGUI::BeginRow(6.0f);
            rowOpen = true;
            rowCount = 0;
        }

        const TEString buttonLabel = label + "##" + method.Name;
        const bool clicked = TimeGUI::Button(buttonLabel);
        if (!tooltip.IsEmpty() && TimeGUI::IsItemHovered())
            TimeGUI::SetTooltip(tooltip);

        if (clicked)
        {
            if (onBeforeInvoke)
                onBeforeInvoke(label);
            method.CallOn(instance, TESpan<const TScriptValue>{});
            if (onAfterInvoke)
                onAfterInvoke(label);
            invoked = true;
        }

        ++rowCount;
        if (rowCount >= 2)
            closeRow();
    }

    closeRow();
    return invoked;
}

bool TEPropertyDrawerRegistry::HasTypeDrawer(TETypeId typeId) const
{
    return typeId > 0 && typeId < m_DrawersByTypeId.Num() &&
           (m_DrawersByTypeId[typeId].NativeFn != nullptr || m_DrawersByTypeId[typeId].DataValueFn != nullptr);
}

bool TEPropertyDrawerRegistry::HasKindDrawer(TETypeKind typeKind) const
{
    const uint8_t k = static_cast<uint8_t>(typeKind);
    return k < 5 && m_KindDrawers[k] != nullptr;
}

bool TEPropertyDrawerRegistry::HasContainerDrawer(TEContainerKind containerKind) const
{
    const uint8_t c = static_cast<uint8_t>(containerKind);
    return c < 4 && m_ContainerDrawers[c] != nullptr;
}

void TEPropertyDrawerRegistry::Clear()
{
    m_DrawersByTypeId.Clear();
    for (int i = 0; i < 5; ++i)
    {
        m_KindDrawers[i] = nullptr;
        m_KindDrawerPriorities[i] = -1;
    }
    for (int i = 0; i < 4; ++i)
    {
        m_ContainerDrawers[i] = nullptr;
        m_ContainerDrawerPriorities[i] = -1;
    }
}

// ====================================================================================
// Metadata-Aware Scalar Drawers (Toggle/Checkbox + Styled Sliders + Clamped Drags)
// ====================================================================================
static UISliderLayout MapPropSliderLayout(TEPropertySliderType type)
{
    switch (type)
    {
    case TEPropertySliderType::LabelLeft:
        return UISliderLayout::LabelLeft;
    case TEPropertySliderType::LabelRight:
        return UISliderLayout::LabelRight;
    case TEPropertySliderType::LabelAbove:
        return UISliderLayout::LabelAbove;
    case TEPropertySliderType::Bare:
        return UISliderLayout::Bare;
    case TEPropertySliderType::Overlay:
    case TEPropertySliderType::None:
    default:
        return UISliderLayout::Overlay;
    }
}

static UISliderThumbShape MapPropSliderThumb(TEPropertySliderThumb thumb)
{
    switch (thumb)
    {
    case TEPropertySliderThumb::Circle:
        return UISliderThumbShape::Circle;
    case TEPropertySliderThumb::Rect:
        return UISliderThumbShape::Rect;
    case TEPropertySliderThumb::Image:
        return UISliderThumbShape::Image;
    case TEPropertySliderThumb::Pill:
    default:
        return UISliderThumbShape::Pill;
    }
}

static double ClampDoubleByCtx(double v, const TEPropertyDrawContext *ctx)
{
    if (!ctx)
        return v;
    if (ctx->HasClampMin && v < ctx->ClampMin)
        v = ctx->ClampMin;
    if (ctx->HasClampMax && v > ctx->ClampMax)
        v = ctx->ClampMax;
    return v;
}

static bool DrawSignedIntImpl(int64 &val, int64 typeMin, int64 typeMax, const TEString &displayName,
                              const TEPropertyDrawContext *ctx)
{
    int64 effMin = typeMin;
    int64 effMax = typeMax;
    if (ctx && ctx->HasClampMin)
    {
        const int64 cMin = static_cast<int64>(ctx->ClampMin);
        if (cMin > effMin)
            effMin = cMin;
    }
    if (ctx && ctx->HasClampMax)
    {
        const int64 cMax = static_cast<int64>(ctx->ClampMax);
        if (cMax < effMax)
            effMax = cMax;
    }
    if (effMin > effMax)
        effMax = effMin;

    const int64 clampedIn = val < effMin ? effMin : (val > effMax ? effMax : val);
    int32 tmp = static_cast<int32>(clampedIn < -2147483647LL ? -2147483647LL
                                                             : (clampedIn > 2147483647LL ? 2147483647LL : clampedIn));

    TEPropertyDrawerLayout::BeginRow(displayName, 145.0f, ctx ? ctx->Tooltip : TEString());
    bool edited = false;
    if (ctx && ctx->SliderType != TEPropertySliderType::None && ctx->HasClampMin && ctx->HasClampMax)
    {
        SliderConfig cfg;
        cfg.Min = static_cast<float>(effMin);
        cfg.Max = static_cast<float>(effMax);
        cfg.Layout = MapPropSliderLayout(ctx->SliderType);
        cfg.ThumbShape = MapPropSliderThumb(ctx->SliderThumb);
        cfg.Width = UIDimension::Grow();
        edited = TimeGUI::SliderInt("##val", &tmp, cfg);
    }
    else
    {
        const bool hasBoth = (ctx && ctx->HasClampMin && ctx->HasClampMax) || (typeMin > -2147483647LL && typeMax < 2147483647LL);
        const int32 dragMin = hasBoth ? static_cast<int32>(effMin < -2147483647LL ? -2147483647LL : effMin) : 0;
        const int32 dragMax = hasBoth ? static_cast<int32>(effMax > 2147483647LL ? 2147483647LL : effMax) : 0;
        edited = TimeGUI::DragInt("##val", &tmp, 1.0f, dragMin, dragMax);
    }
    TEPropertyDrawerLayout::EndRow();

    if (edited)
    {
        int64 nextVal = static_cast<int64>(tmp);
        if (nextVal < effMin)
            nextVal = effMin;
        if (nextVal > effMax)
            nextVal = effMax;
        val = nextVal;
    }
    return edited;
}

static bool DrawUnsignedIntImpl(uint64 &val, uint64 typeMax, const TEString &displayName,
                                const TEPropertyDrawContext *ctx)
{
    uint64 effMin = 0ULL;
    uint64 effMax = typeMax;
    if (ctx && ctx->HasClampMin && ctx->ClampMin > 0.0)
    {
        const uint64 cMin = static_cast<uint64>(ctx->ClampMin);
        if (cMin > effMin)
            effMin = cMin;
    }
    if (ctx && ctx->HasClampMax && ctx->ClampMax >= 0.0)
    {
        const uint64 cMax = static_cast<uint64>(ctx->ClampMax);
        if (cMax < effMax)
            effMax = cMax;
    }
    if (effMin > effMax)
        effMax = effMin;

    const uint64 clampedIn = val < effMin ? effMin : (val > effMax ? effMax : val);
    int32 tmp = static_cast<int32>(clampedIn > 2147483647ULL ? 2147483647ULL : clampedIn);

    TEPropertyDrawerLayout::BeginRow(displayName, 145.0f, ctx ? ctx->Tooltip : TEString());
    bool edited = false;
    if (ctx && ctx->SliderType != TEPropertySliderType::None && ctx->HasClampMin && ctx->HasClampMax)
    {
        SliderConfig cfg;
        cfg.Min = static_cast<float>(effMin);
        cfg.Max = static_cast<float>(effMax > 2147483647ULL ? 2147483647ULL : effMax);
        cfg.Layout = MapPropSliderLayout(ctx->SliderType);
        cfg.ThumbShape = MapPropSliderThumb(ctx->SliderThumb);
        cfg.Width = UIDimension::Grow();
        edited = TimeGUI::SliderInt("##val", &tmp, cfg);
    }
    else
    {
        const int32 dragMin = static_cast<int32>(effMin > 2147483647ULL ? 2147483647ULL : effMin);
        const int32 dragMax = static_cast<int32>(effMax > 2147483647ULL ? 2147483647ULL : effMax);
        edited = TimeGUI::DragInt("##val", &tmp, 1.0f, dragMin, dragMax);
    }
    TEPropertyDrawerLayout::EndRow();

    if (edited)
    {
        uint64 nextVal = tmp >= 0 ? static_cast<uint64>(tmp) : 0ULL;
        if (nextVal < effMin)
            nextVal = effMin;
        if (nextVal > effMax)
            nextVal = effMax;
        val = nextVal;
    }
    return edited;
}

bool TEPropertyDrawerScalarHelpers::DrawBool(bool *val, const TEString &displayName, const TEPropertyDrawContext *ctx)
{
    TEPropertyDrawerLayout::BeginRow(displayName, 145.0f, ctx ? ctx->Tooltip : TEString());
    const bool useCheckbox = ctx && (ctx->BoolStyle == TEPropertyBoolStyle::Checkbox);
    const bool edited = useCheckbox ? TimeGUI::Checkbox("##val", val) : TimeGUI::ToggleSwitch("##val", val);
    TEPropertyDrawerLayout::EndRow();
    return edited;
}

bool TEPropertyDrawerScalarHelpers::DrawInt8(int8 *val, const TEString &displayName, const TEPropertyDrawContext *ctx)
{
    int64 tmp = static_cast<int64>(*val);
    if (DrawSignedIntImpl(tmp, -128LL, 127LL, displayName, ctx))
    {
        *val = static_cast<int8>(tmp);
        return true;
    }
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawUInt8(uint8 *val, const TEString &displayName, const TEPropertyDrawContext *ctx)
{
    uint64 tmp = static_cast<uint64>(*val);
    if (DrawUnsignedIntImpl(tmp, 255ULL, displayName, ctx))
    {
        *val = static_cast<uint8>(tmp);
        return true;
    }
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawInt16(int16 *val, const TEString &displayName, const TEPropertyDrawContext *ctx)
{
    int64 tmp = static_cast<int64>(*val);
    if (DrawSignedIntImpl(tmp, -32768LL, 32767LL, displayName, ctx))
    {
        *val = static_cast<int16>(tmp);
        return true;
    }
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawUInt16(uint16 *val, const TEString &displayName,
                                               const TEPropertyDrawContext *ctx)
{
    uint64 tmp = static_cast<uint64>(*val);
    if (DrawUnsignedIntImpl(tmp, 65535ULL, displayName, ctx))
    {
        *val = static_cast<uint16>(tmp);
        return true;
    }
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawInt32(int32 *val, const TEString &displayName, const TEPropertyDrawContext *ctx)
{
    int64 tmp = static_cast<int64>(*val);
    if (DrawSignedIntImpl(tmp, -2147483647LL - 1LL, 2147483647LL, displayName, ctx))
    {
        *val = static_cast<int32>(tmp);
        return true;
    }
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawInt64(int64 *val, const TEString &displayName, const TEPropertyDrawContext *ctx)
{
    int64 tmp = *val;
    if (DrawSignedIntImpl(tmp, -2147483647LL, 2147483647LL, displayName, ctx))
    {
        *val = tmp;
        return true;
    }
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawUInt32(uint32 *val, const TEString &displayName,
                                               const TEPropertyDrawContext *ctx)
{
    uint64 tmp = static_cast<uint64>(*val);
    if (DrawUnsignedIntImpl(tmp, 2147483647ULL, displayName, ctx))
    {
        *val = static_cast<uint32>(tmp);
        return true;
    }
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawUInt64(uint64 *val, const TEString &displayName,
                                               const TEPropertyDrawContext *ctx)
{
    if (ctx && (ctx->HasClampMin || ctx->HasClampMax || ctx->SliderType != TEPropertySliderType::None))
    {
        uint64 tmp = *val;
        if (DrawUnsignedIntImpl(tmp, 2147483647ULL, displayName, ctx))
        {
            *val = tmp;
            return true;
        }
        return false;
    }
    TEPropertyDrawerLayout::BeginRow(displayName, 145.0f, ctx ? ctx->Tooltip : TEString());
    TimeGUI::Text(TEString::FromUInt64(*val));
    TEPropertyDrawerLayout::EndRow();
    return false;
}

bool TEPropertyDrawerScalarHelpers::DrawFloat32(float32 *val, const TEString &displayName,
                                                const TEPropertyDrawContext *ctx)
{
    float32 tmp = static_cast<float32>(ClampDoubleByCtx(static_cast<double>(*val), ctx));
    TEPropertyDrawerLayout::BeginRow(displayName, 145.0f, ctx ? ctx->Tooltip : TEString());
    bool edited = false;
    if (ctx && ctx->SliderType != TEPropertySliderType::None && ctx->HasClampMin && ctx->HasClampMax)
    {
        SliderConfig cfg;
        cfg.Min = static_cast<float>(ctx->ClampMin);
        cfg.Max = static_cast<float>(ctx->ClampMax);
        cfg.Layout = MapPropSliderLayout(ctx->SliderType);
        cfg.ThumbShape = MapPropSliderThumb(ctx->SliderThumb);
        cfg.Width = UIDimension::Grow();
        edited = TimeGUI::SliderFloat("##val", &tmp, cfg);
    }
    else
    {
        const bool hasBoth = ctx && ctx->HasClampMin && ctx->HasClampMax;
        const float minV = hasBoth ? static_cast<float>(ctx->ClampMin) : 0.0f;
        const float maxV = hasBoth ? static_cast<float>(ctx->ClampMax) : 0.0f;
        edited = TimeGUI::DragFloat("##val", &tmp, 0.1f, minV, maxV);
    }
    TEPropertyDrawerLayout::EndRow();

    if (edited)
        *val = static_cast<float32>(ClampDoubleByCtx(static_cast<double>(tmp), ctx));
    return edited;
}

bool TEPropertyDrawerScalarHelpers::DrawFloat64(float64 *val, const TEString &displayName,
                                                const TEPropertyDrawContext *ctx)
{
    float32 tmp = static_cast<float32>(ClampDoubleByCtx(*val, ctx));
    TEPropertyDrawerLayout::BeginRow(displayName, 145.0f, ctx ? ctx->Tooltip : TEString());
    bool edited = false;
    if (ctx && ctx->SliderType != TEPropertySliderType::None && ctx->HasClampMin && ctx->HasClampMax)
    {
        SliderConfig cfg;
        cfg.Min = static_cast<float>(ctx->ClampMin);
        cfg.Max = static_cast<float>(ctx->ClampMax);
        cfg.Layout = MapPropSliderLayout(ctx->SliderType);
        cfg.ThumbShape = MapPropSliderThumb(ctx->SliderThumb);
        cfg.Width = UIDimension::Grow();
        edited = TimeGUI::SliderFloat("##val", &tmp, cfg);
    }
    else
    {
        const bool hasBoth = ctx && ctx->HasClampMin && ctx->HasClampMax;
        const float minV = hasBoth ? static_cast<float>(ctx->ClampMin) : 0.0f;
        const float maxV = hasBoth ? static_cast<float>(ctx->ClampMax) : 0.0f;
        edited = TimeGUI::DragFloat("##val", &tmp, 0.1f, minV, maxV);
    }
    TEPropertyDrawerLayout::EndRow();

    if (edited)
        *val = ClampDoubleByCtx(static_cast<double>(tmp), ctx);
    return edited;
}

// ====================================================================================
// Decentralized Built-In Leaf Scalar & Compact Override Registrations
// ====================================================================================
static bool DrawObjectIdProperty(void *addr, const TEString &displayName)
{
    uint64 *handle = TECast<uint64 *>(addr);
    int32 v = static_cast<int32>(*handle);
    TEPropertyDrawerLayout::BeginRow(displayName);
    bool edited = TimeGUI::DragInt("##objid", &v, 1.0f, 0, 2147483647);
    if (edited)
        *handle = v >= 0 ? static_cast<uint64>(v) : 0ULL;
    TEPropertyDrawerLayout::EndRow();
    return edited;
}

static bool DrawCurveFloatSummary(void *addr, const TEString &displayName)
{
    const auto *curve = TECast<const TECurveFloat *>(addr);
    TEPropertyDrawerLayout::BeginRow(displayName);
    TimeGUI::TextMuted("FloatCurve (" + TEString::FromInt(static_cast<int>(curve->Keys.Num())) + " keys)");
    TEPropertyDrawerLayout::EndRow();
    return false;
}

static bool DrawCurveVectorSummary(void *addr, const TEString &displayName)
{
    const auto *curve = TECast<const TECurveVector *>(addr);
    TEPropertyDrawerLayout::BeginRow(displayName);
    TimeGUI::TextMuted("VectorCurve (X:" + TEString::FromInt(static_cast<int>(curve->X.Keys.Num())) +
                       " Y:" + TEString::FromInt(static_cast<int>(curve->Y.Keys.Num())) +
                       " Z:" + TEString::FromInt(static_cast<int>(curve->Z.Keys.Num())) + ")");
    TEPropertyDrawerLayout::EndRow();
    return false;
}

static bool DrawCurveColorSummary(void *addr, const TEString &displayName)
{
    const auto *curve = TECast<const TECurveColor *>(addr);
    TEPropertyDrawerLayout::BeginRow(displayName);
    TimeGUI::TextMuted("ColorCurve (R:" + TEString::FromInt(static_cast<int>(curve->R.Keys.Num())) + " keys)");
    TEPropertyDrawerLayout::EndRow();
    return false;
}

static bool DrawRuntimeFloatCurve(void *addr, const TEString &displayName)
{
    auto *rt = TECast<TERuntimeFloatCurve *>(addr);
    TEPropertyDrawerLayout::BeginRow(displayName);
    bool edited = TimeGUI::InputText("##extcurve", rt->ExternalCurvePath, "External curve path (optional)...");
    TEPropertyDrawerLayout::EndRow();
    return edited;
}

static bool DrawRuntimeVectorCurve(void *addr, const TEString &displayName)
{
    auto *rt = TECast<TERuntimeVectorCurve *>(addr);
    TEPropertyDrawerLayout::BeginRow(displayName);
    bool edited = TimeGUI::InputText("##extvcurve", rt->ExternalCurvePath, "External vector curve path...");
    TEPropertyDrawerLayout::EndRow();
    return edited;
}

static bool DrawRuntimeColorCurve(void *addr, const TEString &displayName)
{
    auto *rt = TECast<TERuntimeColorCurve *>(addr);
    TEPropertyDrawerLayout::BeginRow(displayName);
    bool edited = TimeGUI::InputText("##extccurve", rt->ExternalCurvePath, "External color curve path...");
    TEPropertyDrawerLayout::EndRow();
    return edited;
}

// Leaf scalars (both C++ names and reflection Primitive names)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(BoolCpp, "bool", &TEPropertyDrawer<bool>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(BoolRef, "Bool", &TEPropertyDrawer<bool>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int8Cpp, "int8", &TEPropertyDrawer<int8>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int8T, "int8_t", &TEPropertyDrawer<int8>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt8Cpp, "uint8", &TEPropertyDrawer<uint8>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt8T, "uint8_t", &TEPropertyDrawer<uint8>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int16Cpp, "int16", &TEPropertyDrawer<int16>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int16T, "int16_t", &TEPropertyDrawer<int16>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt16Cpp, "uint16", &TEPropertyDrawer<uint16>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt16T, "uint16_t", &TEPropertyDrawer<uint16>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(IntCpp, "int", &TEPropertyDrawer<int32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int32Cpp, "int32", &TEPropertyDrawer<int32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int32T, "int32_t", &TEPropertyDrawer<int32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(IntRef, "Int", &TEPropertyDrawer<int32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int64Cpp, "int64", &TEPropertyDrawer<int64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int64T, "int64_t", &TEPropertyDrawer<int64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Int64Ref, "Int64", &TEPropertyDrawer<int64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt32Cpp, "uint32", &TEPropertyDrawer<uint32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt32T, "uint32_t", &TEPropertyDrawer<uint32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UIntRef, "UInt", &TEPropertyDrawer<uint32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt64Cpp, "uint64", &TEPropertyDrawer<uint64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt64T, "uint64_t", &TEPropertyDrawer<uint64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(UInt64Ref, "UInt64", &TEPropertyDrawer<uint64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(FloatCpp, "float", &TEPropertyDrawer<float32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Float32Cpp, "float32", &TEPropertyDrawer<float32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(FloatRef, "Float", &TEPropertyDrawer<float32>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(DoubleCpp, "double", &TEPropertyDrawer<float64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Float64Cpp, "float64", &TEPropertyDrawer<float64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(DoubleRef, "Double", &TEPropertyDrawer<float64>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(TEStringCpp, "TEString", &TEPropertyDrawer<TEString>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(StringRef, "String", &TEPropertyDrawer<TEString>::Draw)

// Compact overrides (Vectors, Color, Transform, ObjectRef, Curves)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Vec2Cpp, "TEVector2", &TEPropertyDrawer<TEVector2>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Vec2Ref, "Vector2", &TEPropertyDrawer<TEVector2>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Vec3Cpp, "TEVector", &TEPropertyDrawer<TEVector>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Vec3Ref, "Vector3", &TEPropertyDrawer<TEVector>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Vec4Cpp, "TEVector4", &TEPropertyDrawer<TEVector4>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(Vec4Ref, "Vector4", &TEPropertyDrawer<TEVector4>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(ColorCpp, "TEColor", &TEPropertyDrawer<TEColor>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(ColorRef, "Color", &TEPropertyDrawer<TEColor>::Draw)
TE_REGISTER_PROPERTY_DRAWER(TERotator, &TEPropertyDrawer<TERotator>::Draw)
TE_REGISTER_PROPERTY_DRAWER(TEScale, &TEPropertyDrawer<TEScale>::Draw)
TE_REGISTER_PROPERTY_DRAWER(TETransform, &TEPropertyDrawer<TETransform>::Draw)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(ObjectRefAlias, "Object", &DrawObjectIdProperty)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(ObjectRef2Alias, "ObjectRef", &DrawObjectIdProperty)
TE_REGISTER_PROPERTY_DRAWER_ALIAS(EntityRefAlias, "Entity", &DrawObjectIdProperty)
TE_REGISTER_PROPERTY_DRAWER(TECurveFloat, &DrawCurveFloatSummary)
TE_REGISTER_PROPERTY_DRAWER(TECurveVector, &DrawCurveVectorSummary)
TE_REGISTER_PROPERTY_DRAWER(TECurveColor, &DrawCurveColorSummary)
TE_REGISTER_PROPERTY_DRAWER(TERuntimeFloatCurve, &DrawRuntimeFloatCurve)
TE_REGISTER_PROPERTY_DRAWER(TERuntimeVectorCurve, &DrawRuntimeVectorCurve)
TE_REGISTER_PROPERTY_DRAWER(TERuntimeColorCurve, &DrawRuntimeColorCurve)

// ====================================================================================
// Generic Reflection KindDrawers (Enum / BitmaskEnum / Native Struct / Native Class / Asset)
// ====================================================================================
static int64_t ReadEnumValue(const void *addr, size_t fieldSize)
{
    if (fieldSize == 1)
        return static_cast<int64_t>(*TECast<const uint8 *>(addr));
    if (fieldSize == 2)
        return static_cast<int64_t>(*TECast<const uint16 *>(addr));
    if (fieldSize == 4)
        return static_cast<int64_t>(*TECast<const int32 *>(addr));
    return *TECast<const int64 *>(addr);
}

static void WriteEnumValue(void *addr, size_t fieldSize, int64_t value)
{
    if (fieldSize == 1)
        *TECast<uint8 *>(addr) = static_cast<uint8>(value);
    else if (fieldSize == 2)
        *TECast<uint16 *>(addr) = static_cast<uint16>(value);
    else if (fieldSize == 4)
        *TECast<int32 *>(addr) = static_cast<int32>(value);
    else
        *TECast<int64 *>(addr) = value;
}

static bool DrawEnumKind(TETypeId typeId, void *addr, const TEString &displayName, const TEPropertyDrawContext &ctx)
{
    auto &reg = TEReflectionRegistry::Get();
    const TEString &typeName = reg.GetTypeName(typeId);
    const TEReflectedEnum *en = reg.FindEnum(typeName);
    int64_t currentVal = ReadEnumValue(addr, ctx.FieldSize);
    bool changed = false;

    TEPropertyDrawerLayout::BeginRow(displayName, 145.0f, ctx.Tooltip);
    if (en && en->Entries.Num() > 0)
    {
        if (en->IsBitmask)
        {
            const TEString preview = en->FormatFlags(currentVal);
            if (TimeGUI::BeginCombo("##enum_flags", preview))
            {
                if (TimeGUI::Button(currentVal == 0 ? "> None (Clear)" : "  None (Clear)"))
                {
                    currentVal = 0;
                    changed = true;
                }
                TimeGUI::Separator();
                for (size_t i = 0; i < en->Entries.Num(); ++i)
                {
                    const TEEnumEntry &entry = en->Entries[i];
                    if (entry.Value == 0)
                        continue;
                    bool hasFlag = (currentVal & entry.Value) == entry.Value;
                    TEString checkLabel = entry.DisplayName + "##flag_" + TEString::FromInt64(entry.Value);
                    if (TimeGUI::Checkbox(checkLabel, &hasFlag))
                    {
                        if (hasFlag)
                            currentVal |= entry.Value;
                        else
                            currentVal &= ~entry.Value;
                        changed = true;
                    }
                }
                TimeGUI::EndCombo();
            }
        }
        else
        {
            TEString current = en->FindDisplayNameByValue(currentVal);
            if (current.IsEmpty())
                current = en->Entries[0].DisplayName;
            if (TimeGUI::BeginCombo("##enum_val", current))
            {
                for (size_t i = 0; i < en->Entries.Num(); ++i)
                {
                    const TEEnumEntry &entry = en->Entries[i];
                    bool selected = (currentVal == entry.Value);
                    if (TimeGUI::Button((selected ? "> " : "  ") + entry.DisplayName))
                    {
                        currentVal = entry.Value;
                        changed = true;
                    }
                }
                TimeGUI::EndCombo();
            }
        }
    }
    else
    {
        int32 tmp = static_cast<int32>(currentVal);
        if (TimeGUI::DragInt("##enum_raw", &tmp))
        {
            currentVal = static_cast<int64_t>(tmp);
            changed = true;
        }
    }
    TEPropertyDrawerLayout::EndRow();

    if (changed)
        WriteEnumValue(addr, ctx.FieldSize, currentVal);
    return changed;
}

static bool DrawNativeStructKind(TETypeId typeId, void *addr, const TEString &displayName,
                                 const TEPropertyDrawContext &ctx)
{
    (void)ctx;
    const TEString &typeName = TEReflectionRegistry::Get().GetTypeName(typeId);
    const TEString cleanLabel = TEPropertyDrawerLayout::CleanDisplayLabel(displayName);
    const TEString header = (cleanLabel.IsEmpty() ? typeName : cleanLabel) + " (" + typeName + ")###struct_" +
                            displayName + "_" + typeName;
    bool changed = false;
    if (TimeGUI::TreeNode(header))
    {
        changed = TEPropertyDrawerRegistry::Get().DrawReflectedStruct(typeName, addr);
        TimeGUI::TreePop();
    }
    return changed;
}

static bool DrawNativeAssetKind(TETypeId typeId, void *addr, const TEString &displayName,
                                const TEPropertyDrawContext &ctx)
{
    (void)ctx;
    auto &reg = TEReflectionRegistry::Get();
    const TEString &typeName = reg.GetTypeName(typeId);
    uint64 *handlePtr = TECast<uint64 *>(addr);
    TEString path = *handlePtr != NullAssetHandle ? TEPropertyDrawerAssetHelpers::GetAssetPath(*handlePtr) : TEString();
    TEString ext = ".teasset";
    const TEArray<TEString> exts = reg.GetExtensionsForAssetType(typeName);
    if (!exts.IsEmpty())
        ext = exts[0];
    return TEPropertyDrawerAssetHelpers::DrawAssetPicker(displayName, ext, path, *handlePtr, typeName);
}

static bool s_CoreKindDrawersRegistered = []()
{
    auto &reg = TEPropertyDrawerRegistry::Get();
    reg.RegisterKindDrawer(TETypeKind::Enum, &DrawEnumKind);
    reg.RegisterKindDrawer(TETypeKind::Struct, &DrawNativeStructKind);
    reg.RegisterKindDrawer(TETypeKind::Class, &DrawNativeStructKind);
    reg.RegisterKindDrawer(TETypeKind::Asset, &DrawNativeAssetKind);
    return true;
}();
