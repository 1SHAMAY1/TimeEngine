#include "PreRequisites.h"
#include "SoundParamContainer.hpp"
#include "Utils/TEFileSystem.hpp"
#include <cstdlib>

static TEString TrimLocal(const TEString &s)
{
    size_t start = 0;
    while (start < s.Length() && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n'))
        ++start;
    size_t end = s.Length();
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n'))
        --end;
    return s.Substr(start, end - start);
}

static TEArray<TEString> SplitByPipe(const TEString &s)
{
    TEArray<TEString> parts;
    size_t pos = 0;
    while (pos <= s.Length())
    {
        size_t next = s.Find("|", pos);
        if (next == TEString::npos)
        {
            parts.Add(TrimLocal(s.Substr(pos)));
            break;
        }
        parts.Add(TrimLocal(s.Substr(pos, next - pos)));
        pos = next + 1;
    }
    return parts;
}

void SoundParamContainer::Clear()
{
    m_Entries.Clear();
    m_IndexMap.Clear();
    m_Bindings.Clear();
}

SoundParamEntry &SoundParamContainer::FindOrCreate(const TEString &name, ESoundParamType type)
{
    uint32 *found = m_IndexMap.Find(name);
    if (found)
    {
        return m_Entries[*found];
    }
    uint32 idx = static_cast<uint32>(m_Entries.Size());
    SoundParamEntry entry;
    entry.Name = name;
    entry.Type = type;
    m_Entries.Add(entry);
    m_IndexMap[name] = idx;
    return m_Entries[idx];
}

const SoundParamEntry *SoundParamContainer::Find(const TEString &name) const
{
    const uint32 *found = m_IndexMap.Find(name);
    if (!found)
        return nullptr;
    return &m_Entries[*found];
}

void SoundParamContainer::SetFloat(const TEString &name, float32 value)
{
    SoundParamEntry &e = FindOrCreate(name, ESoundParamType::Float);
    e.Type = ESoundParamType::Float;
    e.FloatValue = value;
}

float32 SoundParamContainer::GetFloat(const TEString &name, float32 defaultValue) const
{
    const SoundParamEntry *e = Find(name);
    return e ? e->FloatValue : defaultValue;
}

void SoundParamContainer::SetInt(const TEString &name, int32 value)
{
    SoundParamEntry &e = FindOrCreate(name, ESoundParamType::Int);
    e.Type = ESoundParamType::Int;
    e.IntValue = value;
    e.FloatValue = static_cast<float32>(value);
}

int32 SoundParamContainer::GetInt(const TEString &name, int32 defaultValue) const
{
    const SoundParamEntry *e = Find(name);
    return e ? e->IntValue : defaultValue;
}

void SoundParamContainer::SetBool(const TEString &name, bool value)
{
    SoundParamEntry &e = FindOrCreate(name, ESoundParamType::Bool);
    e.Type = ESoundParamType::Bool;
    e.BoolValue = value;
    e.FloatValue = value ? 1.0f : 0.0f;
}

bool SoundParamContainer::GetBool(const TEString &name, bool defaultValue) const
{
    const SoundParamEntry *e = Find(name);
    return e ? e->BoolValue : defaultValue;
}

void SoundParamContainer::SetString(const TEString &name, const TEString &value)
{
    SoundParamEntry &e = FindOrCreate(name, ESoundParamType::String);
    e.Type = ESoundParamType::String;
    e.StringValue = value;
}

TEString SoundParamContainer::GetString(const TEString &name, const TEString &defaultValue) const
{
    const SoundParamEntry *e = Find(name);
    return e ? e->StringValue : defaultValue;
}

void SoundParamContainer::RegisterTrigger(const TEString &name) { FindOrCreate(name, ESoundParamType::Trigger); }

void SoundParamContainer::FireTrigger(const TEString &name)
{
    SoundParamEntry &e = FindOrCreate(name, ESoundParamType::Trigger);
    e.Type = ESoundParamType::Trigger;
    e.TriggerFired = true;
    e.TriggerCount++;
}

bool SoundParamContainer::ConsumeTrigger(const TEString &name)
{
    uint32 *found = m_IndexMap.Find(name);
    if (!found)
        return false;
    SoundParamEntry &e = m_Entries[*found];
    if (e.TriggerFired)
    {
        e.TriggerFired = false;
        return true;
    }
    return false;
}

uint32 SoundParamContainer::GetTriggerCount(const TEString &name) const
{
    const SoundParamEntry *e = Find(name);
    return e ? e->TriggerCount : 0;
}

void SoundParamContainer::AddBinding(const SoundParamBinding &binding) { m_Bindings.Add(binding); }

float32 SoundParamContainer::EvaluateBinding(const SoundParamBinding &binding) const
{
    float32 t = GetFloat(binding.SourceParam, 0.0f);
    if (t < 0.0f)
        t = 0.0f;
    if (t > 1.0f)
        t = 1.0f;
    return binding.OutMin + (binding.OutMax - binding.OutMin) * t;
}

bool SoundParamCollection::SaveToFile(const TEString &filePath) const
{
    TEString out = "SoundParamCollection: " + Name + "\n";
    for (size_t i = 0; i < Params.GetEntries().Size(); ++i)
    {
        const SoundParamEntry &e = Params.GetEntries()[i];
        if (e.Type == ESoundParamType::Trigger)
        {
            out += "Trigger: " + e.Name + "\n";
        }
        else if (e.Type == ESoundParamType::Float)
        {
            out += "Param: " + e.Name + " | Float | " + TEString::FromFloat(e.FloatValue) + "\n";
        }
        else if (e.Type == ESoundParamType::Int)
        {
            out += "Param: " + e.Name + " | Int | " + TEString::FromInt(e.IntValue) + "\n";
        }
        else if (e.Type == ESoundParamType::Bool)
        {
            out += "Param: " + e.Name + " | Bool | " + (e.BoolValue ? TEString("true") : TEString("false")) + "\n";
        }
        else if (e.Type == ESoundParamType::String)
        {
            out += "Param: " + e.Name + " | String | " + e.StringValue + "\n";
        }
    }
    for (size_t i = 0; i < Params.GetBindings().Size(); ++i)
    {
        const SoundParamBinding &b = Params.GetBindings()[i];
        out += "Bind: " + b.SourceParam + " | " + b.TargetPath + " | " + TEString::FromFloat(b.OutMin) + " | " +
               TEString::FromFloat(b.OutMax) + "\n";
    }
    return TEFileSystem::WriteAllText(filePath, out);
}

bool SoundParamCollection::LoadFromFile(const TEString &filePath)
{
    if (!TEFileSystem::Exists(filePath))
        return false;
    Params.Clear();
    TEFileSystem::ForEachLine(filePath,
                              [&](const TEString &rawLine) -> bool
                              {
                                  TEString line = TrimLocal(rawLine);
                                  if (line.IsEmpty() || line.StartsWith("//") || line.StartsWith("#"))
                                      return true;
                                  size_t colon = line.Find(":");
                                  if (colon == TEString::npos)
                                      return true;
                                  TEString key = TrimLocal(line.Substr(0, colon));
                                  TEString val = TrimLocal(line.Substr(colon + 1));

                                  if (key == "SoundParamCollection")
                                  {
                                      Name = val;
                                  }
                                  else if (key == "Trigger")
                                  {
                                      Params.RegisterTrigger(val);
                                  }
                                  else if (key == "Param")
                                  {
                                      TEArray<TEString> parts = SplitByPipe(val);
                                      if (parts.Size() >= 3)
                                      {
                                          ESoundParamType type = StringToSoundParamType(parts[1]);
                                          if (type == ESoundParamType::Float)
                                              Params.SetFloat(parts[0], static_cast<float32>(atof(parts[2].c_str())));
                                          else if (type == ESoundParamType::Int)
                                              Params.SetInt(parts[0], atoi(parts[2].c_str()));
                                          else if (type == ESoundParamType::Bool)
                                              Params.SetBool(parts[0], parts[2] == "true" || parts[2] == "1");
                                          else if (type == ESoundParamType::String)
                                              Params.SetString(parts[0], parts[2]);
                                      }
                                  }
                                  else if (key == "Bind")
                                  {
                                      TEArray<TEString> parts = SplitByPipe(val);
                                      if (parts.Size() >= 4)
                                      {
                                          SoundParamBinding b;
                                          b.SourceParam = parts[0];
                                          b.TargetPath = parts[1];
                                          b.OutMin = static_cast<float32>(atof(parts[2].c_str()));
                                          b.OutMax = static_cast<float32>(atof(parts[3].c_str()));
                                          Params.AddBinding(b);
                                      }
                                  }
                                  return true;
                              });
    return true;
}

SoundParamLibrary &SoundParamLibrary::Get()
{
    static SoundParamLibrary s_Instance;
    return s_Instance;
}

SoundParamCollection &SoundParamLibrary::GetOrCreateCollection(const TEString &name)
{
    SoundParamCollection *found = m_Collections.Find(name);
    if (found)
        return *found;
    SoundParamCollection col;
    col.Name = name;
    m_Collections[name] = col;
    return m_Collections[name];
}

SoundParamCollection *SoundParamLibrary::FindCollection(const TEString &name) { return m_Collections.Find(name); }

bool SoundParamLibrary::LoadCollectionFromFile(const TEString &filePath)
{
    SoundParamCollection col;
    if (!col.LoadFromFile(filePath))
        return false;
    m_Collections[col.Name] = col;
    return true;
}

void SoundParamLibrary::SetGlobalFloat(const TEString &collectionName, const TEString &paramName, float32 value)
{
    GetOrCreateCollection(collectionName).Params.SetFloat(paramName, value);
}

float32 SoundParamLibrary::GetGlobalFloat(const TEString &collectionName, const TEString &paramName,
                                          float32 defaultValue)
{
    SoundParamCollection *col = FindCollection(collectionName);
    return col ? col->Params.GetFloat(paramName, defaultValue) : defaultValue;
}

void SoundParamLibrary::FireGlobalTrigger(const TEString &collectionName, const TEString &triggerName)
{
    GetOrCreateCollection(collectionName).Params.FireTrigger(triggerName);
}
