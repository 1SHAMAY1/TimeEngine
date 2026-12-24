#pragma once

#include "GameplayUtils.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"
#include "MathUtils.hpp"
#include "EngineTypes/TEString.hpp"

enum class EasingCurve
{
    Linear,
    EaseIn,
    EaseOut,
    EaseInOut,
    Stepped
};

inline float EvaluateCurve(float t, EasingCurve curve)
{
    switch (curve)
    {
    case EasingCurve::EaseIn:
        return t * t;
    case EasingCurve::EaseOut:
        return t * (2.0f - t);
    case EasingCurve::EaseInOut:
        return t < 0.5f ? 2.0f * t * t : -1.0f + (4.0f - 2.0f * t) * t;
    case EasingCurve::Stepped:
        return 0.0f;
    case EasingCurve::Linear:
    default:
        return t;
    }
}

template <typename T> struct Keyframe
{
    float Time = 0.0f;
    T Value;
    EasingCurve Curve = EasingCurve::Linear;
};

struct BoneTimeline
{
    int BoneIndex = -1;
    TEString BoneName;

    TEArray<Keyframe<TEVector2>> TranslationKeys;
    TEArray<Keyframe<float>> RotationKeys; // Radians
    TEArray<Keyframe<TEVector2>> ScaleKeys;

    void Evaluate(float time, TEVector2 &outPos, float &outRot, TEVector2 &outScale, const TEVector2 &defaultPos,
                  float defaultRot, const TEVector2 &defaultScale) const
    {
        outPos = EvaluateVector2(TranslationKeys, time, defaultPos);
        outRot = EvaluateFloat(RotationKeys, time, defaultRot);
        outScale = EvaluateVector2(ScaleKeys, time, defaultScale);
    }

    template <typename T>
    static void SetOrInsertKey(TEArray<Keyframe<T>> &keys, float time, const T &value,
                               EasingCurve curve = EasingCurve::Linear, float snapEps = 0.005f)
    {
        for (size_t i = 0; i < keys.Num(); ++i)
        {
            if (Abs(keys[i].Time - time) <= snapEps)
            {
                keys[i].Time = time;
                keys[i].Value = value;
                keys[i].Curve = curve;
                return;
            }
        }
        Keyframe<T> k;
        k.Time = time;
        k.Value = value;
        k.Curve = curve;
        keys.Add(k);
        SortKeys(keys);
    }

    template <typename T> static void SortKeys(TEArray<Keyframe<T>> &keys)
    {
        for (size_t i = 1; i < keys.Num(); ++i)
        {
            Keyframe<T> cur = keys[i];
            size_t j = i;
            while (j > 0 && keys[j - 1].Time > cur.Time)
            {
                keys[j] = keys[j - 1];
                --j;
            }
            keys[j] = cur;
        }
    }

    static float EvaluateFloatPublic(const TEArray<Keyframe<float>> &keys, float time, float defaultVal)
    {
        return EvaluateFloat(keys, time, defaultVal);
    }

    static TEVector2 EvaluateVector2Public(const TEArray<Keyframe<TEVector2>> &keys, float time,
                                           const TEVector2 &defaultVal)
    {
        return EvaluateVector2(keys, time, defaultVal);
    }

private:
    static float EvaluateFloat(const TEArray<Keyframe<float>> &keys, float time, float defaultVal)
    {
        if (keys.empty())
            return defaultVal;
        if (keys.size() == 1 || time <= keys.front().Time)
            return keys.front().Value;
        if (time >= keys.back().Time)
            return keys.back().Value;

        for (size_t i = 0; i < keys.size() - 1; ++i)
        {
            if (time >= keys[i].Time && time <= keys[i + 1].Time)
            {
                float span = keys[i + 1].Time - keys[i].Time;
                float t = (span > 0.0001f) ? (time - keys[i].Time) / span : 0.0f;
                float curvedT = EvaluateCurve(t, keys[i].Curve);
                return keys[i].Value + (keys[i + 1].Value - keys[i].Value) * curvedT;
            }
        }
        return defaultVal;
    }

