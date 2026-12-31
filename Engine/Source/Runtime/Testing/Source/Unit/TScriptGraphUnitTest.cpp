#include "PreRequisites.h"
#include "TestHarness.hpp"
#include "TestRegistry.hpp"
#include "Editor/Traits/DualViewTrait.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptGraphModel.hpp"
#include "TScriptInterpreter.hpp"
#include "TScriptLexer.hpp"
#include "TScriptNodePalette.hpp"
#include "TScriptParser.hpp"
#include "Widgets/UINodeGraph.hpp"

// ── Core Functional Tests ───────────────────────────────────────────────────

TE_TEST_CASE(TScriptGraph, SwitchCaseStackedAndDefaultExecution)
{
    TEString src = "int result = 0\n"
                   "on_ready()\n"
                   "{\n"
                   "    switch (mode)\n"
                   "    {\n"
                   "        case 1:\n"
                   "        case 2:\n"
                   "            result = 20\n"
                   "        case 3:\n"
                   "            result = 30\n"
                   "            break\n"
                   "        default:\n"
                   "            result = 99\n"
                   "    }\n"
                   "}\n";

    TScriptDiagnostic diag;
    auto prog = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(src, &diag, prog.get()));

    TScriptInterpreter interp;
    interp.LoadProgram(prog);
    interp.SetGlobal("mode", TScriptValue::Number(2));
    interp.DispatchReady();
    TE_CHECK_EQ(static_cast<int32>(interp.GetPropertyValue("result").numberVal), 20);

    interp.SetGlobal("mode", TScriptValue::Number(3));
    interp.DispatchReady();
    TE_CHECK_EQ(static_cast<int32>(interp.GetPropertyValue("result").numberVal), 30);

    interp.SetGlobal("mode", TScriptValue::Number(42));
    interp.DispatchReady();
    TE_CHECK_EQ(static_cast<int32>(interp.GetPropertyValue("result").numberVal), 99);
}

TE_TEST_CASE(TScriptGraph, ParallelBranchesAndDeterministicMerge)
{
    TEString src = "int a = 0\n"
                   "int b = 0\n"
                   "on_ready()\n"
                   "{\n"
                   "    parallel\n"
                   "    {\n"
                   "        branch { a = 11 }\n"
                   "        branch { b = 22 }\n"
                   "    }\n"
                   "}\n";

    TScriptDiagnostic diag;
    auto prog = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(src, &diag, prog.get()));

    TScriptInterpreter interp;
    interp.LoadProgram(prog);
    interp.DispatchReady();
    TE_CHECK(!interp.HasError());
    TE_CHECK_EQ(static_cast<int32>(interp.GetPropertyValue("a").numberVal), 11);
    TE_CHECK_EQ(static_cast<int32>(interp.GetPropertyValue("b").numberVal), 22);
}

TE_TEST_CASE(TScriptGraph, AstToGraphToTScriptRoundTrip)
{
    TEString src = "on_ready()\n"
                   "{\n"
                   "    var x = 5\n"
                   "    if (x > 2)\n"
                   "    {\n"
                   "        Log(\"big\")\n"
                   "    }\n"
                   "    else\n"
                   "    {\n"
                   "        Log(\"small\")\n"
                   "    }\n"
                   "    switch (x)\n"
                   "    {\n"
                   "        case 5:\n"
                   "            Log(\"five\")\n"
                   "        default:\n"
                   "            Log(\"other\")\n"
                   "    }\n"
                   "    parallel\n"
                   "    {\n"
                   "        branch { Log(\"p1\") }\n"
                   "        branch { Log(\"p2\") }\n"
                   "    }\n"
                   "}\n";

    TScriptDiagnostic diag;
    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, &diag, &prog));

    UINodeGraph graph;
    GraphLayoutData layout;
    GraphBuildReport buildReport = TScriptGraphModel::BuildFromProgram(prog, layout, graph);
    TE_CHECK(!graph.GetNodes().IsEmpty());
    TE_CHECK_EQ(buildReport.UnresolvedNodeCount, static_cast<size_t>(0));

    // Add a Note node and verify it persists in layout, NOT in emitted TScript
    auto note = GraphNode::MakeNote("Keep out of TScript");
    note->LayoutKey = "note:test_1";
    note->Position = TEVector2(120.0f, 320.0f);
    note->Size = TEVector2(280.0f, 110.0f);
    graph.AddNode(note);

    GraphLayoutData outLayout;
    TEString emitted;
    GraphBuildReport emitReport = TScriptGraphModel::EmitTScript(graph, outLayout, emitted);
    TE_CHECK(!emitReport.HadCycle);
    TE_CHECK(!emitted.Contains("Keep out of TScript"));
    TE_CHECK(emitted.Contains("if ("));
    TE_CHECK(emitted.Contains("switch ("));
    TE_CHECK(emitted.Contains("parallel"));
    TE_CHECK_EQ(outLayout.Notes.Num(), static_cast<size_t>(1));

    // Re-parse emitted TScript to prove validity
    TScriptDiagnostic reDiag;
    TScriptProgram reProg;
    TE_CHECK(TScriptParser::ValidateSource(emitted, &reDiag, &reProg));
}

