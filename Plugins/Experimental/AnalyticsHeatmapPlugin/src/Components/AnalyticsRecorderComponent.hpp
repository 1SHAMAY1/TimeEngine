#pragma once

#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"
#include "TComponent.hpp"
#include "EngineTypes/TEString.hpp"

struct AnalyticsDataPoint
{
    TEVector2 Position = {0.0f, 0.0f};
    TEString EventType = "";
    float Timestamp = 0.0f;
};

TE_CLASS(Component, DisplayName = "Analytics Recorder Component")
class AnalyticsRecorderComponent : public TComponent
{
public:
    GENERATED_BODY(AnalyticsRecorderComponent)

    virtual TEString GetClassName() const override { return StaticClassName; }

    TEArray<AnalyticsDataPoint> SessionEvents;

    void RecordEvent(const TEString &eventType, const TEVector2 &worldPos);
    void SaveSessionToFile(const TEString &path);
};


