#include "SoundGraphSerializer.hpp"
#include "../Graph/SoundNodeRegistry.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

bool SoundGraphSerializer::Serialize(TERef<SoundGraph> graph, const TEString &filepath)
{
    if (!graph)
        return false;

    TEString out = "SoundGraph: 1.0\n";
    out += "Nodes:\n";

    for (const auto &pair : graph->GetNodes())
    {
        auto node = pair.second;
        out += "  - ID: " + TEString::FromInt(TECast<int>(node->GetID())) + "\n";
        out += "    Type: " + node->GetNodeTypeName() + "\n";
        out += "    PosX: " + TEString::FromFloat(node->GetPosition().x) + "\n";
        out += "    PosY: " + TEString::FromFloat(node->GetPosition().y) + "\n";
    }

    out += "Connections:\n";
    for (const auto &conn : graph->GetConnections())
    {
        out += "  - OutPin: " + TEString::FromInt(TECast<int>(conn.OutputPinID)) + "\n";
        out += "    InPin: " + TEString::FromInt(TECast<int>(conn.InputPinID)) + "\n";
    }

    return TEFileSystem::WriteAllText(filepath, out);
}

bool SoundGraphSerializer::Deserialize(TERef<SoundGraph> graph, const TEString &filepath)
{
    if (!graph)
        return false;

    if (!TEFileSystem::Exists(filepath))
        return false;

    graph->Clear();

    TEString content = TEFileSystem::ReadAllText(filepath);
    TEArray<TEString> lines = content.Split('\n');

    enum class Section
    {
        None,
        Nodes,
        Connections
    };
    Section currentSection = Section::None;

    for (size_t i = 0; i < lines.Size(); ++i)
    {
        TEString line = lines[i].Trim();
        if (line.IsEmpty() || line.StartsWith("#"))
            continue;

        if (line.StartsWith("Nodes:"))
        {
            currentSection = Section::Nodes;
            continue;
        }
        else if (line.StartsWith("Connections:"))
        {
            currentSection = Section::Connections;
            continue;
        }

        if (currentSection == Section::Nodes)
        {
            if (line.StartsWith("- ID:"))
            {
                TEString typeName = "";
                float posX = 100.0f;
                float posY = 100.0f;

                while (i + 1 < lines.Size())
                {
                    TEString nextLine = lines[i + 1].Trim();
                    if (nextLine.StartsWith("- ID:") || nextLine.StartsWith("Connections:") || nextLine.IsEmpty())
                        break;

                    if (nextLine.StartsWith("Type:"))
                        typeName = nextLine.substr(5).Trim();
                    else if (nextLine.StartsWith("PosX:"))
                        posX = nextLine.substr(5).Trim().ToFloat();
                    else if (nextLine.StartsWith("PosY:"))
                        posY = nextLine.substr(5).Trim().ToFloat();

                    ++i;
                }

                if (!typeName.IsEmpty())
                {
                    auto node = SoundNodeRegistry::CreateNode(typeName);
                    if (node)
                    {
                        node->SetPosition(TEVector2(posX, posY));
                        graph->AddNode(node);
                    }
                }
            }
        }
        else if (currentSection == Section::Connections)
        {
            if (line.StartsWith("- OutPin:"))
            {
                TEString outPinStr = line.substr(9).Trim();
                uint64_t outPin = TECast<uint64_t>(outPinStr.ToInt());

                if (i + 1 < lines.Size())
                {
                    TEString nextLine = lines[i + 1].Trim();
                    if (nextLine.StartsWith("InPin:"))
                    {
                        TEString inPinStr = nextLine.substr(6).Trim();
                        uint64_t inPin = TECast<uint64_t>(inPinStr.ToInt());
                        graph->ConnectPins(outPin, inPin);
                        ++i;
                    }
                }
            }
        }
    }

    return true;
}
