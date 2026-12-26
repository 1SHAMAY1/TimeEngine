#include "Core/DialogueAsset.hpp"
#include "AssetTypeRegistry.hpp"
#include "AssetWorld.hpp"
#include "AssetManager.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
uint64_t ParseU64(const TEString &str)
{
    uint64_t result = 0;
    const char *raw = str.c_str();
    for (size_t i = 0; i < str.Length(); ++i)
    {
        if (raw[i] < '0' || raw[i] > '9')
            break;
        result = result * 10u + static_cast<uint64_t>(raw[i] - '0');
    }
    return result;
}

uint32_t ParseU32(const TEString &str)
{
    return static_cast<uint32_t>(ParseU64(str));
}

TEString U64ToStr(uint64_t v)
{
    if (v == 0)
        return "0";
    TEString rev;
    while (v > 0)
    {
        rev += static_cast<char>('0' + (v % 10u));
        v /= 10u;
    }
    TEString out;
    const char *raw = rev.c_str();
    for (size_t i = rev.Length(); i > 0; --i)
        out += raw[i - 1];
    return out;
}

TEString U32ToStr(uint32_t v)
{
    return U64ToStr(static_cast<uint64_t>(v));
}
} // namespace

DialogueAuthor &DialogueAsset::AddAuthor(const TEString &displayName, const TEString &tag)
{
    DialogueAuthor author;
    author.AuthorID = m_NextAuthorID++;
    author.DisplayName = displayName;
    author.Tag = tag;
    Authors.Add(author);
    return Authors[Authors.Size() - 1];
}

bool DialogueAsset::RemoveAuthor(uint64_t authorID)
{
    for (size_t i = 0; i < Authors.Size(); ++i)
    {
        if (Authors[i].AuthorID == authorID)
        {
            Authors.RemoveAt(i);
            return true;
        }
    }
    return false;
}

DialogueAuthor *DialogueAsset::FindAuthor(uint64_t authorID)
{
    for (size_t i = 0; i < Authors.Size(); ++i)
    {
        if (Authors[i].AuthorID == authorID)
            return &Authors[i];
    }
    return nullptr;
}

const DialogueAuthor *DialogueAsset::FindAuthor(uint64_t authorID) const
{
    for (size_t i = 0; i < Authors.Size(); ++i)
    {
        if (Authors[i].AuthorID == authorID)
            return &Authors[i];
    }
    return nullptr;
}

DialogueState &DialogueAsset::AddState(uint64_t authorID, const TEString &text)
{
    DialogueState state;
    state.StateID = m_NextStateID++;
    state.AuthorID = authorID;
    state.Text = text;
    if (EntryStateID == 0)
        EntryStateID = state.StateID;
    States.Add(state);
    return States[States.Size() - 1];
}

bool DialogueAsset::RemoveState(uint64_t stateID)
{
    for (size_t i = 0; i < States.Size(); ++i)
    {
        if (States[i].StateID == stateID)
        {
            States.RemoveAt(i);
            if (EntryStateID == stateID)
                EntryStateID = States.Size() > 0 ? States[0].StateID : 0;
            return true;
        }
    }
    return false;
}

DialogueState *DialogueAsset::FindState(uint64_t stateID)
{
    for (size_t i = 0; i < States.Size(); ++i)
    {
        if (States[i].StateID == stateID)
            return &States[i];
    }
    return nullptr;
}

const DialogueState *DialogueAsset::FindState(uint64_t stateID) const
{
    for (size_t i = 0; i < States.Size(); ++i)
    {
        if (States[i].StateID == stateID)
            return &States[i];
    }
    return nullptr;
}

TEString DialogueAsset::EscapeField(const TEString &value)
{
    TEString out;
    const char *raw = value.c_str();
    for (size_t i = 0; i < value.Length(); ++i)
    {
        char c = raw[i];
        if (c == '\\')
            out += "\\\\";
        else if (c == '|')
            out += "\\p";
        else if (c == '\n')
            out += "\\n";
        else if (c == '\r')
            continue;
        else
            out += c;
    }
    return out;
}

