#include "PreRequisites.h"
#include "InputMappingContext.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

TE_REGISTER_ASSET(InputMappingContext)

bool InputMappingContext::SaveToFile(const TEString &filepath) const
{
    TEString content = "InputMappingContext: " + ContextName + "\n";
    content += "Mappings:\n";

    for (const auto &m : Mappings)
    {
        content += "  - Action: " + m.Action.Name + "\n";
        content += "    ValueType: " + TEString::FromInt(static_cast<int>(m.Action.ValueType)) + "\n";
        content += "    BindingType: " + TEString::FromInt(static_cast<int>(m.BindingType)) + "\n";
        content += "    Code: " + TEString::FromInt(static_cast<int>(m.Code)) + "\n";
        content += "    Remappable: " + TEString(m.IsRemappable ? "true" : "false") + "\n";
        content += "    ScaleNegate: " + TEString(m.Modifier.ScaleNegate ? "true" : "false") + "\n";
        content += "    Multiplier: " + TEString::FromFloat(m.Modifier.Multiplier) + "\n";
        content += "    Deadzone: " + TEString::FromFloat(m.Modifier.Deadzone) + "\n";
    }

    return TEFileSystem::WriteAllText(filepath, content);
}

bool InputMappingContext::LoadFromFile(const TEString &filepath)
{
    if (!TEFileSystem::Exists(filepath))
        return false;

    ContextName.Empty();
    Mappings.Clear();

    ActionKeyMapping currentMapping;
    bool hasCurrentMapping = false;

    bool success = TEFileSystem::ForEachLine(filepath,
                                             [&](const TEString &line) -> bool
                                             {
                                                 TEString trimmed = line;
                                                 while (trimmed.StartsWith(" ") || trimmed.StartsWith("\t"))
                                                     trimmed = trimmed.Substr(1);

                                                 if (trimmed.StartsWith("InputMappingContext: "))
                                                 {
                                                     ContextName = trimmed.Substr(21);
                                                 }
                                                 else if (trimmed.StartsWith("- Action: "))
                                                 {
                                                     if (hasCurrentMapping)
                                                     {
                                                         Mappings.Add(currentMapping);
                                                     }
                                                     currentMapping = ActionKeyMapping();
                                                     currentMapping.Action.Name = trimmed.Substr(10);
                                                     hasCurrentMapping = true;
                                                 }
                                                 else if (trimmed.StartsWith("ValueType: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Action.ValueType =
                                                         TECast<EInputActionValueType>(trimmed.Substr(11).ToInt());
                                                 }
                                                 else if (trimmed.StartsWith("BindingType: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.BindingType =
                                                         TECast<EInputBindingType>(trimmed.Substr(13).ToInt());
                                                 }
                                                 else if (trimmed.StartsWith("Code: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Code = TECast<uint32_t>(trimmed.Substr(6).ToInt());
                                                 }
                                                 else if (trimmed.StartsWith("Remappable: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.IsRemappable = trimmed.Contains("true");
                                                 }
                                                 else if (trimmed.StartsWith("ScaleNegate: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Modifier.ScaleNegate = trimmed.Contains("true");
                                                 }
                                                 else if (trimmed.StartsWith("Multiplier: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Modifier.Multiplier = trimmed.Substr(12).ToFloat();
                                                 }
                                                 else if (trimmed.StartsWith("Deadzone: ") && hasCurrentMapping)
                                                 {
                                                     currentMapping.Modifier.Deadzone = trimmed.Substr(10).ToFloat();
                                                 }
                                                 return true;
                                             });

    if (hasCurrentMapping)
    {
        Mappings.Add(currentMapping);
    }

    return success;
}
