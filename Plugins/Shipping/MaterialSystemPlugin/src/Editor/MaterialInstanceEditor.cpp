#include "Editor/MaterialInstanceEditor.hpp"
#include "Asset/MaterialAsset.hpp"
#include "Asset/MaterialAssetSerializer.hpp"
#include "Asset/MaterialInstanceAsset.hpp"
#include "AssetEditorRegistry.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "Project/Project.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

namespace
{
    struct DetectedScalar { TEString Name; float DefaultValue; };
    struct DetectedVector { TEString Name; TEVector4 DefaultValue; };
    struct DetectedTexture { TEString Name; TEString DefaultPath; };

    struct DetectedMaterialParams
    {
        TEString LoadedPath;
        TEArray<DetectedScalar> Scalars;
        TEArray<DetectedVector> Vectors;
        TEArray<DetectedTexture> Textures;
    };

    static void AddUniqueScalar(DetectedMaterialParams &out, const TEString &name, float defVal)
    {
        for (const auto &p : out.Scalars)
            if (p.Name == name)
                return;
        out.Scalars.Add({name, defVal});
    }

    static void AddUniqueVector(DetectedMaterialParams &out, const TEString &name, const TEVector4 &defVal)
    {
        for (const auto &p : out.Vectors)
            if (p.Name == name)
                return;
        out.Vectors.Add({name, defVal});
    }

    static void AddUniqueTexture(DetectedMaterialParams &out, const TEString &name, const TEString &defPath)
    {
        for (const auto &p : out.Textures)
            if (p.Name == name)
                return;
        out.Textures.Add({name, defPath});
    }

    static void DetectParentMaterialParams(const TEString &parentPath, DetectedMaterialParams &out)
    {
        out.LoadedPath = parentPath;
        out.Scalars.Clear();
        out.Vectors.Clear();
        out.Textures.Clear();

        if (parentPath.IsEmpty() || !TEFileSystem::Exists(parentPath))
            return;

        // 1. Try loading as Graph-based MaterialAsset
        auto mat = CreateRef<MaterialAsset>();
        if (mat->LoadFromFile(parentPath))
        {
            if (!mat->GetGraph().GetNodes().IsEmpty())
            {
                mat->Recompile();
                const auto &uniforms = mat->GetCompileResult().Uniforms;
                for (const auto &kv : uniforms.ScalarParameters)
                    AddUniqueScalar(out, kv.first, kv.second.DefaultValue);
                for (const auto &kv : uniforms.VectorParameters)
                    AddUniqueVector(out, kv.first, kv.second.DefaultValue);
                for (const auto &kv : uniforms.TextureParameters)
                    AddUniqueTexture(out, kv.first, kv.second.DefaultPath);
            }
        }

        // 2. Also inspect TScript / Metadata lines for exported material parameters
        TEString rawText = TEFileSystem::ReadAllText(parentPath);
        if (!rawText.IsEmpty())
        {
            TEArray<TEString> lines = rawText.Split('\n');
            for (const auto &rawLine : lines)
            {
                TEString line = rawLine.Trim();
                if (line.IsEmpty() || line.StartsWith("//"))
                    continue;

                // Metadata exported params: Param: Name|Scalar|1.0 or Color|... or Texture|...
                if (line.StartsWith("Param:"))
                {
                    TEString body = line.Mid(6).Trim();
                    TEArray<TEString> parts = body.Split('|');
                    if (parts.Size() >= 2)
                    {
                        TEString pName = parts[0].Trim();
                        TEString pType = parts[1].Trim();
                        TEString pVal = parts.Size() >= 3 ? parts[2].Trim() : "";
                        if (pType == "Scalar")
                            AddUniqueScalar(out, pName, pVal.IsEmpty() ? 1.0f : TECast<float>(pVal.ToDouble()));
                        else if (pType == "Color" || pType == "Vector")
                            AddUniqueVector(out, pName, TEVector4(1.0f, 1.0f, 1.0f, 1.0f));
                        else if (pType == "Texture")
                            AddUniqueTexture(out, pName, pVal);
                    }
                    continue;
                }

                // TScript material block properties (e.g. roughness: 0.35; base_color: rgba(...);)
                int colonIdx = line.Find(":");
                if (colonIdx > 0 && !line.StartsWith("AssetType:") && !line.StartsWith("Node:") &&
                    !line.StartsWith("InPin:") && !line.StartsWith("OutPin:") && !line.StartsWith("Conn:"))
                {
                    TEString key = line.Mid(0, colonIdx).Trim();
                    TEString val = line.Mid(colonIdx + 1).Trim();
                    if (val.EndsWith(";"))
                        val = val.Mid(0, val.Length() - 1).Trim();

                    if (key == "roughness" || key == "metallic" || key == "normal_scale" || key == "ao" ||
                        key == "opacity" || key == "emissive_strength")
                    {
                        AddUniqueScalar(out, key, TECast<float>(val.ToDouble()));
                    }
                    else if (key == "base_color" || key == "emissive" || key == "tint")
                    {
                        AddUniqueVector(out, key, TEVector4(1.0f, 1.0f, 1.0f, 1.0f));
                    }
                    else if (key.EndsWith("_tex") || key.EndsWith("_texture") || key == "albedo_map" ||
                             key == "normal_map")
                    {
                        val.Replace("\"", "");
                        AddUniqueTexture(out, key, val);
                    }
                }
            }
        }
    }
} // namespace