TE_TEST_CASE(TScriptGraph, LayoutSectionRoundTripAndCorruptionFallback)
{
    GraphLayoutData layout;
    layout.NodePositions["event:on_ready"] = TEVector2(45.5f, 80.0f);
    GraphNoteLayout nl;
    nl.Key = "note:1";
    nl.Position = TEVector2(10.0f, 20.0f);
    nl.Size = TEVector2(300.0f, 140.0f);
    nl.Text = "Line1\nLine2";
    layout.Notes.Add(nl);

    TEString serialized = layout.Serialize();
    GraphLayoutData parsed = GraphLayoutData::Parse(serialized);
    const TEVector2 *pos = parsed.NodePositions.Find("event:on_ready");
    TE_CHECK(pos != nullptr);
    if (pos)
    {
        TE_CHECK(Abs(pos->x - 45.5f) < 0.2f);
        TE_CHECK(Abs(pos->y - 80.0f) < 0.2f);
    }
    TE_CHECK_EQ(parsed.Notes.Num(), static_cast<size_t>(1));
    if (parsed.Notes.Num() == 1)
    {
        TE_CHECK(parsed.Notes[0].Text.Contains("Line1"));
        TE_CHECK(parsed.Notes[0].Text.Contains("Line2"));
    }

    // Corrupted / truncated layout should never crash or poison valid entries
    TEString corrupt = "GARBAGE LINE\n"
                       "Node: broken_only_one_arg\n"
                       "Node: bad_float abc def\n"
                       "Note: short 1 2\n"
                       "Node: good_key 100 200\n";
    GraphLayoutData recovered = GraphLayoutData::Parse(corrupt);
    TE_CHECK(recovered.NodePositions.Find("bad_float") == nullptr);
    TE_CHECK(recovered.NodePositions.Find("good_key") != nullptr);
    TE_CHECK_EQ(recovered.Notes.Num(), static_cast<size_t>(0));
}

TE_TEST_CASE(TScriptGraph, DynamicPaletteDiscoversReflectionHooksAndVariables)
{
    TEReflectionRegistry::Get().RegisterFunction("GraphTestAPI.Boost",
                                                 [](void *, TESpan<const TScriptValue>) -> TScriptValue
                                                 { return TScriptValue::Number(1); });

    TEArray<DualViewVariable> vars;
    DualViewVariable v;
    v.Name = "HeroSpeed";
    v.TypeName = "float";
    vars.Add(v);

    auto palette = TScriptNodePalette::BuildPalette(vars, nullptr, "");
    bool foundGetVar = false;
    bool foundSetVar = false;
    bool foundReflectedFn = false;
    bool foundDynamicHook = false;
    bool foundParallel = false;
    bool foundSwitch = false;
    for (const auto &e : palette)
    {
        if (e.FactoryKey == "var:get:HeroSpeed")
            foundGetVar = true;
        if (e.FactoryKey == "var:set:HeroSpeed")
            foundSetVar = true;
        if (e.FactoryKey == "call:GraphTestAPI.Boost")
            foundReflectedFn = true;
        if (e.Role == EGraphNodeRole::Event)
            foundDynamicHook = true;
        if (e.FactoryKey == "flow:parallel")
            foundParallel = true;
        if (e.FactoryKey == "flow:switch")
            foundSwitch = true;
    }
    TE_CHECK(foundGetVar);
    TE_CHECK(foundSetVar);
    TE_CHECK(foundReflectedFn);
    TE_CHECK(foundDynamicHook);
    TE_CHECK(foundParallel);
    TE_CHECK(foundSwitch);
}

