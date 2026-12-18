#include "DialogueTreeSerializer.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

static TEString EscapePipes(const TEString &str)
{
    TEString result;
    result.Reserve(str.Length() + 8);
    for (size_t i = 0; i < str.Length(); ++i)
    {
        char c = str.c_str()[i];
        if (c == '|')
            result += "\\|";
        else if (c == '\\')
            result += "\\\\";
        else if (c == '\n')
            result += "\\n";
        else if (c == '\r')
            result += "\\r";
        else
            result += c;
    }
    return result;
}

static TEString UnescapePipes(const TEString &str)
{
    TEString result;
    result.Reserve(str.Length());
    for (size_t i = 0; i < str.Length(); ++i)
    {
        if (str.c_str()[i] == '\\' && i + 1 < str.Length())
        {
            char next = str.c_str()[i + 1];
            if (next == '|')
                result += '|';
            else if (next == '\\')
                result += '\\';
            else if (next == 'n')
                result += '\n';
            else if (next == 'r')
                result += '\r';
            else
                result += next;
            ++i;
        }
        else
        {
            result += str.c_str()[i];
        }
    }
    return result;
}

static TEArray<TEString> SplitPipe(const TEString &line)
{
    TEArray<TEString> parts;
    TEString cur;
    for (size_t i = 0; i < line.Length(); ++i)
    {
        if (line.c_str()[i] == '\\' && i + 1 < line.Length() && (line.c_str()[i + 1] == '|' || line.c_str()[i + 1] == '\\'))
        {
            cur += line.c_str()[i];
            cur += line.c_str()[i + 1];
            ++i;
        }
        else if (line.c_str()[i] == '|')
        {
            parts.Add(UnescapePipes(cur));
            cur.Clear();
        }
        else
        {
            cur += line.c_str()[i];
        }
    }
    parts.Add(UnescapePipes(cur));
    return parts;
}

TEString DialogueTreeSerializer::SerializeToNativeText(const DialogueGraph &graph)
{
    TEString out;
    out += "[TimeDialogueGraph]\n";
    out += "Version: 1\n";
    out += "EntryNodeID: " + TEString::FromUInt64(graph.GetEntryNodeID()) + "\n";

    for (const auto &node : graph.GetNodes())
    {
        out += "Node: ";
        out += TEString::FromUInt64(node.ID) + "|";
        out += EscapePipes(node.Title) + "|";
        out += TEString::FromInt(static_cast<int>(node.Type)) + "|";
        out += TEString::FromFloat(node.Position.x) + " " + TEString::FromFloat(node.Position.y) + "|";
        out += EscapePipes(node.Speaker) + "|";
        out += EscapePipes(node.Text) + "|";
        out += EscapePipes(node.LocalizedKey) + "|";
        out += EscapePipes(node.PortraitTag) + "|";
        out += EscapePipes(node.ConditionVar) + "|";
        out += TEString::FromInt(static_cast<int>(node.ConditionOp)) + "|";
        out += EscapePipes(node.ConditionValue.AsString()) + "|";
        out += EscapePipes(node.ActionVar) + "|";
        out += TEString::FromInt(static_cast<int>(node.ActionOp)) + "|";
        out += EscapePipes(node.ActionValue.AsString()) + "|";
        out += EscapePipes(node.CustomFunction) + "|";
        out += EscapePipes(node.CustomArgs) + "|";
        out += EscapePipes(node.QuestID) + "|";
        out += TEString::FromInt(static_cast<int>(node.TargetQuestStatus)) + "|";
        out += EscapePipes(node.ObjectiveID) + "|";
        out += EscapePipes(node.DivertTargetKnot) + "\n";

        for (const auto &ch : node.Choices)
        {
            out += "Choice: ";
            out += TEString::FromUInt64(node.ID) + "|";
            out += TEString::FromInt(ch.Index) + "|";
            out += EscapePipes(ch.Text) + "|";
            out += EscapePipes(ch.ConditionExpression) + "\n";
        }

        for (const auto &pin : node.InputPins)
        {
            out += "Pin: ";
            out += TEString::FromUInt64(node.ID) + "|";
            out += TEString::FromUInt64(pin.ID) + "|";
            out += EscapePipes(pin.Name) + "|";
            out += TEString::FromInt(static_cast<int>(pin.Type.GetKind())) + "|";
            out += "0\n"; // 0 = Input
        }

        for (const auto &pin : node.OutputPins)
        {
            out += "Pin: ";
            out += TEString::FromUInt64(node.ID) + "|";
            out += TEString::FromUInt64(pin.ID) + "|";
            out += EscapePipes(pin.Name) + "|";
            out += TEString::FromInt(static_cast<int>(pin.Type.GetKind())) + "|";
            out += "1\n"; // 1 = Output
        }
    }

    for (const auto &conn : graph.GetConnections())
    {
        out += "Connection: ";
        out += TEString::FromUInt64(conn.ID) + "|";
        out += TEString::FromUInt64(conn.SourceNodeID) + "|";
        out += TEString::FromUInt64(conn.SourcePinID) + "|";
        out += TEString::FromUInt64(conn.TargetNodeID) + "|";
        out += TEString::FromUInt64(conn.TargetPinID) + "\n";
    }

    return out;
}

