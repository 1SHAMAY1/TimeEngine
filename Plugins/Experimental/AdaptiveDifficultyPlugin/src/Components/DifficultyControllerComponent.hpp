#pragma once

#include "ComponentRegistry.hpp"
#include "TComponent.hpp"

TE_CLASS(Component, DisplayName = "Difficulty Controller Component")
class DifficultyControllerComponent : public TComponent
{
public:
    GENERATED_BODY(DifficultyControllerComponent)

    TE_PROPERTY(float, CurrentDifficulty, "Current Difficulty", 0.5f)
    TE_PROPERTY(float, TargetKDTRatio, "Target KDT Ratio", 2.5f)

    virtual TEString GetClassName() const override { return StaticClassName; }

    struct PlayerMetrics
    {
        int Deaths = 0;
        float DamageDealt = 0.0f;
        float DamageTaken = 0.0f;
        float Accuracy = 0.0f;
    } Metrics;

    void RecordDeath();
    void RecordDamageDealt(float dmg);
    void RecordDamageTaken(float dmg);
    void Update(float dt);

    float GetEnemyHealthMultiplier() const { return 0.5f + CurrentDifficulty; }
    float GetEnemyDamageMultiplier() const { return 0.5f + CurrentDifficulty; }
    float GetSpawnRateMultiplier() const { return 0.7f + CurrentDifficulty * 0.6f; }
};


