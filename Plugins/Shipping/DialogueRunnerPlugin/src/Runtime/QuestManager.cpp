#include "QuestManager.hpp"

void QuestManager::RegisterQuest(const QuestData &quest) { m_Quests[quest.ID] = quest; }

void QuestManager::UnregisterQuest(const TEString &questID) { m_Quests.Remove(questID); }

bool QuestManager::HasQuest(const TEString &questID) const { return m_Quests.Find(questID) != nullptr; }

QuestData *QuestManager::GetQuest(const TEString &questID) { return m_Quests.Find(questID); }

const QuestData *QuestManager::GetQuest(const TEString &questID) const { return m_Quests.Find(questID); }

void QuestManager::SetQuestStatus(const TEString &questID, QuestStatus status)
{
    auto *quest = GetQuest(questID);
    if (quest)
    {
        if (quest->Status != status)
        {
            quest->Status = status;
            for (auto &cb : m_Observers)
            {
                if (cb)
                    cb(questID, status);
            }
        }
    }
}

QuestStatus QuestManager::GetQuestStatus(const TEString &questID) const
{
    const auto *quest = GetQuest(questID);
    if (quest)
        return quest->Status;
    return QuestStatus::NotStarted;
}

bool QuestManager::SetObjectiveProgress(const TEString &questID, const TEString &objectiveID, int progress)
{
    auto *quest = GetQuest(questID);
    if (!quest)
        return false;

    for (int i = 0; i < quest->Objectives.Num(); ++i)
    {
        if (quest->Objectives[i].ID == objectiveID)
        {
            quest->Objectives[i].CurrentProgress = progress;
            if (quest->Objectives[i].CurrentProgress >= quest->Objectives[i].TargetProgress)
            {
                quest->Objectives[i].bIsCompleted = true;
            }
            return true;
        }
    }
    return false;
}

bool QuestManager::CompleteObjective(const TEString &questID, const TEString &objectiveID)
{
    auto *quest = GetQuest(questID);
    if (!quest)
        return false;

    for (int i = 0; i < quest->Objectives.Num(); ++i)
    {
        if (quest->Objectives[i].ID == objectiveID)
        {
            quest->Objectives[i].bIsCompleted = true;
            quest->Objectives[i].CurrentProgress = quest->Objectives[i].TargetProgress;
            return true;
        }
    }
    return false;
}

void QuestManager::AddObserver(QuestStatusChangeCallback callback) { m_Observers.Add(callback); }

void QuestManager::ClearObservers() { m_Observers.Clear(); }

void QuestManager::Clear() { m_Quests.Clear(); }

TEString QuestManager::SerializeNativeText() const
{
    TEString out;
    out += "QuestCount: " + TEString::FromInt(static_cast<int>(m_Quests.Num())) + "\n";
    m_Quests.ForEach([&out](const TEString &k, const QuestData &q)
    {
        out += "Quest: " + q.ID + "|" + q.Title + "|" + q.Description + "|" + TEString::FromInt(static_cast<int>(q.Status)) + "\n";
        for (int i = 0; i < q.Objectives.Num(); ++i)
        {
            const auto &obj = q.Objectives[i];
            out += "QuestObj: " + q.ID + "|" + obj.ID + "|" + obj.Description + "|" + (obj.bIsCompleted ? "1" : "0")
                + "|" + TEString::FromInt(obj.CurrentProgress) + "|" + TEString::FromInt(obj.TargetProgress) + "\n";
        }
    });
    return out;
}

bool QuestManager::DeserializeNativeText(const TEString &text)
{
    Clear();
    if (text.IsEmpty())
        return true;

    TEArray<TEString> lines = text.Split('\n');
    for (TEString line : lines)
    {
        line = line.Trim();

        if (line.StartsWith("Quest: "))
        {
            TEString content = line.Substr(7);
            TEArray<TEString> parts = content.Split('|');
            if (parts.Num() >= 4)
            {
                QuestData q;
                q.ID = parts[0];
                q.Title = parts[1];
                q.Description = parts[2];
                q.Status = static_cast<QuestStatus>(parts[3].ToInt());
                m_Quests[parts[0]] = q;
            }
        }
        else if (line.StartsWith("QuestObj: "))
        {
            TEString content = line.Substr(10);
            TEArray<TEString> parts = content.Split('|');
            if (parts.Num() >= 6)
            {
                auto *q = GetQuest(parts[0]);
                if (q)
                {
                    QuestObjective obj;
                    obj.ID = parts[1];
                    obj.Description = parts[2];
                    obj.bIsCompleted = (parts[3].ToInt() != 0);
                    obj.CurrentProgress = parts[4].ToInt();
                    obj.TargetProgress = parts[5].ToInt();
                    q->Objectives.Add(obj);
                }
            }
        }
    }
    return true;
}
