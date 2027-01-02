# Data & Scripting Asset Editors

Screenshots captured directly from `Resources/Media/EditorScreenshots/`. Sample serialized data and script `.teasset` files live under `Samples/SampleShowcase/TScript/Assets/Data/` and `Samples/SampleShowcase/TScript/Assets/Scripting/`.

## Data Asset

`DataAsset` editor (`BuildBaseDataAssetEditorDesc` in `Engine/Source/Framework/Application/Source/Editor/Traits/AssetEditorTraits.cpp`) authors structured key-value/reflected data `.teasset` files (for example `Samples/SampleShowcase/TScript/Assets/Data/NewDataAsset.teasset`).

![Data Asset Editor](../../../Resources/Media/EditorScreenshots/DataAsset.png)

## Data Table

`DataTableAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/DataTableAssetEditor.cpp`) edits typed tabular datasets and supports importing and reimporting `.csv` files.

![Data Table Asset Editor](../../../Resources/Media/EditorScreenshots/DataTable.png)

## String Table

`StringTableAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/StringTableAssetEditor.cpp`) manages localization keys and translated text entries.

![String Table Asset Editor](../../../Resources/Media/EditorScreenshots/StringTable.png)

## Curves (3 Editors)

`Engine/Source/Framework/Application/Source/Editor/CurveAssetEditor.cpp` registers three dedicated curve editors:
- **`CurveFloatAssetEditor`** — single scalar animation/easing curve (`NewCurveFloat.teasset`)
- **`CurveVectorAssetEditor`** — multi-channel vector curve (`NewCurveVector.teasset`)
- **`CurveColorAssetEditor`** — RGBA color gradient curve (`NewCurveColor.teasset`)

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/CurveFloat.png" alt="Curve Float Editor" />
    <p><strong>CurveFloat</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/CurveVector.png" alt="Curve Vector Editor" />
    <p><strong>CurveVector</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/CurveColor.png" alt="Curve Color Editor" />
    <p><strong>CurveColor</strong></p>
  </div>
</div>

## User Enum & User Struct

`UserEnumAssetEditor` and `UserStructAssetEditor` define custom reflected enumerations and data structures reusable across TScript, DataTables, and C++ (via `TScriptHeaderGen`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/UserEnum.png" alt="User Enum Editor" />
    <p><strong>UserEnum</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/UserStruct.png" alt="User Struct Editor" />
    <p><strong>UserStruct</strong></p>
  </div>
</div>

## ViewModel

`ViewModelAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/ViewModelAssetEditor.cpp`) authors observable property schemas consumed by `UIAsset` data bindings.

![ViewModel Asset Editor](../../../Resources/Media/EditorScreenshots/ViewModelAsset.png)

## Markdown Asset

`MarkdownAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/MarkdownAssetEditor.cpp`) opens `.md`, `.markdown`, and `.txt` files directly inside TimeEditor using `ThirdParty/md4c/` rendering.

![Markdown Asset Editor](../../../Resources/Media/EditorScreenshots/MarkdownAsset.png)

## TScript

`TScriptAssetEditor` (`Engine/Source/Framework/Application/Source/Editor/TScriptAssetEditor.cpp`) is a dual-view editor supporting both raw **Code View** and visual **Graph View** over `.teasset` scripts (`// AssetType: TScript`, such as `Samples/SampleShowcase/TScript/Assets/Scripting/NewTScript.teasset`), complete with **Variables**, **Class Defaults**, and **Output Log** syntax diagnostics.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/TScript.png" alt="TScript Code View" />
    <p><strong>TScript</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/TScript_Graph.png" alt="TScript Graph View" />
    <p><strong>TScript</strong> (Graph View)</p>
  </div>
</div>