// ── Unique Error & Edge-Case Tests ──────────────────────────────────────────

TE_TEST_CASE(TScriptGraph, SwitchAndBreakErrorDiagnostics)
{
    // 1. break outside loop/switch
    TScriptDiagnostic d1;
    TE_CHECK(!TScriptParser::ValidateSource("on_ready() { break }", &d1));
    TE_CHECK(!d1.message.IsEmpty());

    // 2. duplicate case literal
    TEString dupCase = "on_ready() { switch (x) { case 1: Log(\"a\") case 1: Log(\"b\") } }";
    TScriptDiagnostic d2;
    TE_CHECK(!TScriptParser::ValidateSource(dupCase, &d2));

    // 3. multiple default labels
    TEString multiDef = "on_ready() { switch (x) { default: Log(\"a\") default: Log(\"b\") } }";
    TScriptDiagnostic d3;
    TE_CHECK(!TScriptParser::ValidateSource(multiDef, &d3));

    // 4. missing colon after case
    TEString missingColon = "on_ready() { switch (x) { case 1 Log(\"a\") } }";
    TScriptDiagnostic d4;
    TE_CHECK(!TScriptParser::ValidateSource(missingColon, &d4));

    // 5. empty switch is valid no-op
    TScriptDiagnostic d5;
    TE_CHECK(TScriptParser::ValidateSource("on_ready() { switch (1) {} }", &d5));
}

TE_TEST_CASE(TScriptGraph, ParallelEdgeCasesConflictsAndNestedSafety)
{
    // 1. Empty parallel block is a safe no-op
    TScriptDiagnostic d1;
    auto p1 = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource("on_ready() { parallel {} }", &d1, p1.get()));
    TScriptInterpreter i1;
    i1.LoadProgram(p1);
    i1.DispatchReady();
    TE_CHECK(!i1.HasError());

    // 2. Conflicting writes across two branches emit warning and merge deterministically (last declared wins)
    TEString conflictSrc = "int sharedVal = 0\n"
                           "on_ready()\n"
                           "{\n"
                           "    parallel\n"
                           "    {\n"
                           "        branch { sharedVal = 10 }\n"
                           "        branch { sharedVal = 20 }\n"
                           "    }\n"
                           "}\n";
    TScriptDiagnostic d2;
    auto p2 = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(conflictSrc, &d2, p2.get()));
    TScriptInterpreter i2;
    i2.LoadProgram(p2);
    i2.DispatchReady();
    TE_CHECK(!i2.GetRuntimeWarnings().IsEmpty());
    TE_CHECK_EQ(static_cast<int32>(i2.GetPropertyValue("sharedVal").numberVal), 20);

    // 3. Nested parallel inside parallel executes without deadlock
    TEString nestedSrc = "int n = 0\n"
                         "on_ready()\n"
                         "{\n"
                         "    parallel\n"
                         "    {\n"
                         "        branch\n"
                         "        {\n"
                         "            parallel\n"
                         "            {\n"
                         "                branch { n = 7 }\n"
                         "                branch { var tmp = 3 }\n"
                         "            }\n"
                         "        }\n"
                         "        branch { var other = 9 }\n"
                         "    }\n"
                         "}\n";
    TScriptDiagnostic d3;
    auto p3 = CreateRef<TScriptProgram>();
    TE_CHECK(TScriptParser::ValidateSource(nestedSrc, &d3, p3.get()));
    TScriptInterpreter i3;
    i3.LoadProgram(p3);
    i3.DispatchReady();
    TE_CHECK(!i3.HasError());
    TE_CHECK_EQ(static_cast<int32>(i3.GetPropertyValue("n").numberVal), 7);
}

