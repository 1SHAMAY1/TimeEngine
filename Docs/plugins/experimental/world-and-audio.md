# Experimental: World, Gameplay & Audio Plugins

::: warning Experimental
These plugins live under `Plugins/Experimental/` and may evolve between releases. All icons reference `Plugins/Experimental/<Plugin>/Resources/Icons/` and screenshots reference `Resources/Media/EditorScreenshots/OpenGL/` and `Resources/Media/Screenshots/`.
:::

## PCGPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/PCGPlugin/Resources/Icons/PluginIcon.png" alt="PCGPlugin Icon" />
  <div><code>Plugins/Experimental/PCGPlugin/</code> · 2D/3D procedural content generation evaluator &amp; dual-view asset editors</div>
</div>

- **Core:** `PCGEngine`, `PCGTypes`, `PCGUtils`.
- **Assets & Editor:** `PCGAsset`, `PCGModuleAsset`, `PCGParamCollectionAsset`, `PCGAssetEditor` (Code + Graph views).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/PCGAsset.png" alt="PCGAsset Code View" />
    <p><strong>PCGAsset</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/PCGAsset_Graph.png" alt="PCGAsset Graph View" />
    <p><strong>PCGAsset</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/PCGModule.png" alt="PCGModule Code View" />
    <p><strong>PCGModule</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/PCGModule_Graph.png" alt="PCGModule Graph View" />
    <p><strong>PCGModule</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/PCGParamCollection.png" alt="PCGParamCollection Editor" />
    <p><strong>PCGParamCollection</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/Screenshots/Showcase_PCG_2D.png" alt="PCG 2D Showcase Scene" />
    <p><strong>Showcase: PCG 2D</strong></p>
  </div>
</div>

## GameplayTagPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/GameplayTagPlugin/Resources/Icons/PluginIcon.png" alt="GameplayTagPlugin Icon" />
  <div><code>Plugins/Experimental/GameplayTagPlugin/</code> · Hierarchical gameplay tags &amp; editor tag manager</div>
</div>

- **Core:** `GameplayTag`, `GameplayTagContainer`, `GameplayTagManager`, `GameplayTagUtils`.
- **Component & Editor:** `GameplayTagComponent`, `GameplayTagManagerLayer`, `GameplayTagWidgets`, `GameplayTagProjectSettings`.
- **Native Tags:** Declare with `TE_DECLARE_GAMEPLAY_TAG(TagName)` and define with `TE_DEFINE_GAMEPLAY_TAG_COMMENT(TagName, "Tag.Path", "Description")` (or call `GameplayTagManager::Get().RegisterNativeTag(...)`). Missing ancestor tags are registered implicitly.
- **Default Tags (`DefaultGameplayTags` in `GameplayTagPlugin.cpp`):**
  - **Actor / Identity:** `Actor.Player`, `Actor.NPC`, `Actor.Enemy`, `Actor.Enemy.Boss`
  - **Team:** `Team.Player`, `Team.Enemy`, `Team.Neutral`
  - **State:** `State.Idle`, `State.Moving`, `State.Alive`, `State.Dead`, `State.Stunned`, `State.Invulnerable`
  - **Damage:** `Damage.Physical`, `Damage.Magical`, `Damage.Fire`, `Damage.Poison`, `Damage.True`
  - **Input & UI:** `Input.Blocked`, `UI.Paused`, `UI.ModalOpen`
  - **Time Manipulation:** `Time.Rewinding`, `Time.SlowMotion`, `Time.Frozen`, `Time.Immune`

## SoundSynthesizerPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/SoundSynthesizerPlugin/Resources/Icons/PluginIcon.png" alt="SoundSynthesizerPlugin Icon" />
  <div><code>Plugins/Experimental/SoundSynthesizerPlugin/</code> · Procedural DSP audio synthesis, sequencer &amp; score studio</div>
</div>

- **Core:** `SoundDSP`, `SoundSequencer`, `SoundParamContainer`, `SoundStudioUtils`, `SoundSynthTypes`.
- **Assets & Editor:** `SoundSynthAsset`, `SoundModuleAsset`, `SoundParamCollectionAsset`, `SoundScoreAsset`, `SoundSynthAssetEditor`.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/SoundSynth.png" alt="SoundSynth Code View" />
    <p><strong>SoundSynth</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/SoundSynth_Graph.png" alt="SoundSynth Graph View" />
    <p><strong>SoundSynth</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/SoundModule.png" alt="SoundModule Code View" />
    <p><strong>SoundModule</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/SoundModule_Graph.png" alt="SoundModule Graph View" />
    <p><strong>SoundModule</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/SoundScore.png" alt="SoundScore Code View" />
    <p><strong>SoundScore</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/SoundScore_Graph.png" alt="SoundScore Graph View" />
    <p><strong>SoundScore</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/SoundParamCollection.png" alt="SoundParamCollection Editor" />
    <p><strong>SoundParamCollection</strong></p>
  </div>
</div>

## TextToAudioPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/TextToAudioPlugin/Resources/Icons/PluginIcon.png" alt="TextToAudioPlugin Icon" />
  <div><code>Plugins/Experimental/TextToAudioPlugin/</code> · Offline speech synthesis with RichText &amp; GameplayTag preprocessors</div>
</div>

- **Backends:** `ITTSAudioBackend`, `WinSAPIAudioBackend` (Windows SAPI).
- **Preprocessors:** `TTSRichTextPreprocessor`, `TTSGameplayTagFilter`.
- **Assets, Component & Editor:** `TTSAsset`, `TTSAudioEngine`, `TTSAudioComponent`, `TTSAssetEditor`.

![TTSAsset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/TTSAsset.png)
