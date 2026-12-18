#include "../Baking/SoundBaker.hpp"
#include "../Editor/SoundAssetEditor.hpp"
#include "../Graph/Nodes/DSPNodes.hpp"
#include "../Graph/SoundNodeRegistry.hpp"
#include "AssetEditorRegistry.hpp"
#include "EngineTypes/TEString.hpp"

#if defined(TE_HAS_PLUGIN_MCPPLUGIN) || defined(TE_PLUGIN_MCPPLUGIN) || 1
#include "MCPToolRegistry.hpp"

// 1. sound_create_graph
TE_REGISTER_MCP_TOOL(sound_create_graph,
                     "Create a new procedural DSP sound graph in the active Audio Studio workspace.",
                     "{\"type\":\"object\",\"properties\":{}}",
                     [](const TEString &paramsJson) -> TEString
                     {
                         auto editor = DynamicCastRef<SoundAssetEditor>(
                             AssetEditorRegistry::GetEditor("SoundSynth"));
                         if (!editor)
                         {
                             return "\"Error: SoundGraph editor is not registered\"";
                         }

                         auto newGraph = CreateRef<SoundGraph>();
                         editor->SetActiveGraph(newGraph);

                         return "\"Success: New procedural sound graph created\"";
                     });

// 2. sound_add_node
TE_REGISTER_MCP_TOOL(sound_add_node,
                     "Add a DSP node (Oscillator, ADSR Envelope, Filter, Delay, Reverb, Gain, Mixer, BPM Clock, Audio "
                     "Output) to the active sound graph.",
                     "{\"type\":\"object\",\"properties\":{\"type\":{\"type\":\"string\"},\"x\":{\"type\":\"number\"},"
                     "\"y\":{\"type\":\"number\"}},\"required\":[\"type\"]}",
                     [](const TEString &paramsJson) -> TEString
                     {
                         auto editor = DynamicCastRef<SoundAssetEditor>(
                             AssetEditorRegistry::GetEditor("SoundSynth"));
                         if (!editor)
                             return "\"Error: SoundGraph editor is not active\"";

                         auto graph = editor->GetActiveGraph();
                         if (!graph)
                             return "\"Error: No active sound graph\"";

                         // Parse node type
                         TEString jsonStr = paramsJson;
                         TEString typeName = "Oscillator";
                         int typeKey = jsonStr.Find("\"type\"");
                         if (typeKey != -1)
                         {
                             int valStart = jsonStr.Find(":", typeKey);
                             if (valStart != -1)
                             {
                                 int q1 = jsonStr.Find("\"", valStart);
                                 if (q1 != -1)
                                 {
                                     int q2 = jsonStr.Find("\"", q1 + 1);
                                     if (q2 != -1)
                                         typeName = jsonStr.Substr(static_cast<size_t>(q1 + 1), static_cast<size_t>(q2 - q1 - 1));
                                 }
                             }
                         }

                         auto node = SoundNodeRegistry::CreateNode(typeName);
                         if (!node)
                         {
                             return "\"Error: Unknown sound node type '" + typeName + "'\"";
                         }

                         uint64_t nodeId = graph->AddNode(node);
                         return "\"Success: Added node '" + typeName + "' with ID: " + TEString::FromInt(static_cast<int>(nodeId)) +
                                "\"";
                     });

// 3. sound_bake_wav
TE_REGISTER_MCP_TOOL(sound_bake_wav,
                     "Rasterize and bake the active procedural sound graph to a WAV audio file on disk.",
                     "{\"type\":\"object\",\"properties\":{\"path\":{\"type\":\"string\"},\"duration\":{\"type\":"
                     "\"number\"}},\"required\":[\"path\"]}",
                     [](const TEString &paramsJson) -> TEString
                     {
                         auto editor = DynamicCastRef<SoundAssetEditor>(
                             AssetEditorRegistry::GetEditor("SoundSynth"));
                         if (!editor)
                             return "\"Error: SoundGraph editor is not active\"";

                         auto graph = editor->GetActiveGraph();
                         if (!graph)
                             return "\"Error: No active sound graph to bake\"";

                         SoundBakeOptions options;
                         options.OutputPath = "Assets/Sounds/BakedSound.wav";
                         options.DurationSeconds = 2.0f;

                         // Extract path if specified
                         TEString jsonStr = paramsJson;
                         int pathKey = jsonStr.Find("\"path\"");
                         if (pathKey != -1)
                         {
                             int valStart = jsonStr.Find(":", pathKey);
                             if (valStart != -1)
                             {
                                 int q1 = jsonStr.Find("\"", valStart);
                                 if (q1 != -1)
                                 {
                                     int q2 = jsonStr.Find("\"", q1 + 1);
                                     if (q2 != -1)
                                         options.OutputPath = jsonStr.Substr(static_cast<size_t>(q1 + 1), static_cast<size_t>(q2 - q1 - 1));
                                 }
                             }
                         }

                         // Extract duration if specified
                         int durKey = jsonStr.Find("\"duration\"");
                         if (durKey != -1)
                         {
                             int valStart = jsonStr.Find(":", durKey);
                             if (valStart != -1)
                             {
                                 float val = jsonStr.Substr(static_cast<size_t>(valStart + 1)).ToFloat();
                                 if (val > 0.05f && val < 60.0f)
                                     options.DurationSeconds = val;
                             }
                         }

                         bool ok = SoundBaker::BakeGraphToWAV(graph, options);
                         if (ok)
                             return "\"Success: Baked sound graph to " + options.OutputPath + "\"";
                         else
                             return "\"Error: Failed to bake WAV audio\"";
                     });

// 4. sound_preview_play
TE_REGISTER_MCP_TOOL(sound_preview_play, "Trigger or stop live audio synthesis preview in the Audio Studio.",
                     "{\"type\":\"object\",\"properties\":{\"play\":{\"type\":\"boolean\"}},\"required\":[\"play\"]}",
                     [](const TEString &paramsJson) -> TEString
                     {
                         auto editor = DynamicCastRef<SoundAssetEditor>(
                             AssetEditorRegistry::GetEditor("SoundSynth"));
                         if (!editor)
                             return "\"Error: SoundGraph editor is not active\"";

                         bool shouldPlay = (paramsJson.Find("true") != -1);

                         if (shouldPlay)
                             editor->Play();
                         else
                             editor->Stop();

                         return "\"Success: Playback state updated\"";
                     });

#endif // TE_HAS_PLUGIN_MCPPLUGIN