TEString DialogueAsset::UnescapeField(const TEString &value)
{
    TEString out;
    const char *raw = value.c_str();
    for (size_t i = 0; i < value.Length(); ++i)
    {
        if (raw[i] == '\\' && i + 1 < value.Length())
        {
            char next = raw[++i];
            if (next == 'p')
                out += '|';
            else if (next == 'n')
                out += '\n';
            else if (next == '\\')
                out += '\\';
            else
                out += next;
        }
        else
        {
            out += raw[i];
        }
    }
    return out;
}

TEArray<TEString> DialogueAsset::SplitPipe(const TEString &line)
{
    TEArray<TEString> parts;
    TEString current;
    const char *raw = line.c_str();
    for (size_t i = 0; i < line.Length(); ++i)
    {
        if (raw[i] == '|')
        {
            parts.Add(current);
            current = "";
        }
        else
        {
            current += raw[i];
        }
    }
    parts.Add(current);
    return parts;
}

TEString DialogueAsset::SerializeToText() const
{
    TEString out;
    out += "Dialogue: " + EscapeField(DialogueName) + "\n";
    out += "Type: Dialogue\n";
    out += "EntryStateID: " + U64ToStr(EntryStateID) + "\n";
    out += "AuthorCount: " + U64ToStr(static_cast<uint64_t>(Authors.Size())) + "\n";
    for (size_t i = 0; i < Authors.Size(); ++i)
    {
        const DialogueAuthor &a = Authors[i];
        out += "Author: " + U64ToStr(a.AuthorID) + "|" + EscapeField(a.DisplayName) + "|" + EscapeField(a.Tag) + "|" +
               U32ToStr(a.ColorARGB) + "\n";
    }

    out += "StateCount: " + U64ToStr(static_cast<uint64_t>(States.Size())) + "\n";
    for (size_t i = 0; i < States.Size(); ++i)
    {
        const DialogueState &s = States[i];
        out += "State: " + U64ToStr(s.StateID) + "|" + U64ToStr(s.AuthorID) + "|" + EscapeField(s.Text) + "|" +
               EscapeField(s.OnEnterTScript) + "|" + EscapeField(s.OnExitTScript) + "\n";
        for (size_t b = 0; b < s.Branches.Size(); ++b)
        {
            const DialogueBranch &br = s.Branches[b];
            out += "Branch: " + U64ToStr(s.StateID) + "|" + U64ToStr(br.BranchID) + "|" + EscapeField(br.Label) + "|" +
                   EscapeField(br.InputAction) + "|" + U64ToStr(br.TargetStateID) + "|" +
                   EscapeField(br.ConditionTScript) + "|" + EscapeField(br.OnSelectTScript) + "\n";
        }
    }
    return out;
}

