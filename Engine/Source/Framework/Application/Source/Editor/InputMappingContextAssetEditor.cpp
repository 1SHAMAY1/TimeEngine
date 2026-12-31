#include "PreRequisites.h"
#include "AssetEditorRegistry.hpp"
#include "AssetRegistry.hpp"
#include "AssetSystems.hpp"
#include "AssetWorld.hpp"
#include "Editor/ECS/EditorWorld.hpp"
#include "Editor/UIIconAtlas.hpp"
#include "EditorUtils.hpp"
#include "EngineTypes/TEMap.hpp"
#include "Input.hpp"
#include "InputMappingContext.hpp"
#include "KeyCodes.hpp"
#include "MouseCodes.hpp"
#include "TScriptAutoComplete.hpp"
#include "TimeGUI.hpp"
#include "Utils/TEFileSystem.hpp"

static const char *s_ValueTypeNames[] = {"Digital (Bool)", "Axis 1D (Float)", "Axis 2D (Vector2)"};
static const char *s_MouseAxisNames[] = {"Mouse Delta X", "Mouse Delta Y", "Mouse Scroll Wheel"};
static const char *s_MouseButtonNames[] = {"Left Button", "Right Button", "Middle Button",
                                           "Button 3",    "Button 4",     "Button 5"};

static struct IMCKeyOption
{
    const char *Name;
    KeyCode Code;
} s_KeyOptions[] = {{"W", Key::W},
                    {"A", Key::A},
                    {"S", Key::S},
                    {"D", Key::D},
                    {"Space", Key::Space},
                    {"Left Shift", Key::LeftShift},
                    {"Right Shift", Key::RightShift},
                    {"Left Ctrl", Key::LeftControl},
                    {"Right Ctrl", Key::RightControl},
                    {"Left Alt", Key::LeftAlt},
                    {"Right Alt", Key::RightAlt},
                    {"Left Super", Key::LeftSuper},
                    {"Right Super", Key::RightSuper},
                    {"Escape", Key::Escape},
                    {"Enter", Key::Enter},
                    {"Tab", Key::Tab},
                    {"Backspace", Key::Backspace},
                    {"E", Key::E},
                    {"Q", Key::Q},
                    {"F", Key::F},
                    {"R", Key::R},
                    {"C", Key::C},
                    {"V", Key::V},
                    {"X", Key::X},
                    {"Z", Key::Z},
                    {"Up Arrow", Key::Up},
                    {"Down Arrow", Key::Down},
                    {"Left Arrow", Key::Left},
                    {"Right Arrow", Key::Right},
                    {"1", Key::D1},
                    {"2", Key::D2},
                    {"3", Key::D3},
                    {"4", Key::D4},
                    {"5", Key::D5},
                    {"6", Key::D6},
                    {"7", Key::D7},
                    {"8", Key::D8},
                    {"9", Key::D9},
                    {"0", Key::D0},
                    {"F1", Key::F1},
                    {"F2", Key::F2},
                    {"F3", Key::F3},
                    {"F4", Key::F4},
                    {"F5", Key::F5},
                    {"F6", Key::F6},
                    {"F7", Key::F7},
                    {"F8", Key::F8},
                    {"F9", Key::F9},
                    {"F10", Key::F10},
                    {"F11", Key::F11},
                    {"F12", Key::F12},
                    {"Numpad 0", Key::KP0},
                    {"Numpad 1", Key::KP1},
                    {"Numpad 2", Key::KP2},
                    {"Numpad 3", Key::KP3},
                    {"Numpad 4", Key::KP4},
                    {"Numpad 5", Key::KP5},
                    {"Numpad 6", Key::KP6},
                    {"Numpad 7", Key::KP7},
                    {"Numpad 8", Key::KP8},
                    {"Numpad 9", Key::KP9},
                    {"Numpad .", Key::KPDecimal},
                    {"Numpad /", Key::KPDivide},
                    {"Numpad *", Key::KPMultiply},
                    {"Numpad -", Key::KPSubtract},
                    {"Numpad +", Key::KPAdd},
                    {"Numpad Enter", Key::KPEnter},
                    {"Numpad =", Key::KPEqual}};

