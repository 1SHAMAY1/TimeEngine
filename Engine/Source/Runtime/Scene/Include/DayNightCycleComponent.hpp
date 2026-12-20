#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

class TE_API DayNightCycleComponent : public TComponent
{
public:
    GENERATED_BODY(DayNightCycleComponent)

    T_PROPERTY(float, TimeOfDayHours, "Time Of Day (0-24)", 12.0f)
    T_PROPERTY(float, DayLengthSeconds, "Day Length (s)", 300.0f)
    T_PROPERTY(bool, bAutoAdvance, "Auto Advance", true)
    T_PROPERTY(float, MinNightIntensity, "Min Night Intensity", 0.15f)
    T_PROPERTY(float, MaxDayIntensity, "Max Day Intensity", 1.0f)

    DayNightCycleComponent() = default;
    virtual ~DayNightCycleComponent() override = default;

    virtual void Tick(float deltaTime) override
    {
        if (!bAutoAdvance || DayLengthSeconds <= 0.0f)
            return;

        float hoursPerSecond = 24.0f / DayLengthSeconds;
        SetTimeOfDay(TimeOfDayHours + deltaTime * hoursPerSecond);
    }

    void SetTimeOfDay(float hours)
    {
        while (hours >= 24.0f)
            hours -= 24.0f;
        while (hours < 0.0f)
            hours += 24.0f;
        TimeOfDayHours = hours;
    }

    float GetNormalizedTime() const { return TimeOfDayHours / 24.0f; }

    bool IsNight() const { return TimeOfDayHours < 6.0f || TimeOfDayHours >= 18.0f; }

    float GetSunElevation() const
    {
        // -1 at midnight (0h), 0 at 6h/18h, +1 at noon (12h)
        float rad = ((TimeOfDayHours - 6.0f) / 24.0f) * 6.2831853f;
        return Sin(rad);
    }

    float GetAmbientIntensity() const
    {
        float sun = Clamp((GetSunElevation() + 0.15f) / 0.85f, 0.0f, 1.0f);
        return MinNightIntensity + (MaxDayIntensity - MinNightIntensity) * sun;
    }

    TEColor GetSkyColor() const
    {
        float day = Clamp((GetSunElevation() + 0.15f) / 0.85f, 0.0f, 1.0f);
        // Night deep blue -> Day crisp sky
        return TEColor(
            0.03f + (0.45f - 0.03f) * day,
            0.04f + (0.68f - 0.04f) * day,
            0.12f + (0.95f - 0.12f) * day,
            1.0f);
    }

    TEColor GetHorizonColor() const
    {
        float elev = GetSunElevation();
        float duskFactor = 1.0f - Clamp(Abs(elev) / 0.35f, 0.0f, 1.0f);
        float day = Clamp((elev + 0.15f) / 0.85f, 0.0f, 1.0f);
        float r = 0.08f + (0.85f - 0.08f) * day + 0.35f * duskFactor;
        float g = 0.09f + (0.82f - 0.09f) * day + 0.12f * duskFactor;
        float b = 0.18f + (0.92f - 0.18f) * day - 0.10f * duskFactor;
        return TEColor(Clamp(r, 0.0f, 1.0f), Clamp(g, 0.0f, 1.0f), Clamp(b, 0.0f, 1.0f), 1.0f);
    }

    TEVector2 GetLightDirection2D() const
    {
        float rad = ((TimeOfDayHours - 6.0f) / 12.0f) * 3.14159265f;
        return TEVector2(Cos(rad), -Abs(Sin(rad)));
    }

    virtual TEString GetClassName() const override { return StaticClassName; }
};

#ifdef TE_EDITOR
T_REGISTER_COMPONENT(DayNightCycleComponent, "Day/Night Cycle Component")
T_REGISTER_PROPERTY(DayNightCycleComponent, float, TimeOfDayHours, "Time Of Day (0-24)")
T_REGISTER_PROPERTY(DayNightCycleComponent, float, DayLengthSeconds, "Day Length (s)")
T_REGISTER_PROPERTY(DayNightCycleComponent, bool, bAutoAdvance, "Auto Advance")
T_REGISTER_PROPERTY(DayNightCycleComponent, float, MinNightIntensity, "Min Night Intensity")
T_REGISTER_PROPERTY(DayNightCycleComponent, float, MaxDayIntensity, "Max Day Intensity")
T_REGISTER_PRESET(DayNightCycleComponent, "Day/Night Cycle", "Lights",
                  [](EntityID id, EntityManager *em) { em->AddComponent<DayNightCycleComponent>(id); })
#endif
