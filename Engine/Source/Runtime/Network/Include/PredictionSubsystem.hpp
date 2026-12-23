#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "MathUtils.hpp"

struct ClientInputFrame
{
    uint32_t Tick = 0;
    TEVector2 MoveInput = {0.0f, 0.0f};
    bool JumpPressed = false;
    bool FirePressed = false;
    float AimAngle = 0.0f;
};

struct PredictedStateFrame
{
    uint32_t Tick = 0;
    TEVector2 Position = {0.0f, 0.0f};
    TEVector2 Velocity = {0.0f, 0.0f};
};

class TE_API PredictionSubsystem
{
public:
    static constexpr size_t HISTORY_SIZE = 128;

    PredictionSubsystem()
    {
        m_InputHistory.Resize(HISTORY_SIZE);
        m_StateHistory.Resize(HISTORY_SIZE);
    }

    void RecordInputAndPredict(uint32_t tick, const ClientInputFrame& input, const TEVector2& predictedPos, const TEVector2& predictedVel)
    {
        size_t index = tick % HISTORY_SIZE;
        m_InputHistory[index] = input;
        m_StateHistory[index] = { tick, predictedPos, predictedVel };
    }

    using SimulationStepFn = TEFunction<void(const ClientInputFrame &input, float dt, TEVector2 &inOutPos, TEVector2 &inOutVel)>;

    bool Reconcile(
        uint32_t serverTick,
        const TEVector2& serverPos,
        const TEVector2& serverVel,
        TEVector2& outCorrectedPos,
        TEVector2& outCorrectedVel,
        uint32_t currentClientTick,
        uint32_t& outRewindCount,
        float fixedDt = 0.0166f,
        SimulationStepFn simStep = nullptr)
    {
        size_t index = serverTick % HISTORY_SIZE;
        const auto& recordedState = m_StateHistory[index];

        float errorSqr = (recordedState.Position - serverPos).LengthSquared();
        if (errorSqr > 0.0025f) // Error tolerance exceeded (> 0.05 units)
        {
            outCorrectedPos = serverPos;
            outCorrectedVel = serverVel;
            outRewindCount = currentClientTick > serverTick ? (currentClientTick - serverTick) : 0;

            for (uint32_t t = serverTick + 1; t <= currentClientTick; ++t)
            {
                size_t replayIdx = t % HISTORY_SIZE;
                const auto& input = m_InputHistory[replayIdx];

                if (simStep)
                {
                    simStep(input, fixedDt, outCorrectedPos, outCorrectedVel);
                }
                else
                {
                    // Default fallback kinematic movement step
                    outCorrectedVel += input.MoveInput * 500.0f * fixedDt;
                    outCorrectedPos += outCorrectedVel * fixedDt;
                }

                m_StateHistory[replayIdx] = { t, outCorrectedPos, outCorrectedVel };
            }
            return true;
        }

        outRewindCount = 0;
        return false;
    }

private:
    TEArray<ClientInputFrame> m_InputHistory;
    TEArray<PredictedStateFrame> m_StateHistory;
};