static TEMap<TEString, int32> &GetIMCListeningIndices()
{
    static TEMap<TEString, int32> s_Listening;
    return s_Listening;
}

static TEString GetIMCBindingDisplayName(EInputBindingType type, uint32_t code)
{
    if (type == EInputBindingType::Keyboard)
    {
        for (const auto &opt : s_KeyOptions)
        {
            if (opt.Code == code)
                return opt.Name;
        }
        return "Key (" + TEString::FromInt(code) + ")";
    }
    if (type == EInputBindingType::MouseButton)
    {
        if (code < 6)
            return s_MouseButtonNames[code];
        return "Mouse Btn " + TEString::FromInt(code);
    }
    if (type == EInputBindingType::MouseAxis)
    {
        if (code < 3)
            return s_MouseAxisNames[code];
        return "Mouse Axis " + TEString::FromInt(code);
    }
    return "Unknown";
}

static void DrawInputMappingContextEditor(AssetEditorTabComponent &tab)
{
    AssetWorld &world = AssetWorld::Get();
    if (tab.LoadedAssetHandle == NullAssetHandle)
        tab.LoadedAssetHandle = AssetRegistry::RegisterPath(tab.AssetPath);

    InputMappingContext *contextAsset = world.GetData<InputMappingContext>(tab.LoadedAssetHandle);
    if (!contextAsset)
    {
        if (TEFileSystem::Exists(tab.AssetPath))
            AssetLoadSystem::Load(world, tab.LoadedAssetHandle, tab.AssetPath, "InputMappingContext");
        else
            AssetLoadSystem::CreateDefault(world, tab.LoadedAssetHandle, "InputMappingContext",
                                           tab.AssetPath.GetStem(), tab.AssetPath);
        contextAsset = world.GetData<InputMappingContext>(tab.LoadedAssetHandle);
    }
    if (!contextAsset)
        return;

    auto &listeningMap = GetIMCListeningIndices();
    int32 *foundListen = listeningMap.Find(tab.AssetPath);
    int32 &listeningIndex = foundListen ? *foundListen : (listeningMap[tab.AssetPath] = -1);

    TimeGUI::Text("Editing Input Mapping Context Asset: " + tab.AssetPath.GetFilename());
    TimeGUI::Separator();

    TimeGUI::BeginRow(8.0f);
    if (TimeGUI::InputText("Context Name", contextAsset->ContextName))
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

    if (EditorUtils::SuccessIconButton("Save Asset", "UI/SaveIcon"))
    {
        if (AssetSaveSystem::Save(world, tab.LoadedAssetHandle, tab.AssetPath))
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
    }
    TimeGUI::EndRow();

    TimeGUI::Separator();

    if (EditorUtils::SuccessIconButton("Add Action Mapping", "UI/AddIcon"))
    {
        ActionKeyMapping newMapping;
        newMapping.Action.Name = "NewAction";
        newMapping.Action.ValueType = EInputActionValueType::Digital;
        newMapping.BindingType = EInputBindingType::Keyboard;
        newMapping.Code = Key::Space;
        newMapping.IsRemappable = true;
        contextAsset->AddMapping(newMapping);
        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
    }

    TimeGUI::Spacer(4.0f);

    if (listeningIndex >= 0 && listeningIndex < TECast<int32>(contextAsset->Mappings.size()))
    {
        TimeGUI::TextColored(TEColor(1.0f, 0.8f, 0.2f, 1.0f),
                             "Listening for input... Press any keyboard key or click mouse button!");

        for (const auto &opt : s_KeyOptions)
        {
            if (Input::IsKeyPressed(opt.Code))
            {
                contextAsset->Mappings[listeningIndex].BindingType = EInputBindingType::Keyboard;
                contextAsset->Mappings[listeningIndex].Code = opt.Code;
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                listeningIndex = -1;
                break;
            }
        }

        if (listeningIndex >= 0)
        {
            for (uint32_t b = 0; b < 3; ++b)
            {
                if (Input::GetMouseButtonDown(b))
                {
                    contextAsset->Mappings[listeningIndex].BindingType = EInputBindingType::MouseButton;
                    contextAsset->Mappings[listeningIndex].Code = b;
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    listeningIndex = -1;
                    break;
                }
            }
        }

        if (EditorUtils::WarningButton("Cancel Auto-Detect"))
            listeningIndex = -1;
    }

    if (contextAsset->Mappings.size() == 0)
    {
        TimeGUI::TextMuted("No action mappings yet. Click 'Add Action Mapping' above to bind keys or axes.");
    }
    else if (TimeGUI::BeginTable("##IMCMappingsTable", 6))
    {
        TimeGUI::TableSetupColumn("Action Name", 0.22f);
        TimeGUI::TableSetupColumn("Value Type", 0.14f);
        TimeGUI::TableSetupColumn("Binding / Key", 0.22f);
        TimeGUI::TableSetupColumn("Remappable", 0.14f);
        TimeGUI::TableSetupColumn("Modifiers", 0.18f);
        TimeGUI::TableSetupColumn("Actions", 0.10f);
        TimeGUI::TableHeadersRow();

        int toRemove = -1;
        for (int i = 0; i < TECast<int>(contextAsset->Mappings.size()); ++i)
        {
            auto &mapping = contextAsset->Mappings[i];

            TimeGUI::PushID(i);
            TimeGUI::TableNextRow(30.0f);

            TimeGUI::TableNextColumn();
            if (TimeGUI::InputText("##ActName", mapping.Action.Name))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

            TimeGUI::TableNextColumn();
            int currentValType = TECast<int>(mapping.Action.ValueType);
            if (TimeGUI::BeginCombo("##ValType", s_ValueTypeNames[currentValType]))
            {
                for (int vt = 0; vt < 3; ++vt)
                {
                    if (TimeGUI::Button(TEString(currentValType == vt ? "> " : "  ") + s_ValueTypeNames[vt]))
                    {
                        mapping.Action.ValueType = TECast<EInputActionValueType>(vt);
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                TimeGUI::EndCombo();
            }

            TimeGUI::TableNextColumn();
            TimeGUI::BeginRow(4.0f);
            TEString displayBinding = GetIMCBindingDisplayName(mapping.BindingType, mapping.Code);
            bool isListeningThis = (listeningIndex == i);
            TEString detectBtnLabel = isListeningThis ? "Press..." : ("[" + displayBinding + "]");
            if (TimeGUI::Button(detectBtnLabel))
                listeningIndex = isListeningThis ? -1 : i;
            if (TimeGUI::BeginCombo("##SelectDropdown", "...", UIDimension::Px(54.0f)))
            {
                TimeGUI::TextMuted("--- Mouse Axes ---");
                for (int a = 0; a < 3; ++a)
                {
                    bool sel =
                        (mapping.BindingType == EInputBindingType::MouseAxis && mapping.Code == TECast<uint32_t>(a));
                    if (TimeGUI::Button(TEString(sel ? "> " : "  ") + s_MouseAxisNames[a]))
                    {
                        mapping.BindingType = EInputBindingType::MouseAxis;
                        mapping.Code = a;
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }

                TimeGUI::TextMuted("--- Keyboard Keys ---");
                for (const auto &opt : s_KeyOptions)
                {
                    bool sel = (mapping.BindingType == EInputBindingType::Keyboard && mapping.Code == opt.Code);
                    if (TimeGUI::Button(TEString(sel ? "> " : "  ") + opt.Name))
                    {
                        mapping.BindingType = EInputBindingType::Keyboard;
                        mapping.Code = opt.Code;
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }

                TimeGUI::TextMuted("--- Mouse Buttons ---");
                for (int b = 0; b < 3; ++b)
                {
                    bool sel =
                        (mapping.BindingType == EInputBindingType::MouseButton && mapping.Code == TECast<uint32_t>(b));
                    if (TimeGUI::Button(TEString(sel ? "> " : "  ") + s_MouseButtonNames[b]))
                    {
                        mapping.BindingType = EInputBindingType::MouseButton;
                        mapping.Code = b;
                        AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                    }
                }
                TimeGUI::EndCombo();
            }
            TimeGUI::EndRow();

            TimeGUI::TableNextColumn();
            if (TimeGUI::Checkbox("##Remappable", &mapping.IsRemappable))
                AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);

            TimeGUI::TableNextColumn();
            if (TimeGUI::CollapsingHeader("Edit##Mods"))
            {
                if (TimeGUI::Checkbox("Negate", &mapping.Modifier.ScaleNegate))
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                if (TimeGUI::DragFloat("Mult", &mapping.Modifier.Multiplier, 0.05f, -10.0f, 10.0f))
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
                if (TimeGUI::DragFloat("Deadzone", &mapping.Modifier.Deadzone, 0.01f, 0.0f, 1.0f))
                    AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            }

            TimeGUI::TableNextColumn();
            if (EditorUtils::DangerIconButton("##DelIMC", "UI/DeleteIcon", TEVector2(26.0f, 22.0f)))
                toRemove = i;

            TimeGUI::PopID();
        }
        TimeGUI::EndTable();

        if (toRemove >= 0)
        {
            contextAsset->RemoveMapping(toRemove);
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, true);
            if (listeningIndex == toRemove)
                listeningIndex = -1;
        }
    }
}

static AssetEditorDescriptorComponent BuildInputMappingContextEditorDesc()
{
    AssetEditorDescriptorComponent desc;
    desc.AssetType = "InputMappingContext";
    desc.Category = "Input";
    desc.Description = "Action and axis keybindings context";
    desc.Traits = EAssetEditorTrait_DataAssetProperties;
    desc.CreateDefaultTemplateFn = [](const TEString &name) -> TEString
    {
        return "InputMappingContext: " + name +
               "\nMappings:\n"
               "  - Action: Jump\n"
               "    ValueType: 0\n"
               "    BindingType: 0\n"
               "    Code: 32\n"
               "    Remappable: true\n"
               "    ScaleNegate: false\n"
               "    Multiplier: 1.000000\n"
               "    Deadzone: 0.000000\n";
    };
    desc.DrawEditorFn = &DrawInputMappingContextEditor;
    desc.SaveFn = [](AssetEditorTabComponent &tab) -> bool
    {
        if (tab.LoadedAssetHandle == NullAssetHandle || tab.AssetPath.IsEmpty())
            return false;
        if (AssetSaveSystem::Save(AssetWorld::Get(), tab.LoadedAssetHandle, tab.AssetPath))
        {
            AssetEditorRegistry::MarkAssetDirty(tab.AssetPath, false);
            return true;
        }
        return false;
    };
    desc.OnCloseTabFn = [](const TEString &assetPath) { GetIMCListeningIndices().Remove(assetPath); };
    desc.DrawIconFn = [](UIDrawList &dl, const TEVector2 &min, const TEVector2 &max)
    { UIIconAtlas::Get().DrawIcon(dl, "Assets/Gameplay/InputMappingIcon", min, max); };
    return desc;
}

static struct IMCCompletionRegistrar
{
    IMCCompletionRegistrar()
    {
        TScriptAutoComplete::RegisterCompletionSourceFn(
            "InputMappingContextActions",
            [](const TEString &, const TEString &, const TEString &, TEArray<TScriptCompletionItem> &outItems)
            {
                AssetWorld &world = AssetWorld::Get();
                TEArray<AssetHandle> handles;
                world.GetAllHandles(handles);
                for (size_t i = 0; i < handles.Num(); ++i)
                {
                    if (const InputMappingContext *imc = world.GetData<InputMappingContext>(handles[i]))
                    {
                        for (size_t m = 0; m < imc->Mappings.size(); ++m)
                        {
                            const TEString &actName = imc->Mappings[m].Action.Name;
                            if (!actName.IsEmpty())
                            {
                                outItems.Add({actName, "\"" + actName + "\"",
                                              "Input Action (" + imc->ContextName + ")",
                                              TScriptCompletionKind::Global});
                            }
                        }
                    }
                }
            });
    }
} s_IMCCompletionRegistrar;

TE_REGISTER_ASSET_EDITOR_EXT(InputMappingContext, BuildInputMappingContextEditorDesc)