TE_TEST_CASE(TScriptGraph, WiringValidationCycleGuardDanglingAndOrphans)
{
    UINodeGraph graph;

    auto evt = CreateRef<GraphNode>();
    evt->Title = "on_ready";
    evt->SymbolName = "on_ready";
    evt->Role = EGraphNodeRole::Event;
    evt->LayoutKey = "event:on_ready";
    GraphPin evtExec = graph.AddPin(*evt, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Output);
    uint64 evtId = graph.AddNode(evt);

    auto a = CreateRef<GraphNode>();
    a->Title = "Log";
    a->SymbolName = "Log";
    a->Role = EGraphNodeRole::Call;
    a->LayoutKey = "call:Log:a";
    GraphPin aExecIn = graph.AddPin(*a, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
    GraphPin aExecOut = graph.AddPin(*a, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
    GraphPin aDataIn = graph.AddPin(*a, "message", "string", ENodePinKind::Data, ENodePinDir::Input, "\"hi\"", true);
    uint64 aId = graph.AddNode(a);

    auto b = CreateRef<GraphNode>();
    b->Title = "Log";
    b->SymbolName = "Log";
    b->Role = EGraphNodeRole::Call;
    b->LayoutKey = "call:Log:b";
    GraphPin bExecIn = graph.AddPin(*b, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
    GraphPin bExecOut = graph.AddPin(*b, "Then", "exec", ENodePinKind::Exec, ENodePinDir::Output);
    uint64 bId = graph.AddNode(b);

    // Orphan disconnected node
    auto orphan = CreateRef<GraphNode>();
    orphan->Title = "OrphanCall";
    orphan->SymbolName = "Log";
    orphan->Role = EGraphNodeRole::Call;
    orphan->LayoutKey = "call:orphan";
    graph.AddPin(*orphan, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
    uint64 orphanId = graph.AddNode(orphan);

    // Reject self-link
    TEString reason;
    TE_CHECK(!graph.AddLink(aId, aExecOut.Id, aId, aExecIn.Id, &reason));

    // Reject Exec -> Data mismatch
    TE_CHECK(!graph.AddLink(evtId, evtExec.Id, aId, aDataIn.Id, &reason));

    // Reject Input -> Input
    TE_CHECK(!graph.AddLink(aId, aExecIn.Id, bId, bExecIn.Id, &reason));

    // Create intentional Exec cycle: evt -> a -> b -> a
    TE_CHECK(graph.AddLink(evtId, evtExec.Id, aId, aExecIn.Id));
    TE_CHECK(graph.AddLink(aId, aExecOut.Id, bId, bExecIn.Id));
    TE_CHECK(graph.AddLink(bId, bExecOut.Id, aId, aExecIn.Id));
    TE_CHECK(graph.HasExecCycleFrom(evtId));

    GraphLayoutData outLayout;
    TEString emitted;
    GraphBuildReport emitReport = TScriptGraphModel::EmitTScript(graph, outLayout, emitted);
    TE_CHECK(emitReport.HadCycle);
    TE_CHECK_EQ(emitReport.OrphanNodeCount, static_cast<size_t>(1));

    // Removing orphan prunes cleanly
    TE_CHECK(graph.RemoveNode(orphanId));
    TE_CHECK_EQ(graph.PruneDanglingLinks(), static_cast<size_t>(0));
}

TE_TEST_CASE(TScriptGraph, UnresolvedFunctionPreservedAndEmptyScriptSafe)
{
    // 1. Empty script builds cleanly
    TScriptProgram emptyProg;
    UINodeGraph emptyGraph;
    GraphLayoutData emptyLayout;
    GraphBuildReport r0 = TScriptGraphModel::BuildFromProgram(emptyProg, emptyLayout, emptyGraph);
    TE_CHECK(emptyGraph.GetNodes().IsEmpty());
    TE_CHECK_EQ(r0.UnresolvedNodeCount, static_cast<size_t>(0));

    // 2. Removed/renamed TEFunction renders unresolved warning node & survives round-trip
    TEString src = "on_ready()\n"
                   "{\n"
                   "    TotallyRemovedFunction(123)\n"
                   "}\n";
    TScriptDiagnostic diag;
    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, &diag, &prog));

    UINodeGraph graph;
    GraphBuildReport buildReport = TScriptGraphModel::BuildFromProgram(prog, emptyLayout, graph);
    TE_CHECK_EQ(buildReport.UnresolvedNodeCount, static_cast<size_t>(1));

    GraphLayoutData outLayout;
    TEString emitted;
    TScriptGraphModel::EmitTScript(graph, outLayout, emitted);
    TE_CHECK(emitted.Contains("TotallyRemovedFunction(123)"));
}

TE_TEST_CASE(TScriptGraph, AutoLayoutZeroOverlapAndInlineDefaultRoundTrip)
{
    // Reproduces the exact on_update + (MatchDuration > 0) + Branch + Set MatchDuration graph
    TEString src = "on_update(float dt)\n"
                   "{\n"
                   "    if (MatchDuration > 0)\n"
                   "    {\n"
                   "        MatchDuration = MatchDuration - dt\n"
                   "    }\n"
                   "}\n";
    TScriptDiagnostic diag;
    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, &diag, &prog));

    UINodeGraph graph;
    GraphLayoutData layout;
    TScriptGraphModel::BuildFromProgram(prog, layout, graph);
    graph.AutoLayout();

    // Verify no two non-note nodes overlap in world-space bounding boxes
    const auto &nodes = graph.GetNodes();
    TE_CHECK(nodes.Num() >= 3);
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        if (!nodes[i] || nodes[i]->IsCommentNote())
            continue;
        TEVector2 aMin = nodes[i]->Position;
        TEVector2 aSz = nodes[i]->MeasureSize(1.0f);
        TEVector2 aMax(aMin.x + aSz.x, aMin.y + aSz.y);

        for (size_t j = i + 1; j < nodes.Num(); ++j)
        {
            if (!nodes[j] || nodes[j]->IsCommentNote())
                continue;
            TEVector2 bMin = nodes[j]->Position;
            TEVector2 bSz = nodes[j]->MeasureSize(1.0f);
            TEVector2 bMax(bMin.x + bSz.x, bMin.y + bSz.y);

            bool overlaps = !(aMax.x <= bMin.x || aMin.x >= bMax.x || aMax.y <= bMin.y || aMin.y >= bMax.y);
            TE_CHECK(!overlaps);
        }
    }
}

