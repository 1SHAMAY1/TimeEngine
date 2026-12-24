#include "PreRequisites.h"
#include "FlipBookAnimation.hpp"
#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

TE_REGISTER_ASSET(FlipBookAnimation);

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
        json +=
            "        \"UVMin\": [" + TEString::FromFloat(f.UVRect.x) + ", " + TEString::FromFloat(f.UVRect.y) + "],\n";
        json +=
            "        \"UVMax\": [" + TEString::FromFloat(f.UVRect.z) + ", " + TEString::FromFloat(f.UVRect.w) + "],\n";
        json += "        \"EventTrigger\": \"" + f.EventTrigger + "\"\n";
        json += (i + 1 < m_Frames.Size()) ? "      },\n" : "      }\n";
    }

    json += "    ]\n";
    json += "  }\n";
    json += "}\n";

    return TEFileSystem::WriteAllText(filePath, json);
}

static TEString ExtractJsonStringValue(const TEString &block, const TEString &key)
{
    TEString token = "\"" + key + "\"";
    int kPos = block.Find(token);
    if (kPos < 0)
        return "";
    int colon = block.Find(":", kPos + static_cast<int>(token.Length()));
    if (colon < 0)
        return "";
    int q1 = block.Find("\"", colon + 1);
    if (q1 < 0)
        return "";
    int q2 = block.Find("\"", q1 + 1);
    if (q2 <= q1)
        return "";
    return block.Mid(static_cast<size_t>(q1 + 1), static_cast<size_t>(q2 - q1 - 1));
}

static bool ExtractJsonFloatValue(const TEString &block, const TEString &key, float &outVal)
{
    TEString token = "\"" + key + "\"";
    int kPos = block.Find(token);
    if (kPos < 0)
        return false;
    int colon = block.Find(":", kPos + static_cast<int>(token.Length()));
    if (colon < 0)
        return false;
    size_t i = static_cast<size_t>(colon + 1);
    while (i < block.Length() && (block[i] == ' ' || block[i] == '\t' || block[i] == '\r' || block[i] == '\n'))
        ++i;
    size_t start = i;
    while (i < block.Length() &&
           ((block[i] >= '0' && block[i] <= '9') || block[i] == '-' || block[i] == '+' || block[i] == '.'))
        ++i;
    if (i <= start)
        return false;
    outVal = block.Mid(start, i - start).ToFloat();
    return true;
}

static bool ExtractJsonVec2Value(const TEString &block, const TEString &key, float &outX, float &outY)
{
    TEString token = "\"" + key + "\"";
    int kPos = block.Find(token);
    if (kPos < 0)
        return false;
    int openB = block.Find("[", kPos + static_cast<int>(token.Length()));
    if (openB < 0)
        return false;
    int closeB = block.Find("]", openB + 1);
    if (closeB <= openB)
        return false;
    auto parts = block.Mid(static_cast<size_t>(openB + 1), static_cast<size_t>(closeB - openB - 1)).Split(",");
    if (parts.Num() < 2)
        return false;
    outX = parts[0].Trim().ToFloat();
    outY = parts[1].Trim().ToFloat();
    return true;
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

    m_Frames.Clear();
    m_Name = filePath.GetStem();

    int framesKey = content.Find("\"Frames\"");
    TEString header = (framesKey >= 0) ? content.Mid(0, static_cast<size_t>(framesKey)) : content;

    TEString parsedName = ExtractJsonStringValue(header, "Name");
    if (!parsedName.IsEmpty())
        m_Name = parsedName;

    float loopVal = 0.0f;
    if (ExtractJsonFloatValue(header, "LoopMode", loopVal))
    {
        int modeInt = Clamp(static_cast<int>(loopVal), 0, 2);
        m_LoopMode = static_cast<FlipBookLoopMode>(modeInt);
    }

    float fpsVal = 12.0f;
    if (ExtractJsonFloatValue(header, "FPS", fpsVal) && fpsVal > 0.0f)
        m_FramesPerSecond = fpsVal;

    if (framesKey >= 0)
    {
        int arrStart = content.Find("[", static_cast<size_t>(framesKey));
        if (arrStart >= 0)
        {
            int depth = 0;
            int objStart = -1;
            for (size_t i = static_cast<size_t>(arrStart + 1); i < content.Length(); ++i)
            {
                char ch = content[i];
                if (ch == ']' && depth == 0)
                    break;
                if (ch == '{')
                {
                    if (depth == 0)
                        objStart = static_cast<int>(i);
                    ++depth;
                }
                else if (ch == '}' && depth > 0)
                {
                    --depth;
                    if (depth == 0 && objStart >= 0)
                    {
                        TEString obj =
                            content.Mid(static_cast<size_t>(objStart), i - static_cast<size_t>(objStart) + 1);
                        FlipBookFrame fr;
                        fr.TexturePath = ExtractJsonStringValue(obj, "TexturePath");
                        float dur = 1.0f / Max(1.0f, m_FramesPerSecond);
                        if (ExtractJsonFloatValue(obj, "Duration", dur) && dur > 0.0f)
                            fr.Duration = dur;
                        float u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
                        ExtractJsonVec2Value(obj, "UVMin", u0, v0);
                        ExtractJsonVec2Value(obj, "UVMax", u1, v1);
                        fr.UVRect = TEVector4(u0, v0, u1, v1);
                        fr.EventTrigger = ExtractJsonStringValue(obj, "EventTrigger");
                        m_Frames.Add(fr);
                        objStart = -1;
                    }
                }
            }
        }
    }

    return true;
}
