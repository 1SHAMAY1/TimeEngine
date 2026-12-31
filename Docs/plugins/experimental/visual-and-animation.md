# Experimental: Visual & Animation Plugins

::: warning Experimental
These plugins live under `Plugins/Experimental/` and may evolve between releases. All icons reference `Plugins/Experimental/<Plugin>/Resources/Icons/` and screenshots reference `Resources/Media/EditorScreenshots/` and `Resources/Media/Screenshots/`.
:::

## Skeletal2DPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/Skeletal2DPlugin/Resources/Icons/PluginIcon.png" alt="Skeletal2DPlugin Icon" />
  <div><code>Plugins/Experimental/Skeletal2DPlugin/</code> · Native 2D skeletal animation &amp; deformable skinning</div>
</div>

- **Core:** `BoneHierarchy`, `SkinTable`, `AnimationTrack`, `IKConstraint`, `SkeletalPoseEvaluator`.
- **Assets & Import:** `SkeletalDataAsset`, `SpineJsonImporter` (Spine JSON import).
- **Components:** `SkeletalMesh2DComponent`, `BoneSocket2DComponent`.
- **Editor Mode & UI:** `SkeletalAnimationEditorMode`, `SkeletalTimelinePanel`, `SkeletalGizmoHelper`, and `SkeletalAnimationGameplayLib`.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/SkeletalData.png" alt="SkeletalData Editor" />
    <p><strong>SkeletalData Asset Editor</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/EditorUI/mode/Skeletal_Rig.png" alt="Skeletal Rig Editor Mode" />
    <p><strong>Skeletal Rig Mode</strong></p>
  </div>
</div>

## IKPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/IKPlugin/Resources/Icons/PluginIcon.png" alt="IKPlugin Icon" />
  <div><code>Plugins/Experimental/IKPlugin/</code> · Analytical &amp; iterative 2D/3D Inverse Kinematics solvers</div>
</div>

- **Components:** `IKChainComponent`, `IKTargetComponent`.
- **Solvers (`IIKSolver`):** `TwoBoneIKSolver2D/3D`, `FABRIKSolver2D/3D`, `CCDIKSolver2D/3D`, `AimConstraint2D/3D`, `FootGrounder` / `FootGrounder2D`.
- **Integration:** `IKProjectSettings` and `IKGameplayLib`.

## ParticleFXPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/ParticleFXPlugin/Resources/Icons/PluginIcon.png" alt="ParticleFXPlugin Icon" />
  <div><code>Plugins/Experimental/ParticleFXPlugin/</code> · Modular 2D/3D particle emitters &amp; dual-view stack/graph editor</div>
</div>

- **Core:** `ParticleEmitter`, `ParticleAttributeSet`, `ParticleEventQueue`, `ParticleTypes`.
- **Assets & Editor:** `ParticleFXAsset`, `ParticleModuleAsset`, `ParticleFXAssetEditor` (Code + Graph views). Sample VFX `.teasset` files live under `Samples/SampleShowcase/TScript/Assets/VFX/`.

![ParticleFX Showcase](../../../Resources/Media/Screenshots/Showcase_ParticleFX.png)

<video controls muted playsinline preload="metadata">
  <source src="../../../Resources/Media/Recordings/Showcase_ParticleFX.mp4" type="video/mp4" />
</video>

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleFX.png" alt="ParticleFX Code View" />
    <p><strong>ParticleFX</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleFX_Graph.png" alt="ParticleFX Graph View" />
    <p><strong>ParticleFX</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleFX_Emitter.png" alt="ParticleFX Emitter Tab" />
    <p><strong>ParticleFX</strong> (Emitter)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleFX_Events.png" alt="ParticleFX Events Tab" />
    <p><strong>ParticleFX</strong> (Events)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleFX_ModulesAndChaining.png" alt="ParticleFX Modules and Chaining" />
    <p><strong>ParticleFX</strong> (Modules &amp; Chaining)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleFX_Variables.png" alt="ParticleFX Variables" />
    <p><strong>ParticleFX</strong> (Variables)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleModule.png" alt="ParticleModule Code View" />
    <p><strong>ParticleModule</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleModule_Graph.png" alt="ParticleModule Graph View" />
    <p><strong>ParticleModule</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/ParticleParamCollection.png" alt="ParticleParamCollection Editor" />
    <p><strong>ParticleParamCollection</strong></p>
  </div>
</div>

## RichTextPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/RichTextPlugin/Resources/Icons/PluginIcon.png" alt="RichTextPlugin Icon" />
  <div><code>Plugins/Experimental/RichTextPlugin/</code> · Styled markup parser, style tables &amp; animated text rendering</div>
</div>

- **Core:** `RichTextParser`, `RichTextLayout`, `RichTextAnimator`, `RichTextRenderer`.
- **Assets & Component:** `RichTextTable`, `RichTextDataAsset`, `RichTextComponent`, `RichTextAssetEditor` (see `Samples/SampleShowcase/TScript/Assets/Narrative/NewRichTextTable.teasset`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/RichTextTable.png" alt="RichTextTable Editor" />
    <p><strong>RichTextTable</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/RichTextDataAsset.png" alt="RichTextDataAsset Editor" />
    <p><strong>RichTextDataAsset</strong></p>
  </div>
</div>