bool DialogueAsset::DeserializeFromText(const TEString &text)
{
    Authors.Clear();
    States.Clear();
    EntryStateID = 0;
    m_NextAuthorID = 1;
    m_NextStateID = 1;
    m_NextBranchID = 1;

    const char *raw = text.c_str();
    size_t len = text.Length();
    size_t start = 0;
    while (start <= len)
    {
        size_t end = start;
        while (end < len && raw[end] != '\n')
            ++end;

        size_t trimEnd = end;
        if (trimEnd > start && raw[trimEnd - 1] == '\r')
            --trimEnd;

        TEString line;
        for (size_t k = start; k < trimEnd; ++k)
            line += raw[k];

        if (line.StartsWith("Dialogue: "))
        {
            DialogueName = UnescapeField(line.Substr(10));
        }
        else if (line.StartsWith("EntryStateID: "))
        {
            EntryStateID = ParseU64(line.Substr(14));
        }
        else if (line.StartsWith("Author: "))
        {
            TEArray<TEString> parts = SplitPipe(line.Substr(8));
            if (parts.Size() >= 4)
            {
                DialogueAuthor a;
                a.AuthorID = ParseU64(parts[0]);
                a.DisplayName = UnescapeField(parts[1]);
                a.Tag = UnescapeField(parts[2]);
                a.ColorARGB = ParseU32(parts[3]);
                if (a.AuthorID >= m_NextAuthorID)
                    m_NextAuthorID = a.AuthorID + 1;
                Authors.Add(a);
            }
        }
        else if (line.StartsWith("State: "))
        {
            TEArray<TEString> parts = SplitPipe(line.Substr(7));
            if (parts.Size() >= 5)
            {
                DialogueState s;
                s.StateID = ParseU64(parts[0]);
                s.AuthorID = ParseU64(parts[1]);
                s.Text = UnescapeField(parts[2]);
                s.OnEnterTScript = UnescapeField(parts[3]);
                s.OnExitTScript = UnescapeField(parts[4]);
                if (s.StateID >= m_NextStateID)
                    m_NextStateID = s.StateID + 1;
                States.Add(s);
            }
        }
        else if (line.StartsWith("Branch: "))
        {
            TEArray<TEString> parts = SplitPipe(line.Substr(8));
            if (parts.Size() >= 7)
            {
                uint64_t ownerStateID = ParseU64(parts[0]);
                DialogueState *owner = FindState(ownerStateID);
                if (owner)
                {
                    DialogueBranch br;
                    br.BranchID = ParseU64(parts[1]);
                    br.Label = UnescapeField(parts[2]);
                    br.InputAction = UnescapeField(parts[3]);
                    br.TargetStateID = ParseU64(parts[4]);
                    br.ConditionTScript = UnescapeField(parts[5]);
                    br.OnSelectTScript = UnescapeField(parts[6]);
                    if (br.BranchID >= m_NextBranchID)
                        m_NextBranchID = br.BranchID + 1;
                    owner->Branches.Add(br);
                }
            }
        }

        if (end >= len)
            break;
        start = end + 1;
    }

    return true;
}

bool DialogueAsset::SaveToPath(const TEString &path) const
{
    return TEFileSystem::WriteAllText(path, SerializeToText());
}

bool DialogueAsset::LoadFromPath(const TEString &path)
{
    if (!TEFileSystem::Exists(path))
        return false;
    TEString content = TEFileSystem::ReadAllText(path);
    return DeserializeFromText(content);
}

bool DialogueAsset::Execute(uint64_t startStateID)
{
    if (States.Size() == 0)
        return false;

    m_StartStateID = startStateID != 0 ? startStateID : EntryStateID;
    if (m_StartStateID == 0)
        m_StartStateID = States[0].StateID;

    if (!FindState(m_StartStateID))
        return false;

    m_LifecycleState = EDialogueLifecycleState::Running;
    m_CurrentStateID = m_StartStateID;
    if (OnStateEntered)
        OnStateEntered(m_CurrentStateID);
    return true;
}

void DialogueAsset::Stop()
{
    if (m_LifecycleState == EDialogueLifecycleState::Idle || m_LifecycleState == EDialogueLifecycleState::Stopped)
        return;

    if (m_CurrentStateID != 0 && OnStateExited)
        OnStateExited(m_CurrentStateID);

    m_LifecycleState = EDialogueLifecycleState::Stopped;
    m_CurrentStateID = 0;
    if (OnStopped)
        OnStopped();
}

bool DialogueAsset::Restart()
{
    return Execute(m_StartStateID);
}

bool DialogueAsset::Advance()
{
    if (!IsRunning())
        return false;

    const DialogueState *state = FindState(m_CurrentStateID);
    if (!state)
        return false;

    if (state->Branches.Size() == 1)
        return SelectBranch(state->Branches[0].BranchID);

    if (state->Branches.Size() == 0)
    {
        if (OnStateExited)
            OnStateExited(m_CurrentStateID);
        m_CurrentStateID = 0;
        m_LifecycleState = EDialogueLifecycleState::Finished;
        if (OnFinished)
            OnFinished();
        return true;
    }

    return false;
}