TE_TEST_CASE(TScriptGraph, DataFlowVariableParamOperatorAndIdiomaticRoundTrip)
{
    TEString src = "on_ready() {\n"
                   "    Score = 0;\n"
                   "}\n\n"
                   "on_update(dt) {\n"
                   "    if (MatchDuration > 0.0) {\n"
                   "        MatchDuration = MatchDuration - dt;\n"
                   "    }\n"
                   "}\n";
    TScriptDiagnostic diag;
    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, &diag, &prog));

    TEMap<TEString, TEString> varTypes;
    varTypes["MatchDuration"] = "float";
    varTypes["Score"] = "int";

    UINodeGraph graph;
    GraphLayoutData emptyLayout;
    TScriptGraphModel::BuildFromProgram(prog, emptyLayout, graph, src, &varTypes);

    bool foundGetMatchDur = false;
    bool foundBoolComparator = false;
    bool foundSubWiredToSet = false;
    bool foundDtWiredFromEvent = false;
    uint64 onUpdateId = 0;

    const auto &nodes = graph.GetNodes();
    for (size_t i = 0; i < nodes.Num(); ++i)
    {
        if (!nodes[i])
            continue;
        if (nodes[i]->Role == EGraphNodeRole::Event && nodes[i]->SymbolName == "on_update")
            onUpdateId = nodes[i]->Id;
        if (nodes[i]->Role == EGraphNodeRole::GetProperty && nodes[i]->SymbolName == "MatchDuration")
            foundGetMatchDur = true;
        if (nodes[i]->Kind == EGraphNodeKind::Operator && nodes[i]->SymbolName == ">")
        {
            const GraphPin *res = nodes[i]->FindPinByName("Result", ENodePinDir::Output);
            if (res && res->TypeName == "bool")
                foundBoolComparator = true;
        }
        if (nodes[i]->Role == EGraphNodeRole::SetProperty && nodes[i]->SymbolName == "MatchDuration")
        {
            const GraphPin *valPin = nodes[i]->FindPinByName("MatchDuration", ENodePinDir::Input);
            if (valPin)
            {
                const GraphLink *inL = graph.GetIncomingLink(nodes[i]->Id, valPin->Id);
                if (inL)
                {
                    const GraphNode *srcN = graph.FindNode(inL->FromNodeId);
                    if (srcN && srcN->Kind == EGraphNodeKind::Operator && srcN->SymbolName == "-")
                        foundSubWiredToSet = true;
                }
            }
        }
    }

    const auto &links = graph.GetLinks();
    for (size_t i = 0; i < links.Num(); ++i)
    {
        if (!links[i].IsExec && links[i].FromNodeId == onUpdateId)
            foundDtWiredFromEvent = true;
    }

    TE_CHECK(foundGetMatchDur);
    TE_CHECK(foundBoolComparator);
    TE_CHECK(foundSubWiredToSet);
    TE_CHECK(foundDtWiredFromEvent);

    // Emit idiomatic K&R TScript without outer parens around top-level binary expressions
    GraphLayoutData outLayout;
    TEString emitted;
    GraphBuildReport emitRep = TScriptGraphModel::EmitTScript(graph, outLayout, emitted);
    TE_CHECK(!emitRep.HadCycle);
    TE_CHECK(emitted.Contains("if (MatchDuration > 0) {"));
    TE_CHECK(emitted.Contains("MatchDuration = MatchDuration - dt;"));

    TScriptDiagnostic reDiag;
    TScriptProgram reProg;
    TE_CHECK(TScriptParser::ValidateSource(emitted, &reDiag, &reProg));
}