    static TEVector2 EvaluateVector2(const TEArray<Keyframe<TEVector2>> &keys, float time, const TEVector2 &defaultVal)
    {
        if (keys.empty())
            return defaultVal;
        if (keys.size() == 1 || time <= keys.front().Time)
            return keys.front().Value;
        if (time >= keys.back().Time)
            return keys.back().Value;

        for (size_t i = 0; i < keys.size() - 1; ++i)
        {
            if (time >= keys[i].Time && time <= keys[i + 1].Time)
            {
                float span = keys[i + 1].Time - keys[i].Time;
                float t = (span > 0.0001f) ? (time - keys[i].Time) / span : 0.0f;
                float curvedT = EvaluateCurve(t, keys[i].Curve);
                return keys[i].Value + (keys[i + 1].Value - keys[i].Value) * curvedT;
            }
        }
        return defaultVal;
    }
};

struct EventKeyframe
{
    float Time = 0.0f;
    TEString EventName;
    int IntValue = 0;
    float FloatValue = 0.0f;
    TEString StringValue;
};

struct IKTimeline
{
    TEString ConstraintName;
    TEArray<Keyframe<float>> MixKeys; // 0.0 (FK) -> 1.0 (IK)
    TEArray<Keyframe<TEVector2>> TargetOffsetKeys;

    float EvaluateMix(float time, float defaultMix) const
    {
        return BoneTimeline::EvaluateFloatPublic(MixKeys, time, defaultMix);
    }

    TEVector2 EvaluateTargetOffset(float time, const TEVector2 &defaultOffset) const
    {
        return BoneTimeline::EvaluateVector2Public(TargetOffsetKeys, time, defaultOffset);
    }
};

struct AnimationClip
{
    TEString Name;
    float Duration = 1.0f;
    bool IsLooping = true;

    TEArray<BoneTimeline> BoneTimelines;
    TEArray<IKTimeline> IKTimelines;
    TEArray<EventKeyframe> EventKeys;

    BoneTimeline *FindOrCreateBoneTimeline(int boneIndex, const TEString &boneName)
    {
        for (size_t i = 0; i < BoneTimelines.Num(); ++i)
        {
            if (BoneTimelines[i].BoneName == boneName)
            {
                BoneTimelines[i].BoneIndex = boneIndex;
                return &BoneTimelines[i];
            }
        }
        BoneTimeline tl;
        tl.BoneIndex = boneIndex;
        tl.BoneName = boneName;
        BoneTimelines.Add(tl);
        return &BoneTimelines[BoneTimelines.Num() - 1];
    }

    BoneTimeline *FindBoneTimeline(const TEString &boneName)
    {
        for (size_t i = 0; i < BoneTimelines.Num(); ++i)
        {
            if (BoneTimelines[i].BoneName == boneName)
                return &BoneTimelines[i];
        }
        return nullptr;
    }

    IKTimeline *FindOrCreateIKTimeline(const TEString &constraintName)
    {
        for (size_t i = 0; i < IKTimelines.Num(); ++i)
        {
            if (IKTimelines[i].ConstraintName == constraintName)
                return &IKTimelines[i];
        }
        IKTimeline tl;
        tl.ConstraintName = constraintName;
        IKTimelines.Add(tl);
        return &IKTimelines[IKTimelines.Num() - 1];
    }

    IKTimeline *FindIKTimeline(const TEString &constraintName)
    {
        for (size_t i = 0; i < IKTimelines.Num(); ++i)
        {
            if (IKTimelines[i].ConstraintName == constraintName)
                return &IKTimelines[i];
        }
        return nullptr;
    }

    TERef<AnimationClip> Clone() const
    {
        auto copy = CreateRef<AnimationClip>();
        copy->Name = Name;
        copy->Duration = Duration;
        copy->IsLooping = IsLooping;
        copy->BoneTimelines = BoneTimelines;
        copy->IKTimelines = IKTimelines;
        copy->EventKeys = EventKeys;
        return copy;
    }
};

struct TrackEntry
{
    int TrackIndex = 0;
    TERef<AnimationClip> CurrentClip = nullptr;
    TERef<AnimationClip> PreviousClip = nullptr;

    float TrackTime = 0.0f;
    float TimeScale = 1.0f;
    bool Loop = true;

    float MixTime = 0.0f;
    float MixDuration = 0.0f; // Cross-fade duration
    float Alpha = 1.0f;       // Overall track blend weight

    bool IsPlaying = false;
};
