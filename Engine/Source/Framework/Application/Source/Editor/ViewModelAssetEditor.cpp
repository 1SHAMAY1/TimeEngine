#include "PreRequisites.h"
#include "ViewModelAssetEditor.hpp"
#include "AssetEditorRegistry.hpp"

TE_REGISTER_ASSET_EDITOR(ViewModelAssetEditor);

TEString ViewModelAssetEditor::CreateDefaultTemplate(const TEString &name) const
{
    return "ViewModel: " + name +
           "\n"
           "Property: Health | Float | 100.0\n"
           "Property: MaxHealth | Float | 100.0\n"
           "Property: PlayerName | String | Hero\n";
}