TE_TEST_CASE(TScriptGraph, TypeMismatchLiveCycleDuplicateEventAndBreakGuards)
{
    UINodeGraph graph;

    auto evt = CreateRef<GraphNode>();
    evt->Title = "on_ready";
    evt->SymbolName = "on_ready";
    evt->Role = EGraphNodeRole::Event;
    evt->LayoutKey = "event:on_ready";
    GraphPin evtExec = graph.AddPin(*evt, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Output);
    uint64 evtId = graph.AddNode(evt);

    // Duplicate Event guard
    TE_CHECK(graph.HasEventNode("on_ready"));
    TE_CHECK(!graph.HasEventNode("on_destroy"));

    // Type mismatch guard: string -> bool rejected, int -> float allowed
    auto strSrc = CreateRef<GraphNode>();
    strSrc->Role = EGraphNodeRole::GetProperty;
    strSrc->SymbolName = "Name";
    GraphPin pStrOut = graph.AddPin(*strSrc, "Name", "string", ENodePinKind::Data, ENodePinDir::Output);
    uint64 strSrcId = graph.AddNode(strSrc);

    auto intSrc = CreateRef<GraphNode>();
    intSrc->Role = EGraphNodeRole::GetProperty;
    intSrc->SymbolName = "Count";
    GraphPin pIntOut = graph.AddPin(*intSrc, "Count", "int", ENodePinKind::Data, ENodePinDir::Output);
    uint64 intSrcId = graph.AddNode(intSrc);

    auto dst = CreateRef<GraphNode>();
    dst->Role = EGraphNodeRole::Call;
    dst->SymbolName = "Test";
    GraphPin pBoolIn = graph.AddPin(*dst, "Flag", "bool", ENodePinKind::Data, ENodePinDir::Input);
    GraphPin pFloatIn = graph.AddPin(*dst, "Speed", "float", ENodePinKind::Data, ENodePinDir::Input);
    uint64 dstId = graph.AddNode(dst);

    TEString reason;
    TE_CHECK(!graph.CanConnectPins(strSrcId, pStrOut.Id, dstId, pBoolIn.Id, &reason));
    TE_CHECK(reason.Contains("Type mismatch"));
    TE_CHECK(graph.CanConnectPins(intSrcId, pIntOut.Id, dstId, pFloatIn.Id, &reason));

    // Break outside loop/switch warning + live cycle detector
    auto brk = GraphNode::MakeFlowControl(EFlowControlKind::Break);
    brk->LayoutKey = "break:bad";
    GraphPin brkIn = graph.AddPin(*brk, "Exec", "exec", ENodePinKind::Exec, ENodePinDir::Input);
    uint64 brkId = graph.AddNode(brk);
    TE_CHECK(graph.AddLink(evtId, evtExec.Id, brkId, brkIn.Id));
    TE_CHECK(graph.WouldCreateExecCycle(brkId, evtId));

    GraphLayoutData outLayout;
    TEString emitted;
    GraphBuildReport rep = TScriptGraphModel::EmitTScript(graph, outLayout, emitted);
    bool foundBreakWarn = false;
    for (size_t i = 0; i < rep.Warnings.Num(); ++i)
        if (rep.Warnings[i].Contains("Break"))
            foundBreakWarn = true;
    TE_CHECK(foundBreakWarn);
}

