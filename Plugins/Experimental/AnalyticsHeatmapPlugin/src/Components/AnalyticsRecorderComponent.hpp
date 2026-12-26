#pragma once

#include "ComponentRegistry.hpp"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEString.hpp"

struct AnalyticsDataPoint
{
    TEVector2 Position = {0.0f, 0.0f};
    TEString EventType = "";
    float Timestamp = 0.0f;
};

TE_CLASS(Component, DisplayName = "Analytics Recorder Component")
class AnalyticsRecorderComponent
{
public:
    GENERATED_BODY(AnalyticsRecorderComponent)

    TEArray<AnalyticsDataPoint> SessionEvents;

    void RecordEvent(const TEString &eventType, const TEVector2 &worldPos);
    void SaveSessionToFile(const TEString &path);
};
