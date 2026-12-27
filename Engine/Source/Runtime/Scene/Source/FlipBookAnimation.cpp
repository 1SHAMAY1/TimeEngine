#include "PreRequisites.h"
#include "FlipBookAnimation.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

int32 FlipBookAnimation::GetFrameIndexAtTime(float32 time) const
{
    if (Frames.IsEmpty())
        return -1;
    if (Frames.Size() == 1)
        return 0;

    float32 totalDur = GetTotalDuration();
    if (totalDur <= 0.0f)
        return 0;

    float32 sampleTime = time;
    switch (LoopMode)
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
        float32 period = totalDur * 2.0f;
        sampleTime = Mod(sampleTime, period);
        if (sampleTime < 0.0f)
            sampleTime += period;
        if (sampleTime > totalDur)
            sampleTime = period - sampleTime;
        break;
    }
    }

    float32 accum = 0.0f;
    for (size_t i = 0; i < Frames.Size(); ++i)
    {
        accum += Frames[i].Duration;
        if (sampleTime <= accum || i + 1 == Frames.Size())
            return TECast<int32>(i);
    }

    return TECast<int32>(Frames.Size() - 1);
}

const FlipBookFrame *FlipBookAnimation::GetFrameAtTime(float32 time) const
{
    int32 index = GetFrameIndexAtTime(time);
    if (index < 0)
        return nullptr;
    return GetFrame(TECast<size_t>(index));
}

bool FlipBookAnimation::SaveToFile(const FlipBookAnimation &asset, const TEString &filePath)
{
    TEString content = "FlipBookAnimation: " + (asset.Name.IsEmpty() ? filePath.GetStem() : asset.Name) + "\n";
    content += "LoopMode: " + TEString::FromInt(TECast<int32>(asset.LoopMode)) + "\n";
    content += "FPS: " + TEString::FromFloat(asset.FramesPerSecond, 4) + "\n";
    content += "FrameCount: " + TEString::FromInt(TECast<int32>(asset.Frames.Size())) + "\n";

    for (size_t i = 0; i < asset.Frames.Size(); ++i)
    {
        const auto &f = asset.Frames[i];
        content += "Frame: " + TEString::FromFloat(f.UVRect.x, 6) + " " + TEString::FromFloat(f.UVRect.y, 6) + " " +
                   TEString::FromFloat(f.UVRect.z, 6) + " " + TEString::FromFloat(f.UVRect.w, 6) + " " +
                   TEString::FromFloat(f.Duration, 6) + " " + f.TexturePath + "\n";
        if (!f.EventTrigger.IsEmpty())
        {
            content += "FrameEvent: " + TEString::FromInt(TECast<int32>(i)) + " " + f.EventTrigger + "\n";
        }
    }

    return TEFileSystem::WriteAllText(filePath, content);
}

static TEString ExtractJsonStringValue(const TEString &block, const TEString &key)
{
    TEString token = "\"" + key + "\"";
    int32 kPos = block.Find(token);
    if (kPos < 0)
        return "";
    int32 colon = block.Find(":", kPos + TECast<int32>(token.Length()));
    if (colon < 0)
        return "";
    int32 q1 = block.Find("\"", colon + 1);
    if (q1 < 0)
        return "";
    int32 q2 = block.Find("\"", q1 + 1);
    if (q2 <= q1)
        return "";
    return block.Mid(TECast<size_t>(q1 + 1), TECast<size_t>(q2 - q1 - 1));
}