bool DialogueTreeSerializer::DeserializeFromNativeText(DialogueGraph &graph, const TEString &text)
{
    if (text.IsEmpty())
        return false;

    graph.Clear();

    TEArray<TEString> lines = text.Split('\n');
    for (TEString line : lines)
    {
        line = line.Trim();
        if (line.IsEmpty() || line.StartsWith("//"))
            continue;

        if (line.StartsWith("EntryNodeID: "))
        {
            uint64_t entryId = line.Mid(13).ToUInt64();
            graph.SetEntryNodeID(entryId);
        }
        else if (line.StartsWith("Node: "))
        {
            TEString data = line.Mid(6);
            auto parts = SplitPipe(data);
            if (parts.Num() >= 20)
            {
                DialogueGraphNode node;
                node.ID = parts[0].ToUInt64();
                node.Title = parts[1];
                node.Type = static_cast<NarrativeNodeType>(parts[2].ToInt());

                auto posParts = parts[3].Split(' ');
                if (posParts.Num() >= 2)
                {
                    node.Position.x = posParts[0].ToFloat();
                    node.Position.y = posParts[1].ToFloat();
                }

                node.Speaker = parts[4];
                node.Text = parts[5];
                node.LocalizedKey = parts[6];
                node.PortraitTag = parts[7];
                node.ConditionVar = parts[8];
                node.ConditionOp = static_cast<ComparisonOp>(parts[9].ToInt());
                node.ConditionValue = NarrativeValue::Parse(parts[10]);
                node.ActionVar = parts[11];
                node.ActionOp = static_cast<MutationOp>(parts[12].ToInt());
                node.ActionValue = NarrativeValue::Parse(parts[13]);
                node.CustomFunction = parts[14];
                node.CustomArgs = parts[15];
                node.QuestID = parts[16];
                node.TargetQuestStatus = static_cast<QuestStatus>(parts[17].ToInt());
                node.ObjectiveID = parts[18];
                node.DivertTargetKnot = parts[19];

                graph.GetNodes().Add(node);
            }
        }
        else if (line.StartsWith("Choice: "))
        {
            TEString data = line.Mid(8);
            auto parts = SplitPipe(data);
            if (parts.Num() >= 4)
            {
                uint64_t nodeId = parts[0].ToUInt64();
                auto *node = graph.FindNode(nodeId);
                if (node)
                {
                    StoryChoice ch;
                    ch.Index = parts[1].ToInt();
                    ch.Text = parts[2];
                    ch.ConditionExpression = parts[3];
                    node->Choices.Add(ch);
                }
            }
        }
        else if (line.StartsWith("Pin: "))
        {
            TEString data = line.Mid(5);
            auto parts = SplitPipe(data);
            if (parts.Num() >= 5)
            {
                uint64_t nodeId = parts[0].ToUInt64();
                auto *node = graph.FindNode(nodeId);
                if (node)
                {
                    DialogueGraphPin pin;
                    pin.NodeID = nodeId;
                    pin.ID = parts[1].ToUInt64();
                    pin.Name = parts[2];
                    pin.Type.SetKind(static_cast<GraphPinKind>(parts[3].ToInt()));
                    pin.Direction = (parts[4].ToInt() == 0) ? PinDirection::Input : PinDirection::Output;

                    if (pin.Direction == PinDirection::Input)
                        node->InputPins.Add(pin);
                    else
                        node->OutputPins.Add(pin);
                }
            }
        }
        else if (line.StartsWith("Connection: "))
        {
            TEString data = line.Mid(12);
            auto parts = SplitPipe(data);
            if (parts.Num() >= 5)
            {
                DialogueGraphConnection conn;
                conn.ID = parts[0].ToUInt64();
                conn.SourceNodeID = parts[1].ToUInt64();
                conn.SourcePinID = parts[2].ToUInt64();
                conn.TargetNodeID = parts[3].ToUInt64();
                conn.TargetPinID = parts[4].ToUInt64();

                if (conn.SourceNodeID != 0 && conn.TargetNodeID != 0)
                {
                    graph.GetConnections().Add(conn);
                }
            }
        }
    }

    return true;
}

bool DialogueTreeSerializer::SaveToFile(const DialogueGraph &graph, const TEString &filepath)
{
    TEString content = SerializeToNativeText(graph);
    return TEFileSystem::WriteAllText(filepath, content);
}

bool DialogueTreeSerializer::LoadFromFile(DialogueGraph &graph, const TEString &filepath)
{
    TEString content = TEFileSystem::ReadAllText(filepath);
    if (content.IsEmpty())
        return false;

    return DeserializeFromNativeText(graph, content);
}
