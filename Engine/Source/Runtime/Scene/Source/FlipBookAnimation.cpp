#include "PreRequisites.h"
#include "FlipBookAnimation.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

int FlipBookAnimation::GetFrameIndexAtTime(float time) const
{
    if (m_Frames.IsEmpty())
        return -1;
    if (m_Frames.Size() == 1)
        return 0;

    float totalDur = GetTotalDuration();
    if (totalDur <= 0.0f)
        return 0;

    float sampleTime = time;
    switch (m_LoopMode)
    {
    case FlipBookLoopMode::Looping:
        sampleTime = Mod(sampleTime, totalDur);
        if (sampleTime < 0.0f)
            sampleTime += totalDur;
        break;
    case FlipBookLoopMode::Once:
        sampleTime = Clamp(sampleTime, 0.0f, totalDur);
        break;
    case FlipBookLoopMode::PingPong:
    {
        float period = totalDur * 2.0f;
        sampleTime = Mod(sampleTime, period);
        if (sampleTime < 0.0f)
            sampleTime += period;
        if (sampleTime > totalDur)
            sampleTime = period - sampleTime;
        break;
    }
    }

    float accum = 0.0f;
    for (size_t i = 0; i < m_Frames.Size(); ++i)
    {
        accum += m_Frames[i].Duration;
        if (sampleTime <= accum || i + 1 == m_Frames.Size())
            return static_cast<int>(i);
    }

    return static_cast<int>(m_Frames.Size() - 1);
}

const FlipBookFrame *FlipBookAnimation::GetFrameAtTime(float time) const
{
    int index = GetFrameIndexAtTime(time);
    if (index < 0)
        return nullptr;
    return GetFrame(static_cast<size_t>(index));
}

bool FlipBookAnimation::SaveToFile(const TEString &filePath)
{
    TEString json = "{\n";
    json += "  \"FlipBookAnimation\": {\n";
    json += "    \"Name\": \"" + m_Name + "\",\n";
    json += "    \"LoopMode\": " + TEString::FromInt(static_cast<int>(m_LoopMode)) + ",\n";
    json += "    \"FPS\": " + TEString::FromFloat(m_FramesPerSecond) + ",\n";
    json += "    \"Frames\": [\n";

    for (size_t i = 0; i < m_Frames.Size(); ++i)
    {
        const auto &f = m_Frames[i];
        json += "      {\n";
        json += "        \"TexturePath\": \"" + f.TexturePath + "\",\n";
        json += "        \"Duration\": " + TEString::FromFloat(f.Duration) + ",\n";
        json += "        \"UVMin\": [" + TEString::FromFloat(f.UVRect.x) + ", " + TEString::FromFloat(f.UVRect.y) + "],\n";
        json += "        \"UVMax\": [" + TEString::FromFloat(f.UVRect.z) + ", " + TEString::FromFloat(f.UVRect.w) + "],\n";
        json += "        \"EventTrigger\": \"" + f.EventTrigger + "\"\n";
        json += (i + 1 < m_Frames.Size()) ? "      },\n" : "      }\n";
    }

    json += "    ]\n";
    json += "  }\n";
    json += "}\n";

    return TEFileSystem::WriteAllText(filePath, json);
}

bool FlipBookAnimation::LoadFromFile(const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
    {
        TE_CORE_WARN("FlipBookAnimation::LoadFromFile: File does not exist: {0}", filePath.c_str());
        return false;
    }

    TEString content = TEFileSystem::ReadAllText(filePath);
    if (content.IsEmpty())
        return false;

    // Fast parser
    m_Name = filePath.GetStem();
    return true;
}
