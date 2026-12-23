#pragma once

#include "PreRequisites.h"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "EngineTypes/TEMap.hpp"
#include "EngineTypes/TEString.hpp"
#include "Threading/Threading.hpp"

class TE_API GameplayMessagePayload
{
public:
    TEMap<TEString, TEString> Fields;

    void SetString(const TEString &key, const TEString &val) { Fields[key] = val; }
    void SetInt(const TEString &key, int64 val) { Fields[key] = TEString::FromInt64(val); }
    void SetFloat(const TEString &key, float val) { Fields[key] = TEString::FromFloat(val); }
    void SetBool(const TEString &key, bool val) { Fields[key] = val ? "true" : "false"; }

    TEString GetString(const TEString &key, const TEString &defaultVal = "") const
    {
        const TEString *found = Fields.Find(key);
        return found ? *found : defaultVal;
    }

    int64 GetInt(const TEString &key, int64 defaultVal = 0) const
    {
        const TEString *found = Fields.Find(key);
        return (found && !found->IsEmpty()) ? found->ToInt64() : defaultVal;
    }

    float GetFloat(const TEString &key, float defaultVal = 0.0f) const
    {
        const TEString *found = Fields.Find(key);
        return (found && !found->IsEmpty()) ? found->ToFloat() : defaultVal;
    }

    bool GetBool(const TEString &key, bool defaultVal = false) const
    {
        const TEString *found = Fields.Find(key);
        if (!found)
            return defaultVal;
        return (*found == "true" || *found == "1");
    }

    bool Contains(const TEString &key) const { return Fields.Contains(key); }
};

using GameplayMessageCallback = TEFunction<void(const TEString &channelTag, const GameplayMessagePayload &payload)>;

class TE_API GameplayMessageBus
{
public:
    static GameplayMessageBus &Get()
    {
        static GameplayMessageBus s_Instance;
        return s_Instance;
    }

    uint64 Subscribe(const TEString &channelTag, GameplayMessageCallback callback, const TEString &ownerPlugin = "")
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        uint64 id = m_NextHandle++;
        m_Listeners.Add({id, channelTag, ownerPlugin, TEMove(callback)});
        return id;
    }

    void Unsubscribe(uint64 handle)
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        for (size_t i = 0; i < m_Listeners.Num(); ++i)
        {
            if (m_Listeners[i].Handle == handle)
            {
                m_Listeners.RemoveAt(i);
                return;
            }
        }
    }

    void UnsubscribeByOwner(const TEString &ownerPlugin)
    {
        if (ownerPlugin.IsEmpty())
            return;
        TELockGuard<TEMutex> lock(m_Mutex);
        for (size_t i = m_Listeners.Num(); i > 0; --i)
        {
            if (m_Listeners[i - 1].OwnerPlugin == ownerPlugin)
            {
                m_Listeners.RemoveAt(i - 1);
            }
        }
    }

    void Broadcast(const TEString &channelTag, const GameplayMessagePayload &payload = {})
    {
        TEArray<GameplayMessageCallback> matching;
        {
            TELockGuard<TEMutex> lock(m_Mutex);
            m_LastPayloads[channelTag] = payload;
            m_BroadcastCounts[channelTag] = GetBroadcastCountUnlocked(channelTag) + 1;

            for (size_t i = 0; i < m_Listeners.Num(); ++i)
            {
                const TEString &filter = m_Listeners[i].ChannelTag;
                const bool exactMatch = (filter == channelTag) || (filter == "*");
                const bool hierarchyMatch = (channelTag.Length() > filter.Length() && channelTag.StartsWith(filter) &&
                                             channelTag[filter.Length()] == '.');
                if ((exactMatch || hierarchyMatch) && m_Listeners[i].Callback)
                {
                    matching.Add(m_Listeners[i].Callback);
                }
            }
        }

        for (size_t i = 0; i < matching.Num(); ++i)
        {
            matching[i](channelTag, payload);
        }
    }

    bool TryGetLastPayload(const TEString &channelTag, GameplayMessagePayload &outPayload) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        const GameplayMessagePayload *found = m_LastPayloads.Find(channelTag);
        if (!found)
            return false;
        outPayload = *found;
        return true;
    }

    uint64 GetBroadcastCount(const TEString &channelTag) const
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        return GetBroadcastCountUnlocked(channelTag);
    }

    void Clear()
    {
        TELockGuard<TEMutex> lock(m_Mutex);
        m_Listeners.Clear();
        m_LastPayloads.Clear();
        m_BroadcastCounts.Clear();
    }

private:
    struct ListenerEntry
    {
        uint64 Handle = 0;
        TEString ChannelTag;
        TEString OwnerPlugin;
        GameplayMessageCallback Callback;
    };

    uint64 GetBroadcastCountUnlocked(const TEString &channelTag) const
    {
        const uint64 *found = m_BroadcastCounts.Find(channelTag);
        return found ? *found : 0;
    }

    mutable TEMutex m_Mutex;
    uint64 m_NextHandle = 1;
    TEArray<ListenerEntry> m_Listeners;
    TEMap<TEString, GameplayMessagePayload> m_LastPayloads;
    TEMap<TEString, uint64> m_BroadcastCounts;
};