bool DialogueAsset::SelectBranch(uint64_t branchID)
{
    if (!IsRunning())
        return false;

    const DialogueState *state = FindState(m_CurrentStateID);
    if (!state)
        return false;

    for (size_t i = 0; i < state->Branches.Size(); ++i)
    {
        const DialogueBranch &br = state->Branches[i];
        if (br.BranchID == branchID)
        {
            if (OnBranchSelected)
                OnBranchSelected(br.BranchID, br.Label);
            TransitionToState(br.TargetStateID);
            return true;
        }
    }
    return false;
}

bool DialogueAsset::HandleInput(const TEString &inputAction)
{
    if (!IsRunning() || inputAction.IsEmpty())
        return false;

    const DialogueState *state = FindState(m_CurrentStateID);
    if (!state)
        return false;

    for (size_t i = 0; i < state->Branches.Size(); ++i)
    {
        const DialogueBranch &br = state->Branches[i];
        if (br.InputAction == inputAction)
        {
            if (OnBranchSelected)
                OnBranchSelected(br.BranchID, br.Label);
            TransitionToState(br.TargetStateID);
            return true;
        }
    }
    return false;
}

uint64_t DialogueAsset::GetCurrentStateID() const { return m_CurrentStateID; }

EDialogueLifecycleState DialogueAsset::GetLifecycleState() const { return m_LifecycleState; }

bool DialogueAsset::IsRunning() const { return m_LifecycleState == EDialogueLifecycleState::Running; }

void DialogueAsset::SendAssetMessage(const TEString &message, const TEString &payload)
{
    if (OnAssetMessage)
        OnAssetMessage(message, payload);
}

void DialogueAsset::TransitionToState(uint64_t nextStateID)
{
    if (m_CurrentStateID != 0 && OnStateExited)
        OnStateExited(m_CurrentStateID);

    if (nextStateID == 0 || !FindState(nextStateID))
    {
        m_CurrentStateID = 0;
        m_LifecycleState = EDialogueLifecycleState::Finished;
        if (OnFinished)
            OnFinished();
        return;
    }

    m_CurrentStateID = nextStateID;
    if (OnStateEntered)
        OnStateEntered(m_CurrentStateID);
}

static AssetTypeDescriptor MakeDialogueAssetDescriptor()
{
    AssetTypeDescriptor desc;
    desc.TypeName = "Dialogue";
    desc.OwnerModule = "DialogueRunnerPlugin";
    desc.DataComponentID = ComponentTypeID::Get<AssetPayloadRef<DialogueAsset>>();
#if !defined(TE_DIST)
    desc.DefaultIconPath = "Resources/Editor/Icons/Assets/Gameplay/DialogueIcon.png";
    desc.DefaultHoverDescription =
        "Dialogue Asset: Lightweight multi-author FSM dialogue with branching, input mapping, and TScript hooks.";
#endif
    desc.LoadFn = [](AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = CreateRef<DialogueAsset>();
        if (!asset->LoadFromPath(path))
            return false;
        w.SetPayloadRef<DialogueAsset>(h, asset);
        return true;
    };
    desc.SaveFn = [](const AssetWorld &w, AssetHandle h, const TEString &path) -> bool
    {
        auto asset = w.GetPayloadRef<DialogueAsset>(h);
        return asset && asset->SaveToPath(path);
    };
    desc.CloneFn = [](AssetWorld &w, AssetHandle src, AssetHandle dst) -> bool
    {
        auto srcAsset = w.GetPayloadRef<DialogueAsset>(src);
        if (!srcAsset)
            return false;
        auto clone = CreateRef<DialogueAsset>();
        clone->DeserializeFromText(srcAsset->SerializeToText());
        w.SetPayloadRef<DialogueAsset>(dst, clone);
        return true;
    };
    desc.CreateDefaultFn = [](AssetWorld &w, AssetHandle h, const TEString &name) -> bool
    {
        auto asset = CreateRef<DialogueAsset>();
        asset->SetName(name.IsEmpty() ? "Untitled Dialogue" : name);
        w.SetPayloadRef<DialogueAsset>(h, asset);
        return true;
    };
    return desc;
}

TE_REGISTER_ASSET_TYPE(Dialogue, MakeDialogueAssetDescriptor())
