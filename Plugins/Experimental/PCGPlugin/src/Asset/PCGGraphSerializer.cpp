#include "Asset/PCGGraphSerializer.hpp"
#include "Log.h"
#include "Nodes/PCGEcsProcessorNodes.hpp"
#include "Nodes/PCGGeneratorNodes.hpp"
#include "Nodes/PCGNoiseTerrainNodes.hpp"
#include "Nodes/PCGSpawnerNodes.hpp"
#include "Nodes/PCGStructuralNodes.hpp"
#include "Utils/TEFileSystem.hpp"

static TERef<GraphNode> CreateNodeByType(const TEString &rawType)
{
    TEString type = rawType;
    if (type.EndsWith("Node"))
        type = type.Left(type.Len() - 4);

    if (type == "PCGGridGenerator")
        return CreateRef<PCGGridGeneratorNode>();
    if (type == "PCGRandomScatter")
        return CreateRef<PCGRandomScatterNode>();
    if (type == "PCGPoissonDisk")
        return CreateRef<PCGPoissonDiskNode>();
    if (type == "PCGSplinePath")
        return CreateRef<PCGSplinePathNode>();

    if (type == "PCGPerlinNoise")
        return CreateRef<PCGPerlinNoiseNode>();
    if (type == "PCGSimplexNoise")
        return CreateRef<PCGSimplexNoiseNode>();
    if (type == "PCGWorleyNoise")
        return CreateRef<PCGWorleyNoiseNode>();
    if (type == "PCGElevationSlope")
        return CreateRef<PCGElevationSlopeNode>();

    if (type == "PCGWilsonMaze")
        return CreateRef<PCGWilsonMazeNode>();
    if (type == "PCGCellularAutomata")
        return CreateRef<PCGCellularAutomataNode>();
    if (type == "PCGBSPRoom")
        return CreateRef<PCGBSPRoomNode>();
    if (type == "PCGDrunkardWalk")
        return CreateRef<PCGDrunkardWalkNode>();
    if (type == "PCGWaveFunctionCollapse")
        return CreateRef<PCGWaveFunctionCollapseNode>();

    if (type == "PCGVoronoiPartition")
        return CreateRef<PCGVoronoiPartitionNode>();
    if (type == "PCGDelaunayTriangulation")
        return CreateRef<PCGDelaunayTriangulationNode>();
    if (type == "PCGPhysicsPointRelaxer")
        return CreateRef<PCGPhysicsPointRelaxerNode>();
    if (type == "PCGRaycastProjection")
        return CreateRef<PCGRaycastProjectionNode>();
    if (type == "PCGBoundsExclusion")
        return CreateRef<PCGBoundsExclusionNode>();
    if (type == "PCGComponentAttributeInjector")
        return CreateRef<PCGComponentAttributeInjectorNode>();
    if (type == "PCGEntityHierarchyLinker")
        return CreateRef<PCGEntityHierarchyLinkerNode>();
    if (type == "PCGLSystemGenerator")
        return CreateRef<PCGLSystemGeneratorNode>();
    if (type == "PCGEdgeExtractor")
        return CreateRef<PCGEdgeExtractorNode>();
    if (type == "PCGKMeansClustering")
        return CreateRef<PCGKMeansClusteringNode>();
    if (type == "PCGAStarTraversal")
        return CreateRef<PCGAStarTraversalNode>();
    if (type == "PCGComponentProximityMutator")
        return CreateRef<PCGComponentProximityMutatorNode>();

    if (type == "PCGEntitySpawner")
        return CreateRef<PCGEntitySpawnerNode>();
    if (type == "PCGTilemapSpawner")
        return CreateRef<PCGTilemapSpawnerNode>();
    if (type == "PCGPrototypeAssembler")
        return CreateRef<PCGPrototypeAssemblerNode>();

    return nullptr;
}

bool PCGGraphSerializer::SaveToFile(const PCGGraph &graph, const TEString &path)
{
    TEString out;
    out += "# TimeEngine PCG Graph Asset\n";
    out += "Version: 1.0\n";
    out += "Name: " + graph.GetName() + "\n";
    out += "NextID: " + TEString::FromUInt64(graph.GetNextID()) + "\n\n";

    // Write Nodes
    const auto &nodes = graph.GetNodes();
    out += "[Nodes] " + TEString::FromUInt64(nodes.Size()) + "\n";
    for (size_t i = 0; i < nodes.Size(); ++i)
    {
        const auto &node = nodes[i];
        if (!node)
            continue;

        out += "Node: " + TEString::FromUInt64(node->ID) + " | " + node->NodeType + " | " +
               TEString::FromFloat(node->Position.x) + " " + TEString::FromFloat(node->Position.y) + " | " +
               node->Title + "\n";

        // Properties
        for (auto it = node->Properties.begin(); it != node->Properties.end(); ++it)
        {
            out += "  Prop: " + it->first + "=" + it->second + "\n";
        }

        // Input Pins
        for (size_t p = 0; p < node->InputPins.Size(); ++p)
        {
            const auto &pin = node->InputPins[p];
            out += "  InPin: " + TEString::FromUInt64(pin.ID) + " | " + pin.Name + "\n";
        }

        // Output Pins
        for (size_t p = 0; p < node->OutputPins.Size(); ++p)
        {
            const auto &pin = node->OutputPins[p];
            out += "  OutPin: " + TEString::FromUInt64(pin.ID) + " | " + pin.Name + "\n";
        }
    }

    // Write Connections
    const auto &connections = graph.GetConnections();
    out += "\n[Connections] " + TEString::FromUInt64(connections.Size()) + "\n";
    for (size_t i = 0; i < connections.Size(); ++i)
    {
        const auto &c = connections[i];
        out += "Conn: " + TEString::FromUInt64(c.ID) + " | " + TEString::FromUInt64(c.SourcePinID) + " -> " +
               TEString::FromUInt64(c.TargetPinID) + "\n";
    }

    return TEFileSystem::WriteAllText(path, out);
}

