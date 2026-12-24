#include "PreRequisites.h"
#include "StateTreeAsset.hpp"
#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"
#include "Log.h"

TE_REGISTER_ASSET(StateTreeAsset);

StateTreeAsset::StateTreeAsset() { m_Graph = CreateRef<StateTreeGraph>(m_Name); }

StateTreeAsset::StateTreeAsset(const TEString &name) : m_Name(name) { m_Graph = CreateRef<StateTreeGraph>(m_Name); }

TERef<Asset> StateTreeAsset::Clone() const
{
    auto copy = CreateRef<StateTreeAsset>();
    copy->m_Name = m_Name;
    copy->m_Handle = m_Handle;
    if (m_Graph)
    {
        copy->m_Graph = CreateRef<StateTreeGraph>(*m_Graph);
    }
    return copy;
}

bool StateTreeAsset::LoadFromFile(const TEString &path)
{
    if (!m_Graph)
        m_Graph = CreateRef<StateTreeGraph>(m_Name);

    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_WARN("[StateTreeAsset] File not found: '{0}'", path.c_str());
        return false;
    }

    m_Graph->Clear();
    bool ok =
        TEFileSystem::ForEachLine(path,
                                  [this](const TEString &rawLine)
                                  {
                                      TEString line = rawLine.Trim();
                                      if (line.StartsWith("Name:"))
                                      {
                                          m_Graph->Name = line.Mid(5).Trim();
                                      }
                                      else if (line.StartsWith("Initial:"))
                                      {
                                          m_Graph->InitialStateNodeID =
                                              static_cast<uint64_t>(line.Mid(8).Trim().ToInt());
                                      }
                                      else if (line.StartsWith("State:"))
                                      {
                                          auto parts = line.Mid(6).Trim().Split('|');
                                          if (parts.Size() >= 2)
                                          {
                                              auto state = m_Graph->CreateState(parts[1], {0.0f, 0.0f});
                                              state->ID = static_cast<uint64_t>(parts[0].ToInt());
                                              if (parts.Size() >= 3)
                                                  state->ParentStateID = static_cast<uint64_t>(parts[2].ToInt());
                                          }
                                      }
                                      else if (line.StartsWith("Transition:"))
                                      {
                                          auto parts = line.Mid(11).Trim().Split('|');
                                          if (parts.Size() >= 2)
                                          {
                                              m_Graph->ConnectStates(static_cast<uint64_t>(parts[0].ToInt()),
                                                                     static_cast<uint64_t>(parts[1].ToInt()), nullptr);
                                          }
                                      }
                                      return true;
                                  });

    if (ok)
        TE_CORE_INFO("[StateTreeAsset] Loaded StateTree from '{0}'", path.c_str());
    return ok;
}

bool StateTreeAsset::SaveToFile(const TEString &path)
{
    if (!m_Graph)
        return false;

    TEString out;
    out += "Name: " + m_Graph->Name + "\n";
    out += "Initial: " + TEString::FromInt(static_cast<int>(m_Graph->InitialStateNodeID)) + "\n";
    for (const auto &state : m_Graph->States)
    {
        if (!state)
            continue;
        out += "State: " + TEString::FromInt(static_cast<int>(state->ID)) + "|" + state->StateName + "|" +
               TEString::FromInt(static_cast<int>(state->ParentStateID)) + "\n";
    }
    for (const auto &tr : m_Graph->Transitions)
    {
        out += "Transition: " + TEString::FromInt(static_cast<int>(tr.FromStateID)) + "|" +
               TEString::FromInt(static_cast<int>(tr.ToStateID)) + "\n";
    }

    bool ok = TEFileSystem::WriteAllText(path, out);
    if (ok)
        TE_CORE_INFO("[StateTreeAsset] Saved StateTree to '{0}'", path.c_str());
    else
        TE_CORE_WARN("[StateTreeAsset] Failed to save StateTree to '{0}'", path.c_str());
    return ok;
}

void StateTreeAsset::OnContentBrowserCreate(const TEString &path)
{
    if (!m_Graph)
        m_Graph = CreateRef<StateTreeGraph>(m_Name);

    m_Graph->Clear();
    auto root = m_Graph->CreateRootNode({50.0f, 100.0f});
    auto patrol = m_Graph->CreateState("Patrol", {300.0f, 100.0f});
    patrol->AddTickTask(CreateRef<STPlayAnimationTask>());
    m_Graph->ConnectStates(root->ID, patrol->ID);

    SaveToFile(path);
}
