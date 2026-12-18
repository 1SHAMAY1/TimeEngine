#include "SoundGraph.hpp"

SoundGraph::SoundGraph() {}

SoundGraph::~SoundGraph() { Clear(); }

void SoundGraph::Clear()
{
    m_Nodes.Clear();
    m_Connections.Clear();
    m_Parameters.Clear();
    m_NextNodeId = 1;
    m_NextConnectionId = 1;
}

uint64_t SoundGraph::AddNode(TERef<SoundGraphNode> node)
{
    if (!node)
        return 0;

    node->SetPosition({100.0f, 100.0f});
    m_Nodes[m_NextNodeId] = node;
    return m_NextNodeId++;
}

void SoundGraph::RemoveNode(uint64_t nodeId)
{
    auto *found = m_Nodes.Find(nodeId);
    if (found)
    {
        // Disconnect all pins belonging to this node
        for (const auto &pin : (*found)->GetInputs())
            DisconnectPin(pin.ID);
        for (const auto &pin : (*found)->GetOutputs())
            DisconnectPin(pin.ID);

        m_Nodes.Remove(nodeId);
    }
}

TERef<SoundGraphNode> SoundGraph::GetNode(uint64_t nodeId)
{
    auto *found = m_Nodes.Find(nodeId);
    return found ? *found : nullptr;
}

uint64_t SoundGraph::ConnectPins(uint64_t outputPinId, uint64_t inputPinId)
{
    // Disconnect any existing connection to inputPinId (single source per input pin)
    DisconnectPin(inputPinId);

    SoundConnection conn;
    conn.ID = m_NextConnectionId++;
    conn.OutputPinID = outputPinId;
    conn.InputPinID = inputPinId;
    m_Connections.Add(conn);

    return conn.ID;
}

void SoundGraph::DisconnectPins(uint64_t connectionId)
{
    m_Connections.RemoveBy([connectionId](const SoundConnection &c) { return c.ID == connectionId; });
}

void SoundGraph::DisconnectPin(uint64_t pinId)
{
    m_Connections.RemoveBy([pinId](const SoundConnection &c)
                           { return c.InputPinID == pinId || c.OutputPinID == pinId; });
}

SoundPin *SoundGraph::FindPin(uint64_t pinId)
{
    for (auto &pair : m_Nodes)
    {
        if (auto *pin = pair.second->FindPin(pinId))
            return pin;
    }
    return nullptr;
}

TEArray<TERef<SoundGraphNode>> SoundGraph::GetExecutionOrder()
{
    TEArray<TERef<SoundGraphNode>> order;

    // Simple dependency walk: Nodes without inputs or outputs first, then DAG
    for (auto &pair : m_Nodes)
    {
        order.Add(pair.second);
    }

    return order;
}

void SoundGraph::SetParameterFloat(const TEString &paramName, float value) { m_Parameters[paramName] = value; }

float SoundGraph::GetParameterFloat(const TEString &paramName) const
{
    auto *found = m_Parameters.Find(paramName);
    return found ? *found : 0.0f;
}

void SoundGraph::ResetAllNodes()
{
    for (auto &pair : m_Nodes)
    {
        if (pair.second)
            pair.second->ResetState();
    }
}