TE_TEST_CASE(TScriptGraph, TScriptPalette_NestedCategoryAndExecSpecPins)
{
    auto &reg = TEReflectionRegistry::Get();

    TEFunctionDesc pubFn;
    pubFn.Name = "PaletteTest.DoWave";
    pubFn.DisplayName = "Do Wave";
    pubFn.Category = "Combat|Waves|Boss";
    pubFn.ExecFlags = TEFuncExec_MultiOut | TEFuncExec_Async;
    pubFn.Modifiers = TEMemberModifiers::Public(true);
    pubFn.SetTooltip("Spawns boss wave asynchronously");
    pubFn.SyncFlagsFromSpec();
    reg.RegisterFunctionDesc(pubFn);

    TEArray<DualViewVariable> vars;
    auto palette = TScriptNodePalette::BuildPalette(vars, nullptr, "");

    bool foundPub = false;
    for (size_t i = 0; i < palette.Num(); ++i)
    {
        if (palette[i].FactoryKey == "call:PaletteTest.DoWave")
        {
            foundPub = true;
            TE_CHECK_EQ(palette[i].Category, "Reflected / Combat / Waves / Boss");
            TE_CHECK(palette[i].Description.Contains("Spawns boss wave asynchronously"));
            TE_CHECK(palette[i].Description.Contains("[Async]"));
            TE_CHECK(palette[i].Description.Contains("[MultiOut]"));
        }
    }

    TE_CHECK(foundPub);

    reg.UnregisterFunction("PaletteTest.DoWave");
}

TE_TEST_CASE(TScriptGraph, SingleCanvasFunctions_PureVsExecAndLocalVarsRoundTrip)
{
    TEString src = "#[Pure]\n"
                   "float ComputeBonus(float baseVal) {\n"
                   "    var scale = 2.0;\n"
                   "    return baseVal * scale;\n"
                   "}\n"
                   "float DoWave() {\n"
                   "    parallel {\n"
                   "        branch { Log(\"a\"); }\n"
                   "        branch { Log(\"b\"); }\n"
                   "    }\n"
                   "    return 1.0;\n"
                   "}\n"
                   "on_ready() {\n"
                   "    DoWave();\n"
                   "}\n";

    TScriptDiagnostic diag;
    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, &diag, &prog));

    UINodeGraph graph;
    GraphLayoutData layout;
    TScriptGraphModel::BuildFromProgram(prog, layout, graph);

    GraphNode *pureFn = graph.FindFunctionEntry("ComputeBonus");
    TE_CHECK(pureFn != nullptr);
    if (pureFn)
    {
        TE_CHECK(pureFn->IsPureFunction);
        TE_CHECK(!pureFn->IsLatent);
        TE_CHECK(pureFn->FindPinByName("Exec", ENodePinDir::Output) == nullptr);
        TE_CHECK_EQ(pureFn->LocalVariables.Num(), static_cast<size_t>(1));
        TE_CHECK_EQ(pureFn->LocalVariables[0].Name, "scale");
        TE_CHECK_EQ(pureFn->ReturnType, "float");
    }

    GraphNode *latentFn = graph.FindFunctionEntry("DoWave");
    TE_CHECK(latentFn != nullptr);
    if (latentFn)
    {
        TE_CHECK(!latentFn->IsPureFunction);
        TE_CHECK(latentFn->IsLatent);
        TE_CHECK(latentFn->FindPinByName("Exec", ENodePinDir::Output) != nullptr);
    }

    // Verify call-site node inherits transitive IsLatent badge
    bool foundLatentCall = false;
    for (size_t i = 0; i < graph.GetNodes().Num(); ++i)
    {
        const auto &n = graph.GetNodes()[i];
        if (n && n->Role == EGraphNodeRole::Call && n->SymbolName == "DoWave")
            foundLatentCall = n->IsLatent;
    }
    TE_CHECK(foundLatentCall);

    // Scoped local variables appear in palette only when passed
    TEArray<DualViewVariable> vars;
    auto palNoLocals = TScriptNodePalette::BuildPalette(vars, &prog, "");
    bool foundLocalWithout = false;
    for (size_t i = 0; i < palNoLocals.Num(); ++i)
        if (palNoLocals[i].FactoryKey == "local:get:scale")
            foundLocalWithout = true;
    TE_CHECK(!foundLocalWithout);

    if (pureFn)
    {
        auto palWithLocals = TScriptNodePalette::BuildPalette(vars, &prog, "", &pureFn->LocalVariables);
        bool foundLocalWith = false;
        for (size_t i = 0; i < palWithLocals.Num(); ++i)
            if (palWithLocals[i].FactoryKey == "local:get:scale")
                foundLocalWith = true;
        TE_CHECK(foundLocalWith);
    }

    // Round-trip EmitTScript preserves #[Pure], return type, and leading local var
    TEString emitted;
    GraphLayoutData outLayout;
    TScriptGraphModel::EmitTScript(graph, outLayout, emitted);
    TE_CHECK(emitted.Contains("#[Pure]"));
    TE_CHECK(emitted.Contains("float ComputeBonus("));
    TE_CHECK(emitted.Contains("var scale = 2"));
    TE_CHECK(emitted.Contains("float DoWave("));
}

