# Data & Scripting Asset Editors

Screenshots captured directly from `Resources/Media/EditorScreenshots/OpenGL/`.

## Data Asset

`DataAssetEditor` (`Engine/Source/Framework/Application/Include/DataAssetEditor.hpp`) authors structured key-value/reflected data `.teasset` files for items, enemies, level metadata, and tuning configs.

![Data Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/DataAsset.png)

## Data Table

`DataTableAssetEditor` (`Engine/Source/Framework/Application/Include/DataTableAssetEditor.hpp`) edits typed tabular datasets and supports importing and reimporting `.csv` files.

![Data Table Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/DataTable.png)

## String Table

`StringTableAssetEditor` (`Engine/Source/Framework/Application/Include/StringTableAssetEditor.hpp`) manages localization keys and translated text entries.

![String Table Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/StringTable.png)

## Curves (3 Editors)

`Engine/Source/Framework/Application/Source/Editor/CurveAssetEditor.cpp` registers three dedicated curve editors:
- **`CurveFloatAssetEditor`** — single scalar animation/easing curve
- **`CurveVectorAssetEditor`** — multi-channel vector curve
- **`CurveColorAssetEditor`** — RGBA color gradient curve

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/CurveFloat.png" alt="Curve Float Editor" />
    <p><strong>CurveFloat</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/CurveVector.png" alt="Curve Vector Editor" />
    <p><strong>CurveVector</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/CurveColor.png" alt="Curve Color Editor" />
    <p><strong>CurveColor</strong></p>
  </div>
</div>

## User Enum & User Struct

`UserEnumAssetEditor` and `UserStructAssetEditor` define custom reflected enumerations and data structures reusable across TScript, DataTables, and C++ (via `TScriptHeaderGen`).

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/UserEnum.png" alt="User Enum Editor" />
    <p><strong>UserEnum</strong></p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/UserStruct.png" alt="User Struct Editor" />
    <p><strong>UserStruct</strong></p>
  </div>
</div>

## ViewModel

`ViewModelAssetEditor` (`Engine/Source/Framework/Application/Include/ViewModelAssetEditor.hpp`) authors observable property schemas consumed by `UIAsset` data bindings.

![ViewModel Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/ViewModelAsset.png)

## Markdown Asset

`MarkdownAssetEditor` (`Engine/Source/Framework/Application/Include/MarkdownAssetEditor.hpp`) opens `.md`, `.markdown`, and `.txt` files directly inside TimeEditor using `ThirdParty/md4c/` rendering.

![Markdown Asset Editor](../../../Resources/Media/EditorScreenshots/OpenGL/OtherEditors/MarkdownAsset.png)

## TScript

`TScriptAssetEditor` (`Engine/Source/Framework/Application/Include/TScriptAssetEditor.hpp`) is a dual-view editor supporting both raw **Code View** and visual **Graph View** over `.teasset` scripts (`// AssetType: TScript`), complete with **Variables**, **Class Defaults**, and **Output Log** syntax diagnostics.

<div class="te-media-grid">
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/TScript/TScript.png" alt="TScript Code View" />
    <p><strong>TScript</strong> (Code View)</p>
  </div>
  <div class="te-media-card">
    <img src="../../../Resources/Media/EditorScreenshots/OpenGL/Graph/TScript_Graph.png" alt="TScript Graph View" />
    <p><strong>TScript</strong> (Graph View)</p>
  </div>
</div>