static bool ExtractJsonFloatValue(const TEString &block, const TEString &key, float32 &outVal)
{
    TEString token = "\"" + key + "\"";
    int32 kPos = block.Find(token);
    if (kPos < 0)
        return false;
    int32 colon = block.Find(":", kPos + TECast<int32>(token.Length()));
    if (colon < 0)
        return false;
    size_t i = TECast<size_t>(colon + 1);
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

static bool ExtractJsonVec2Value(const TEString &block, const TEString &key, float32 &outX, float32 &outY)
{
    TEString token = "\"" + key + "\"";
    int32 kPos = block.Find(token);
    if (kPos < 0)
        return false;
    int32 openB = block.Find("[", kPos + TECast<int32>(token.Length()));
    if (openB < 0)
        return false;
    int32 closeB = block.Find("]", openB + 1);
    if (closeB <= openB)
        return false;
    auto parts = block.Mid(TECast<size_t>(openB + 1), TECast<size_t>(closeB - openB - 1)).Split(",");
    if (parts.Num() < 2)
        return false;
    outX = parts[0].Trim().ToFloat();
    outY = parts[1].Trim().ToFloat();
    return true;
}

bool FlipBookAnimation::LoadFromFile(FlipBookAnimation &outAsset, const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
    {
        TE_CORE_WARN("FlipBookAnimation::LoadFromFile: File does not exist: {0}", filePath.c_str());
        return false;
    }

    TEString content = TEFileSystem::ReadAllText(filePath);
    if (content.IsEmpty())
        return false;

    outAsset.Frames.Clear();
    outAsset.Name = filePath.GetStem();

    if (!content.Trim().StartsWith("{"))
    {
        TEFileSystem::ForEachLine(filePath,
                                  [&](const TEString &rawLine)
                                  {
                                      TEString line = rawLine.Trim();
                                      if (line.IsEmpty() || line.StartsWith("#"))
                                          return true;
                                      if (line.StartsWith("FlipBookAnimation: "))
                                      {
                                          TEString val = line.Mid(19).Trim();
                                          if (!val.IsEmpty())
                                              outAsset.Name = val;
                                      }
                                      else if (line.StartsWith("FlipBook: "))
                                      {
                                          TEString val = line.Mid(10).Trim();
                                          if (!val.IsEmpty())
                                              outAsset.Name = val;
                                      }
                                      else if (line.StartsWith("LoopMode: "))
                                      {
                                          int32 modeInt = Clamp(line.Mid(10).Trim().ToInt(), 0, 2);
                                          outAsset.LoopMode = TECast<FlipBookLoopMode>(modeInt);
                                      }
                                      else if (line.StartsWith("FPS: "))
                                      {
                                          float32 fps = line.Mid(5).Trim().ToFloat();
                                          if (fps > 0.0f)
                                              outAsset.FramesPerSecond = fps;
                                      }
                                      else if (line.StartsWith("Frame: "))
                                      {
                                          auto parts = line.Mid(7).Trim().Split(" ");
                                          if (parts.Num() >= 6)
                                          {
                                              FlipBookFrame fr;
                                              fr.UVRect = TEVector4(parts[0].ToFloat(), parts[1].ToFloat(),
                                                                    parts[2].ToFloat(), parts[3].ToFloat());
                                              float32 dur = parts[4].ToFloat();
                                              fr.Duration = (dur > 0.0f) ? dur : (1.0f / Max(1.0f, outAsset.FramesPerSecond));
                                              TEString texPath = parts[5];
                                              for (size_t k = 6; k < parts.Num(); ++k)
                                                  texPath += " " + parts[k];
                                              fr.TexturePath = texPath;
                                              outAsset.Frames.Add(fr);
                                          }
                                      }
                                      else if (line.StartsWith("FrameEvent: "))
                                      {
                                          TEString rest = line.Mid(12).Trim();
                                          int32 sp = rest.Find(" ");
                                          if (sp > 0)
                                          {
                                              int32 idx = rest.Left(sp).ToInt();
                                              if (idx >= 0 && TECast<size_t>(idx) < outAsset.Frames.Size())
                                                  outAsset.Frames[TECast<size_t>(idx)].EventTrigger =
                                                      rest.Mid(sp + 1).Trim();
                                          }
                                      }
                                      return true;
                                  });
        return true;
    }

    int32 framesKey = content.Find("\"Frames\"");
    TEString header = (framesKey >= 0) ? content.Mid(0, TECast<size_t>(framesKey)) : content;

    TEString parsedName = ExtractJsonStringValue(header, "Name");
    if (!parsedName.IsEmpty())
        outAsset.Name = parsedName;

    float32 loopVal = 0.0f;
    if (ExtractJsonFloatValue(header, "LoopMode", loopVal))
    {
        int32 modeInt = Clamp(TECast<int32>(loopVal), 0, 2);
        outAsset.LoopMode = TECast<FlipBookLoopMode>(modeInt);
    }

    float32 fpsVal = 12.0f;
    if (ExtractJsonFloatValue(header, "FPS", fpsVal) && fpsVal > 0.0f)
        outAsset.FramesPerSecond = fpsVal;

    if (framesKey >= 0)
    {
        int32 arrStart = content.Find("[", TECast<size_t>(framesKey));
        if (arrStart >= 0)
        {
            int32 depth = 0;
            int32 objStart = -1;
            for (size_t i = TECast<size_t>(arrStart + 1); i < content.Length(); ++i)
            {
                char ch = content[i];
                if (ch == ']' && depth == 0)
                    break;
                if (ch == '{')
                {
                    if (depth == 0)
                        objStart = TECast<int32>(i);
                    ++depth;
                }
                else if (ch == '}' && depth > 0)
                {
                    --depth;
                    if (depth == 0 && objStart >= 0)
                    {
                        TEString obj =
                            content.Mid(TECast<size_t>(objStart), i - TECast<size_t>(objStart) + 1);
                        FlipBookFrame fr;
                        fr.TexturePath = ExtractJsonStringValue(obj, "TexturePath");
                        float32 dur = 1.0f / Max(1.0f, outAsset.FramesPerSecond);
                        if (ExtractJsonFloatValue(obj, "Duration", dur) && dur > 0.0f)
                            fr.Duration = dur;
                        float32 u0 = 0.0f, v0 = 0.0f, u1 = 1.0f, v1 = 1.0f;
                        ExtractJsonVec2Value(obj, "UVMin", u0, v0);
                        ExtractJsonVec2Value(obj, "UVMax", u1, v1);
                        fr.UVRect = TEVector4(u0, v0, u1, v1);
                        fr.EventTrigger = ExtractJsonStringValue(obj, "EventTrigger");
                        outAsset.Frames.Add(fr);
                        objStart = -1;
                    }
                }
            }
        }
    }

    return true;
}

static AssetTypeDescriptor MakeFlipBookAnimationAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "FlipBookAnimation";
    desc.OwnerModule = "Engine";
    desc.DataComponentID = ComponentTypeID::Get<FlipBookAnimation>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/2D/FlipBookIcon.png";
    desc.DefaultHoverDescription = "2D FlipBook Animation Asset";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto *data = w.GetData<FlipBookAnimation>(h);
        if (!data)
            data = w.AddData<FlipBookAnimation>(h);
        return data && FlipBookAnimation::LoadFromFile(*data, path);
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        const auto *data = w.GetData<FlipBookAnimation>(h);
        return data && FlipBookAnimation::SaveToFile(*data, path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        const auto *srcData = w.GetData<FlipBookAnimation>(src);
        if (!srcData)
            return false;
        auto *dstData = w.GetData<FlipBookAnimation>(dst);
        if (!dstData)
            dstData = w.AddData<FlipBookAnimation>(dst);
        if (!dstData)
            return false;
        *dstData = *srcData;
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto *data = w.AddData<FlipBookAnimation>(h);
        if (!data)
            return false;
        data->Name = name.IsEmpty() ? "NewFlipBook" : name;
        return true;
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(FlipBookAnimation, MakeFlipBookAnimationAssetDescriptor())
