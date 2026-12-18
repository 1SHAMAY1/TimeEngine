#include "YarnNodeRunner.hpp"

bool YarnNodeRunner::LoadFromYarnSource(const TEString &yarnText)
{
    Reset();
    if (yarnText.IsEmpty())
        return false;

    ParseNodes(yarnText);

    // Default start at "Start" or first node
    if (m_Nodes.Find("Start"))
    {
        JumpToNode("Start");
    }
    else if (!m_Nodes.IsEmpty())
    {
        JumpToNode(m_Nodes.begin()->first);
    }

    return m_bCanContinue;
}

void YarnNodeRunner::ParseNodes(const TEString &yarnText)
{
    TEArray<TEString> lines = yarnText.Split('\n');
    YarnNode currentNode;
    bool inBody = false;

    for (TEString line : lines)
    {
        // Strip trailing \r
        if (!line.IsEmpty() && line[line.Length() - 1] == '\r')
            line = line.Substr(0, line.Length() - 1);

        if (line == "===")
        {
            if (!currentNode.Title.IsEmpty())
            {
                m_Nodes[currentNode.Title] = currentNode;
            }
            currentNode = YarnNode();
            inBody = false;
            continue;
        }

        if (!inBody)
        {
            if (line == "---")
            {
                inBody = true;
            }
            else if (line.Find("title:") == 0)
            {
                currentNode.Title = line.Substr(6);
                while (!currentNode.Title.IsEmpty() && isspace(TECast<unsigned char>(currentNode.Title[0])))
                    currentNode.Title = currentNode.Title.Substr(1);
                while (!currentNode.Title.IsEmpty() &&
                       isspace(TECast<unsigned char>(currentNode.Title[currentNode.Title.Length() - 1])))
                    currentNode.Title = currentNode.Title.Substr(0, currentNode.Title.Length() - 1);
            }
        }
        else
        {
            currentNode.BodyLines.Add(line);
        }
    }

    if (!currentNode.Title.IsEmpty())
    {
        m_Nodes[currentNode.Title] = currentNode;
    }
}

bool YarnNodeRunner::CanContinue() const { return m_bCanContinue; }

TEString YarnNodeRunner::Continue(NarrativeBlackboard *blackboard)
{
    if (!CanContinue())
        return "";

    auto *node = m_Nodes.Find(m_CurrentNodeTitle);
    if (!node)
    {
        m_bCanContinue = false;
        return "";
    }

    m_CurrentChoices.Clear();

    while (m_CurrentLineIndex < node->BodyLines.Num())
    {
        TEString line = node->BodyLines[m_CurrentLineIndex++];

        // Trim leading spaces
        while (!line.IsEmpty() && isspace(TECast<unsigned char>(line[0])))
            line = line.Substr(1);

        if (line.IsEmpty() || line.Find("//") == 0)
            continue;

        // Command <<...>>
        if (line.StartsWith("<<") && line.FindLast(">>") != -1)
        {
            int rFindPos = line.FindLast(">>");
            TEString cmd = line.Substr(2, static_cast<size_t>(rFindPos) - 2);
            EvaluateCommandLine(cmd, blackboard);
            continue;
        }

        // Choice option ->
        if (line.StartsWith("->"))
        {
            StoryChoice choice;
            choice.Index = TECast<int>(m_CurrentChoices.Num());
            choice.Text = line.Substr(2);
            while (!choice.Text.IsEmpty() && isspace(TECast<unsigned char>(choice.Text[0])))
                choice.Text = choice.Text.Substr(1);
            m_CurrentChoices.Add(choice);

            // Collect all adjacent choices
            while (m_CurrentLineIndex < node->BodyLines.Num())
            {
                TEString nextLine = node->BodyLines[m_CurrentLineIndex];
                while (!nextLine.IsEmpty() && isspace(TECast<unsigned char>(nextLine[0])))
                    nextLine = nextLine.Substr(1);
                if (nextLine.StartsWith("->"))
                {
                    StoryChoice nextChoice;
                    nextChoice.Index = TECast<int>(m_CurrentChoices.Num());
                    nextChoice.Text = nextLine.Substr(2);
                    while (!nextChoice.Text.IsEmpty() && isspace(TECast<unsigned char>(nextChoice.Text[0])))
                        nextChoice.Text = nextChoice.Text.Substr(1);
                    m_CurrentChoices.Add(nextChoice);
                    m_CurrentLineIndex++;
                }
                else
                {
                    break;
                }
            }

            m_bCanContinue = false; // Pause at choice
            return "";
        }

        // Regular dialogue line
        int colon = line.Find(":");
        if (colon != -1 && colon < 20)
        {
            m_CurrentSpeaker = line.Substr(0, static_cast<size_t>(colon));
            line = line.Substr(static_cast<size_t>(colon) + 1);
            while (!line.IsEmpty() && line[0] == ' ')
                line = line.Substr(1);
        }
        else
        {
            m_CurrentSpeaker.Clear();
        }

        if (m_CurrentLineIndex >= node->BodyLines.Num())
        {
            m_bCanContinue = false;
        }

        return line;
    }

    m_bCanContinue = false;
    return "";
}

void YarnNodeRunner::EvaluateCommandLine(const TEString &cmd, NarrativeBlackboard *blackboard)
{
    if (!blackboard)
        return;

    TEString trimmed = cmd;
    while (!trimmed.IsEmpty() && isspace(TECast<unsigned char>(trimmed[0])))
        trimmed = trimmed.Substr(1);

    if (trimmed.StartsWith("set "))
    {
        // <<set $var = val>>
        TEString expr = trimmed.Substr(4);
        int eq = expr.Find("=");
        if (eq != -1)
        {
            TEString var = expr.Substr(0, static_cast<size_t>(eq));
            TEString val = expr.Substr(static_cast<size_t>(eq) + 1);
            while (!var.IsEmpty() && (isspace(TECast<unsigned char>(var[0])) || var[0] == '$'))
                var = var.Substr(1);
            while (!var.IsEmpty() && isspace(TECast<unsigned char>(var[var.Length() - 1])))
                var = var.Substr(0, var.Length() - 1);

            while (!val.IsEmpty() && isspace(TECast<unsigned char>(val[0])))
                val = val.Substr(1);
            while (!val.IsEmpty() && isspace(TECast<unsigned char>(val[val.Length() - 1])))
                val = val.Substr(0, val.Length() - 1);

            blackboard->Set(var, NarrativeValue::Parse(val));
        }
    }
}

bool YarnNodeRunner::ChooseChoiceIndex(int index)
{
    if (index < 0 || index >= TECast<int>(m_CurrentChoices.Num()))
        return false;

    m_CurrentChoices.Clear();
    auto *node = m_Nodes.Find(m_CurrentNodeTitle);
    if (node)
    {
        m_bCanContinue = m_CurrentLineIndex < node->BodyLines.Num();
        return true;
    }
    return false;
}

bool YarnNodeRunner::JumpToNode(const TEString &nodeTitle)
{
    auto *node = m_Nodes.Find(nodeTitle);
    if (node)
    {
        m_CurrentNodeTitle = nodeTitle;
        m_CurrentLineIndex = 0;
        m_bCanContinue = !node->BodyLines.IsEmpty();
        m_CurrentChoices.Clear();
        return true;
    }
    return false;
}

void YarnNodeRunner::Reset()
{
    m_Nodes.Clear();
    m_CurrentNodeTitle.Clear();
    m_CurrentLineIndex = 0;
    m_CurrentSpeaker.Clear();
    m_CurrentChoices.Clear();
    m_bCanContinue = false;
}
