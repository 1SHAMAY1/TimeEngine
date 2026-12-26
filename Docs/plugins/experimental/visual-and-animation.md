# Experimental: Visual & Animation Plugins

::: warning Experimental
These plugins live under `Plugins/Experimental/` and may evolve between releases. All icons reference `Plugins/Experimental/<Plugin>/Resources/Icons/` and screenshots reference `Resources/Media/EditorScreenshots/OpenGL/`.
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

![Skeletal2D Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/SkeletalData.png)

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
- **Assets & Editor:** `ParticleFXAsset`, `ParticleModuleAsset`, `ParticleFXAssetEditor` (Code + Graph views).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/ParticleFX.png" alt="ParticleFX Code View" />
    <p><strong>ParticleFX</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/ParticleFX_Graph.png" alt="ParticleFX Graph View" />
    <p><strong>ParticleFX</strong> (Graph View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/ParticleModule.png" alt="ParticleModule Code View" />
    <p><strong>ParticleModule</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/ParticleModule_Graph.png" alt="ParticleModule Graph View" />
    <p><strong>ParticleModule</strong> (Graph View)</p>
  </div>
</div>

## RichTextPlugin

<div class="te-plugin-header">
  <img src="../../../Plugins/Experimental/RichTextPlugin/Resources/Icons/PluginIcon.png" alt="RichTextPlugin Icon" />
  <div><code>Plugins/Experimental/RichTextPlugin/</code> · Styled markup parser, style tables &amp; animated text rendering</div>
</div>

- **Core:** `RichTextParser`, `RichTextLayout`, `RichTextAnimator`, `RichTextRenderer`.
- **Assets & Component:** `RichTextTable`, `RichTextDataAsset`, `RichTextComponent`, `RichTextAssetEditor`.

![RichTextTable Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/RichTextTable.png)
