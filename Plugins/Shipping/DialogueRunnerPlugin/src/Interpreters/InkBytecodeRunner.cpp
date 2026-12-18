#include "InkBytecodeRunner.hpp"

bool InkBytecodeRunner::LoadFromJson(const TEString &inkJson)
{
    Reset();
    m_RawJson = inkJson;
    if (inkJson.IsEmpty())
        return false;

    // Scan for simple text strings, knot containers, choices, and diverts in .ink.json
    int pos = 0;
    while (pos < TECast<int>(inkJson.Length()))
    {
        int strStart = inkJson.Find("\"", ESearchCase::CaseSensitive, ESearchDir::FromStart, pos);
        if (strStart == -1)
            break;
        int strEnd = inkJson.Find("\"", ESearchCase::CaseSensitive, ESearchDir::FromStart, strStart + 1);
        if (strEnd == -1)
            break;

        TEString token = inkJson.Substr(static_cast<size_t>(strStart) + 1, static_cast<size_t>(strEnd - strStart - 1));

        if (token.Length() > 1 && token[0] == '^')
        {
            // Dialogue text line in Ink
            TEString line = token.Substr(1);
            if (!line.IsEmpty() && line != "\n")
            {
                m_Lines.Add(line);
            }
        }
        else if (token.StartsWith("->"))
        {
            // Divert instruction
            TEString target = token.Substr(2);
            while (!target.IsEmpty() && target[0] == ' ')
                target = target.Substr(1);
            if (!target.IsEmpty())
            {
                m_KnotAddresses[target] = m_Lines.Num();
            }
        }
        else if (token.StartsWith("#"))
        {
            // Tag line
            m_CurrentTags.Add(token.Substr(1));
        }

        pos = strEnd + 1;
    }

    m_bCanContinue = !m_Lines.IsEmpty();
    m_InstructionPointer = 0;
    return true;
}

bool InkBytecodeRunner::CanContinue() const { return m_bCanContinue && m_InstructionPointer < m_Lines.Num(); }

TEString InkBytecodeRunner::Continue(NarrativeBlackboard *blackboard)
{
    if (!CanContinue())
        return "";

    TEString text = m_Lines[m_InstructionPointer++];

    // Extract speaker prefix if present (e.g. "Guard: Halt who goes there!")
    int colon = text.Find(":");
    if (colon != -1 && colon < 20)
    {
        m_CurrentSpeaker = text.Substr(0, static_cast<size_t>(colon));
        text = text.Substr(static_cast<size_t>(colon) + 1);
        while (!text.IsEmpty() && text[0] == ' ')
            text = text.Substr(1);
    }
    else
    {
        m_CurrentSpeaker.Clear();
    }

    if (m_InstructionPointer >= m_Lines.Num())
    {
        m_bCanContinue = false;
    }

    return text;
}

bool InkBytecodeRunner::ChooseChoiceIndex(int index)
{
    if (index < 0 || index >= static_cast<int>(m_CurrentChoices.Num()))
        return false;

    TEString target = m_CurrentChoices[index].TargetPath;
    m_CurrentChoices.Clear();

    if (!target.IsEmpty())
    {
        return JumpToPath(target);
    }

    m_bCanContinue = m_InstructionPointer < m_Lines.Num();
    return true;
}

bool InkBytecodeRunner::JumpToPath(const TEString &path)
{
    auto *found = m_KnotAddresses.Find(path);
    if (found)
    {
        m_InstructionPointer = *found;
        m_bCanContinue = m_InstructionPointer < m_Lines.Num();
        return true;
    }
    return false;
}

void InkBytecodeRunner::Reset()
{
    m_bCanContinue = false;
    m_InstructionPointer = 0;
    m_CurrentSpeaker.Clear();
    m_CurrentTags.Clear();
    m_CurrentChoices.Clear();
    m_Lines.Clear();
    m_KnotAddresses.Clear();
    m_VisitCounts.Clear();
}
