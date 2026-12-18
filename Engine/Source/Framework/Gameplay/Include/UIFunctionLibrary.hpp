#pragma once
#include "PreRequisites.h"
#include "TFunctionLibrary.hpp"
#include "MathUtils.hpp"

class TE_API UIFunctionLibrary : public TFunctionLibrary
{
public:
    inline static const TEString StaticClassName = "UIFunctionLibrary";

    // Widget Lifecycle & Viewport Stacking
    static bool LoadUIAsset(uint32_t entityID, const TEString &assetPath);
    static void SetVisible(uint32_t entityID, bool visible);
    static bool IsVisible(uint32_t entityID);
    static void PushScreen(uint32_t entityID, const TEString &screenAssetPath);
    static void PopScreen(uint32_t entityID);
    static void ActivateWidget(uint32_t entityID);
    static void DeactivateWidget(uint32_t entityID);

    // Widget Manipulation by ID
    static void SetWidgetPosition(uint32_t entityID, const TEString &widgetID, float x, float y);
    static void SetWidgetSize(uint32_t entityID, const TEString &widgetID, float width, float height);
    static void SetWidgetText(uint32_t entityID, const TEString &widgetID, const TEString &text);
    static void SetWidgetColor(uint32_t entityID, const TEString &widgetID, float r, float g, float b, float a);
    static void SetProgressBarValue(uint32_t entityID, const TEString &widgetID, float value);
    static void BindScript(uint32_t entityID, const TEString &widgetID, const TEString &scriptPath);
};
