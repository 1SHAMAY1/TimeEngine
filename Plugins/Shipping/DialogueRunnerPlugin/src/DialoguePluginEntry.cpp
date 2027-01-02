#include "Core/DialogueAsset.hpp"
#include "Core/DialogueFSMRunner.hpp"
#include "Log.h"
#include "Plugin/IPlugin.hpp"
#include "Scripting/DialogueUtils.hpp"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"

class DialogueRunnerPlugin : public IPlugin
{
public:
    void OnLoad() override { TE_CORE_INFO("[DialogueRunnerPlugin] Lightweight FSM Dialogue Plugin Loaded."); }

    void OnUnload() override
    {
        DialogueUtils::ClearRegistry();
        TE_CORE_INFO("[DialogueRunnerPlugin] Dialogue Plugin Unloaded.");
    }

    TEString GetName() const override { return "DialogueRunnerPlugin"; }
    TEString GetVersion() const override { return "1.0.0"; }
    TEString GetAuthor() const override { return "TimeEngine Team"; }
    TEString GetDescription() const override
    {
        return "Lightweight multi-author FSM dialogue plugin with branching, input mapping, TScript hooks, and "
               "reflection-driven AssetEditor.";
    }

    void RegisterTests() override
    {
        TestRegistry::RegisterTest("DialogueRunner", "DialogueAsset_RoundTrip", false,
                                   [](TestContext &ctx)
                                   {
                                       TERef<DialogueAsset> src = CreateRef<DialogueAsset>();
                                       src->DialogueName = "GatekeeperIntro";
                                       DialogueAuthor &a1 = src->AddAuthor("Guard", "NPC");
                                       DialogueAuthor &a2 = src->AddAuthor("Hero", "Player");

                                       DialogueState &s1 = src->AddState(a1.AuthorID, "Halt! Who goes there?");
                                       DialogueState &s2 = src->AddState(a2.AuthorID, "A weary traveler.");

                                       DialogueBranch b1;
                                       b1.BranchID = 1;
                                       b1.Label = "Answer honestly";
                                       b1.InputAction = "Confirm";
                                       b1.TargetStateID = s2.StateID;
                                       s1.Branches.Add(b1);

                                       TEString serialized = src->SerializeToText();
                                       TERef<DialogueAsset> dst = CreateRef<DialogueAsset>();
                                       TE_CHECK(dst->DeserializeFromText(serialized));
                                       TE_CHECK_EQ(dst->Authors.Size(), 2u);
                                       TE_CHECK_EQ(dst->States.Size(), 2u);
                                       TE_CHECK_EQ(dst->States[0].Branches.Size(), 1u);
                                       TE_CHECK_EQ(dst->EntryStateID, s1.StateID);
                                   });

        TestRegistry::RegisterTest("DialogueRunner", "DialogueAsset_LifecycleAndInput", false,
                                   [](TestContext &ctx)
                                   {
                                       TERef<DialogueAsset> asset = CreateRef<DialogueAsset>();
                                       DialogueAuthor &a = asset->AddAuthor("Guide", "NPC");
                                       DialogueState &s1 = asset->AddState(a.AuthorID, "First line");
                                       DialogueState &s2 = asset->AddState(a.AuthorID, "Second line");

                                       DialogueBranch b;
                                       b.BranchID = 1;
                                       b.Label = "Next";
                                       b.InputAction = "Confirm";
                                       b.TargetStateID = s2.StateID;
                                       s1.Branches.Add(b);

                                       TE_CHECK(asset->Execute());
                                       TE_CHECK(asset->IsRunning());
                                       TE_CHECK_EQ(asset->GetCurrentStateID(), s1.StateID);

                                       TE_CHECK(asset->HandleInput("Confirm"));
                                       TE_CHECK_EQ(asset->GetCurrentStateID(), s2.StateID);

                                       asset->Stop();
                                       TE_CHECK(!asset->IsRunning());
                                       TE_CHECK_EQ(asset->GetLifecycleState(), EDialogueLifecycleState::Stopped);

                                       TE_CHECK(asset->Restart());
                                       TE_CHECK_EQ(asset->GetCurrentStateID(), s1.StateID);
                                   });

        TestRegistry::RegisterTest("DialogueRunner", "DialogueUtils_CrossComms", false,
                                   [](TestContext &ctx)
                                   {
                                       DialogueUtils::ClearRegistry();
                                       DialogueFSMRunner runnerA;
                                       DialogueFSMRunner runnerB;
                                       TEString receivedMsg;
                                       runnerB.OnAssetMessage = [&](const TEString &msg, const TEString &)
                                       { receivedMsg = msg; };

                                       DialogueUtils::RegisterActiveDialogue("A", &runnerA);
                                       DialogueUtils::RegisterActiveDialogue("B", &runnerB);

                                       TE_CHECK(DialogueUtils::SendDialogueMessage("B", "Ping"));
                                       TE_CHECK_EQ(receivedMsg, TEString("Ping"));

                                       DialogueUtils::ClearRegistry();
                                   });
    }

    void DrawThumbnail(TimeGUIDrawList &dl, const TEVector2 &min, const TEVector2 &max) const override
    {
        float w = max.x - min.x;
        float h = max.y - min.y;
        dl.AddRectFilled(min, max, TEColor::FromRGBA8(40, 30, 24, 255), 6.0f);
        dl.AddRect(min, max, TEColor::FromRGBA8(255, 160, 84, 255), 6.0f, 1.5f);
        dl.AddRectFilled(TEVector2(min.x + w * 0.2f, min.y + h * 0.25f), TEVector2(max.x - w * 0.2f, max.y - h * 0.35f),
                         TEColor::FromRGBA8(92, 63, 43, 255), 4.0f);
    }
};

TE_DEFINE_PLUGIN(DialogueRunnerPlugin);