bool PCGGraphSerializer::LoadFromFile(PCGGraph &graph, const TEString &path)
{
    if (!TEFileSystem::Exists(path))
    {
        TE_CORE_ERROR("[PCGGraphSerializer] Failed to open file for reading: {0}", path);
        return false;
    }

    graph.Clear();

    TEString text = TEFileSystem::ReadAllText(path);
    TEArray<TEString> lines = text.Split('\n');
    TERef<GraphNode> currentNode = nullptr;

    for (const auto &rawLine : lines)
    {
        TEString line = rawLine.Trim();
        if (line.IsEmpty() || line.StartsWith("#"))
            continue;

        if (line.StartsWith("Name: "))
        {
            graph.SetName(line.Mid(6));
        }
        else if (line.StartsWith("NextID: "))
        {
            graph.SetNextID(static_cast<uint64_t>(line.Mid(8).ToInt64()));
        }
        else if (line.StartsWith("Node: "))
        {
            // Node: ID | Type | PosX PosY | Title
            TEString content = line.Mid(6);
            auto parts = content.Split('|');
            if (parts.Num() >= 4)
            {
                uint64_t nodeId = static_cast<uint64_t>(parts[0].Trim().ToInt64());
                TEString typeStr = parts[1].Trim();
                TEString posStr = parts[2].Trim();
                TEString titleStr = parts[3].Trim();

                float px = 0.0f, py = 0.0f;
                auto posParts = posStr.Split(' ');
                if (posParts.Num() >= 2)
                {
                    px = posParts[0].ToFloat();
                    py = posParts[1].ToFloat();
                }

                auto node = CreateNodeByType(typeStr);
                if (node)
                {
                    node->ID = nodeId;
                    node->Position = {px, py};
                    if (!titleStr.IsEmpty())
                        node->Title = titleStr;

                    graph.AddNode(node);
                    currentNode = node;
                }
            }
        }
        else if (line.StartsWith("Prop: ") && currentNode)
        {
            TEString prop = line.Mid(6);
            int eq = prop.Find("=");
            if (eq >= 0)
            {
                TEString k = prop.Left(eq);
                TEString v = prop.Mid(eq + 1);
                currentNode->SetProperty(k.c_str(), v.c_str());
            }
        }
        else if (line.StartsWith("InPin: ") && currentNode)
        {
            TEString pinContent = line.Mid(7);
            auto parts = pinContent.Split('|');
            if (parts.Num() >= 2)
            {
                uint64_t pinId = static_cast<uint64_t>(parts[0].Trim().ToInt64());
                TEString pinName = parts[1].Trim();
                auto *p = currentNode->FindPinByName(pinName.c_str(), PinDirection::Input);
                if (!p && !currentNode->InputPins.IsEmpty())
                    p = &currentNode->InputPins[0];
                if (p)
                    p->ID = pinId;
            }
        }
        else if (line.StartsWith("OutPin: ") && currentNode)
        {
            TEString pinContent = line.Mid(8);
            auto parts = pinContent.Split('|');
            if (parts.Num() >= 2)
            {
                uint64_t pinId = static_cast<uint64_t>(parts[0].Trim().ToInt64());
                TEString pinName = parts[1].Trim();
                auto *p = currentNode->FindPinByName(pinName.c_str(), PinDirection::Output);
                if (!p && !currentNode->OutputPins.IsEmpty())
                    p = &currentNode->OutputPins[0];
                if (p)
                    p->ID = pinId;
            }
        }
        else if (line.StartsWith("Conn: "))
        {
            // Conn: ID | SrcPinID -> DstPinID
            TEString connContent = line.Mid(6);
            auto parts = connContent.Split('|');
            if (parts.Num() >= 2)
            {
                auto connParts = parts[1].Split("->");
                if (connParts.Num() >= 2)
                {
                    uint64_t srcId = static_cast<uint64_t>(connParts[0].Trim().ToInt64());
                    uint64_t dstId = static_cast<uint64_t>(connParts[1].Trim().ToInt64());
                    graph.AddConnection(srcId, dstId);
                }
            }
        }
    }

    return true;
}