TE_TEST_CASE(TScriptGraph, AutoLayout_DataSubRowBelowExecAndCompactNote)
{
    TEString src = "on_update(float dt) {\n"
                   "    if (MatchDuration > 0.0) {\n"
                   "        MatchDuration = MatchDuration - dt;\n"
                   "    }\n"
                   "}\n";
    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, nullptr, &prog));

    UINodeGraph graph;
    GraphLayoutData layout;
    TScriptGraphModel::BuildFromProgram(prog, layout, graph);
    graph.AutoLayout();

    float branchBottom = 0.0f;
    float opTop = 1e9f;
    for (size_t i = 0; i < graph.GetNodes().Num(); ++i)
    {
        const auto &n = graph.GetNodes()[i];
        if (!n)
            continue;
        if (n->Kind == EGraphNodeKind::FlowControl && n->FlowKind == EFlowControlKind::Branch)
            branchBottom = n->Position.y + n->MeasureSize(1.0f).y;
        if (n->Kind == EGraphNodeKind::Operator && n->Operator == ">")
            if (n->Position.y < opTop)
                opTop = n->Position.y;
    }
    TE_CHECK(opTop >= branchBottom);

    auto note = GraphNode::MakeNote("Short banner");
    note->Size = TEVector2(260.0f, 40.0f);
    TE_CHECK_EQ(note->MeasureSize(1.0f).y, 40.0f);
}

TE_TEST_CASE(TScriptGraph, TransitiveLatentAndFunctionSignatureSync)
{
    TEString src = "void LeafAsync() {\n"
                   "    wait(0.5);\n"
                   "}\n"
                   "float OuterCallsAsync() {\n"
                   "    LeafAsync();\n"
                   "    return 42.0;\n"
                   "}\n";
    TScriptProgram prog;
    TE_CHECK(TScriptParser::ValidateSource(src, nullptr, &prog));

    UINodeGraph graph;
    GraphLayoutData layout;
    TScriptGraphModel::BuildFromProgram(prog, layout, graph);

    GraphNode *outer = graph.FindFunctionEntry("OuterCallsAsync");
    TE_CHECK(outer != nullptr);
    if (outer)
    {
        TE_CHECK(outer->IsLatent);
        // SyncFunctionSignature propagates added return output to FunctionReturn & call-sites
        outer->FunctionReturns.Add(GraphLocalVar{"ExtraOut", "int", "0"});
        graph.AddPin(*outer, "speed", "float", ENodePinKind::Data, ENodePinDir::Output);
        graph.SyncFunctionSignature(outer->Id);

        for (size_t i = 0; i < graph.GetNodes().Num(); ++i)
        {
            const auto &n = graph.GetNodes()[i];
            if (n && n->Role == EGraphNodeRole::FunctionReturn && graph.FindOwningFunctionNodeId(n->Id) == outer->Id)
                TE_CHECK(n->FindPinByName("ExtraOut", ENodePinDir::Input) != nullptr);
        }
    }
}