void MaterialInstanceEditor::DrawEditor(EditorTab &tab)
{
    auto instance = DynamicCastRef<MaterialInstanceAsset>(tab.LoadedAsset);
    if (!instance)
    {
        instance = CreateRef<MaterialInstanceAsset>();
        if (TEFileSystem::Exists(tab.AssetPath))
            MaterialAssetSerializer::DeserializeInstance(*instance, tab.AssetPath);
        tab.LoadedAsset = instance;
    }
    if (!instance)
        return;

    static TEMap<TEString, DetectedMaterialParams> s_DetectedCache;

    // Top Header Toolbar
    TimeGUI::TextColored(TEColor(0.2f, 0.85f, 1.0f, 1.0f), "Material Instance: %s", instance->GetName().c_str());
    TimeGUI::SameLine();
    TimeGUI::TextDisabled("(%s)", tab.AssetPath.GetFilename().c_str());
    TimeGUI::SameLine(TimeGUI::GetWindowWidth() - 130.0f);
    if (EditorUtils::SuccessButton("Save (Ctrl+S)", TEVector2(115.0f, 24.0f)))
    {
        if (MaterialAssetSerializer::SerializeInstance(*instance, tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::Separator();

    // Parent Material Picker
    EditorUtils::DrawSectionHeader("Parent Material");
    const float labelColW = 135.0f;
    const float fieldStartX = TimeGUI::GetCursorPosX() + labelColW;
    const float fieldW = Max(160.0f, TimeGUI::GetContentRegionAvail().x - labelColW - 44.0f);

    TEString parentPath = instance->GetParentMaterialPath();
    TEString parentPreview = parentPath.IsEmpty() ? "[Select Parent .tematerial]" : parentPath.GetFilename();

    TimeGUI::Text("Parent (.tematerial)");
    TimeGUI::SameLine();
    TimeGUI::SetCursorPosX(fieldStartX);
    TimeGUI::SetNextItemWidth(fieldW);
    if (TimeGUI::BeginCombo("##ParentMaterialCombo", parentPreview.c_str()))
    {
        if (TimeGUI::Selectable("[None]", parentPath.IsEmpty()))
        {
            instance->SetParentMaterialPath("");
            s_DetectedCache.erase(tab.AssetPath);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
        }
        TEString assetDir = Project::GetAssetDirectory();
        if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
        {
            TEArray<TEString> mats = TEFileSystem::GetFiles(assetDir, ".tematerial", true);
            for (const auto &matPath : mats)
            {
                if (TimeGUI::Selectable(matPath.GetFilename().c_str(), parentPath == matPath))
                {
                    instance->SetParentMaterialPath(matPath);
                    s_DetectedCache.erase(tab.AssetPath);
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                }
            }
        }
        TimeGUI::EndCombo();
    }
    TimeGUI::SameLine();
    if (TimeGUI::Button("...##BrowseParentMat", TEVector2(28.0f, 0.0f)))
    {
        EditorUtils::FileBrowserConfig cfg;
        cfg.Title = "Select Parent Material (.tematerial)";
        cfg.ActionButtonText = "Select";
        cfg.InitialDirectory = Project::GetAssetDirectory();
        cfg.FilterExtension = ".tematerial";
        cfg.AllowFilenameInput = false;
        TEString tabPath = tab.AssetPath;
        EditorUtils::OpenFileBrowser(cfg, [instance, tabPath](const TEString &selected) {
            instance->SetParentMaterialPath(selected);
            s_DetectedCache.erase(tabPath);
            AssetEditorRegistry::MarkAssetDirty(tabPath, true);
        });
    }

    parentPath = instance->GetParentMaterialPath();
    auto &detected = s_DetectedCache[tab.AssetPath];
    if (detected.LoadedPath != parentPath)
        DetectParentMaterialParams(parentPath, detected);

    TimeGUI::Spacing();

    if (parentPath.IsEmpty())
    {
        TimeGUI::TextDisabled("Select a parent .tematerial above to detect its overridable parameters.");
        return;
    }

    if (detected.Scalars.IsEmpty() && detected.Vectors.IsEmpty() && detected.Textures.IsEmpty() &&
        instance->GetScalarOverrides().empty() && instance->GetVectorOverrides().empty() &&
        instance->GetTextureOverrides().empty())
    {
        TimeGUI::TextDisabled("No overridable parameters detected in '%s'.", parentPath.GetFilename().c_str());
        return;
    }

    // Scalar Parameter Overrides
    if (!detected.Scalars.IsEmpty() || !instance->GetScalarOverrides().empty())
    {
        EditorUtils::DrawSectionHeader("Scalar Parameter Overrides");
        TEArray<TEString> shownScalars;
        auto drawScalarRow = [&](const TEString &name, float defVal) {
            shownScalars.Add(name);
            bool overridden = instance->HasScalarOverride(name);
            float val = overridden ? instance->GetScalarOverride(name, defVal) : defVal;

            TimeGUI::PushID(name.c_str());
            if (TimeGUI::Checkbox("##Override", &overridden))
            {
                if (overridden)
                    instance->SetScalarOverride(name, val);
                else
                    instance->RemoveScalarOverride(name);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
            TimeGUI::SameLine();
            TimeGUI::Text("%s", name.c_str());
            TimeGUI::SameLine();
            TimeGUI::SetCursorPosX(fieldStartX);
            TimeGUI::SetNextItemWidth(fieldW);
            TimeGUI::BeginDisabled(!overridden);
            if (TimeGUI::DragFloat("##Val", &val, 0.02f))
            {
                instance->SetScalarOverride(name, val);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
            TimeGUI::EndDisabled();
            TimeGUI::PopID();
        };

        for (const auto &p : detected.Scalars)
            drawScalarRow(p.Name, p.DefaultValue);
        for (const auto &kv : instance->GetScalarOverrides())
        {
            if (!shownScalars.Contains(kv.first))
                drawScalarRow(kv.first, kv.second);
        }
    }

    // Vector / Color Parameter Overrides
    if (!detected.Vectors.IsEmpty() || !instance->GetVectorOverrides().empty())
    {
        EditorUtils::DrawSectionHeader("Vector / Color Parameter Overrides");
        TEArray<TEString> shownVectors;
        auto drawVectorRow = [&](const TEString &name, const TEVector4 &defVal) {
            shownVectors.Add(name);
            bool overridden = instance->HasVectorOverride(name);
            TEVector4 val = overridden ? instance->GetVectorOverride(name, defVal) : defVal;

            TimeGUI::PushID(name.c_str());
            if (TimeGUI::Checkbox("##Override", &overridden))
            {
                if (overridden)
                    instance->SetVectorOverride(name, val);
                else
                    instance->RemoveVectorOverride(name);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
            TimeGUI::SameLine();
            TimeGUI::Text("%s", name.c_str());
            TimeGUI::SameLine();
            TimeGUI::SetCursorPosX(fieldStartX);
            TimeGUI::SetNextItemWidth(fieldW);
            TimeGUI::BeginDisabled(!overridden);
            if (TimeGUI::ColorEdit4("##Val", &val.x))
            {
                instance->SetVectorOverride(name, val);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
            TimeGUI::EndDisabled();
            TimeGUI::PopID();
        };

        for (const auto &p : detected.Vectors)
            drawVectorRow(p.Name, p.DefaultValue);
        for (const auto &kv : instance->GetVectorOverrides())
        {
            if (!shownVectors.Contains(kv.first))
                drawVectorRow(kv.first, kv.second);
        }
    }

    // Texture Parameter Overrides (.tetexture only)
    if (!detected.Textures.IsEmpty() || !instance->GetTextureOverrides().empty())
    {
        EditorUtils::DrawSectionHeader("Texture Parameter Overrides (.tetexture)");
        TEArray<TEString> shownTextures;
        auto drawTextureRow = [&](const TEString &name, const TEString &defPath) {
            shownTextures.Add(name);
            bool overridden = instance->HasTextureOverride(name);
            TEString val = overridden ? instance->GetTextureOverride(name) : defPath;

            TimeGUI::PushID(name.c_str());
            if (TimeGUI::Checkbox("##Override", &overridden))
            {
                if (overridden)
                    instance->SetTextureOverride(name, val);
                else
                    instance->RemoveTextureOverride(name);
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }
            TimeGUI::SameLine();
            TimeGUI::Text("%s", name.c_str());
            TimeGUI::SameLine();
            TimeGUI::SetCursorPosX(fieldStartX);
            TimeGUI::SetNextItemWidth(fieldW);
            TimeGUI::BeginDisabled(!overridden);
            TEString texLabel = val.IsEmpty() ? "[None]" : val.GetFilename();
            if (TimeGUI::BeginCombo("##TexVal", texLabel.c_str()))
            {
                TEString assetDir = Project::GetAssetDirectory();
                if (!assetDir.IsEmpty() && TEFileSystem::Exists(assetDir))
                {
                    TEArray<TEString> texFiles = TEFileSystem::GetFiles(assetDir, ".tetexture", true);
                    for (const auto &texPath : texFiles)
                    {
                        if (TimeGUI::Selectable(texPath.GetFilename().c_str(), val == texPath))
                        {
                            instance->SetTextureOverride(name, texPath);
                            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                        }
                    }
                }
                TimeGUI::EndCombo();
            }
            TimeGUI::EndDisabled();
            TimeGUI::PopID();
        };

        for (const auto &p : detected.Textures)
            drawTextureRow(p.Name, p.DefaultPath);
        for (const auto &kv : instance->GetTextureOverrides())
        {
            if (!shownTextures.Contains(kv.first))
                drawTextureRow(kv.first, kv.second);
        }
    }
}

void MaterialInstanceEditor::DrawIcon(const TEVector2 &min, const TEVector2 &max) const
{
    TimeGUI::TimeGUIDrawList dl = TimeGUI::GetWindowDrawList();
    UIIconAtlas::Get().DrawIcon(dl, "MaterialSystemPlugin/MaterialIcon", min, max);
}
