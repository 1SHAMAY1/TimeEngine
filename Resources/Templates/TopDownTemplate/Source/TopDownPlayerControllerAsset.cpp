#include "PreRequisites.h"
#include "TopDownPlayerControllerAsset.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TopDownPlayerControllerAsset::TopDownPlayerControllerAsset()
{
    SetName("TopDownPlayerController");
    SetMappingContextPath("TopDownIMC");
    SetEnableLookAtCursor(false);
    SetDeadzone(0.1f);
}

TERef<Asset> TopDownPlayerControllerAsset::Clone() const
{
    auto clone = CreateRef<TopDownPlayerControllerAsset>();
    clone->SetName(GetName());
    clone->SetMappingContextPath(GetMappingContextPath());
    clone->SetEnableLookAtCursor(GetEnableLookAtCursor());
    clone->SetDeadzone(GetDeadzone());
    clone->SetSourceText(GetSourceText());
    return clone;
}

bool TopDownPlayerControllerAsset::LoadFromFile(const TEString &path)
{
    return PlayerControllerAsset::LoadFromFile(path);
}

bool TopDownPlayerControllerAsset::SaveToFile(const TEString &path)
{
    TEString content = "TopDownPlayerControllerAsset: " + GetName() + "\n";
    content += "MappingContextPath: " + GetMappingContextPath() + "\n";
    content += "EnableLookAtCursor: " + TEString(GetEnableLookAtCursor() ? "true" : "false") + "\n";
    content += "Deadzone: " + TEString::FromFloat(GetDeadzone()) + "\n";
    content += "---BeginTScript---\n";
    content += GetSourceText();
    if (!GetSourceText().EndsWith("\n"))
        content += "\n";
    content += "---EndTScript---\n";

    SetAssetPath(path);
    return TEFileSystem::WriteAllText(path, content);
}

void TopDownPlayerControllerAsset::OnContentBrowserCreate(const TEString &path)
{
    TEFileSystem::CreateDirectories(path);
    TEString baseName = "NewTopDownPlayerController";
    TEString finalPath = path / (baseName + ".tetopdowncontroller");
    int counter = 1;
    while (TEFileSystem::Exists(finalPath))
    {
        finalPath = path / (baseName + "_" + TEString::FromInt(counter++) + ".tetopdowncontroller");
    }

    auto pc = CreateRef<TopDownPlayerControllerAsset>();
    pc->SetName(finalPath.GetStem());
    pc->SaveToFile(finalPath);
}
