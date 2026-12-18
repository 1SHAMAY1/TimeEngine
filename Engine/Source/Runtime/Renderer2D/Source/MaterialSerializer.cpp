#include "PreRequisites.h"
#include "MaterialSerializer.hpp"
#include "Log.h"
#include "Utils/TEFileSystem.hpp"

MaterialSerializer::MaterialSerializer(const TERef<Material> &material) : m_Material(material) {}

bool MaterialSerializer::Serialize(const TEString &filepath)
{
    TEString content;
    
    // 1. Script Section
    content += "---BeginTScript---\n";
    content += "material \"" + m_Material->GetName() + "\" {\n";
    auto matColor = m_Material->GetColor().GetValue();
    content += "    color = [" + TEString::FromFloat(matColor.r) + ", " + TEString::FromFloat(matColor.g) + ", " +
               TEString::FromFloat(matColor.b) + ", " + TEString::FromFloat(matColor.a) + "]\n";
    
    for (const auto &node : m_Material->GetPassStack())
    {
        content += "    pass \"" + node.Name + "\" {\n";
        content += "        type = " + TEString::FromInt64((int64_t)node.Type) + "\n";
        content += "        enabled = " + TEString(node.Enabled ? "true" : "false") + "\n";
        if (!node.TexturePath.IsEmpty())
            content += "        texture = \"" + node.TexturePath + "\"\n";
        content += "        color = [" + TEString::FromFloat(node.Color.x) + ", " + TEString::FromFloat(node.Color.y) + ", " +
                   TEString::FromFloat(node.Color.z) + ", " + TEString::FromFloat(node.Color.w) + "]\n";
        content += "        roughness = " + TEString::FromFloat(node.FloatVal1) + "\n";
        content += "        metallic = " + TEString::FromFloat(node.FloatVal2) + "\n";
        content += "        blend = " + TEString::FromInt64((int64_t)node.BlendMode) + "\n";
        content += "    }\n";
    }
    content += "}\n";
    content += "---EndTScript---\n\n";

    // 2. Metadata Section (with Node Locations)
    content += "---BeginMetadata---\n";
    content += "Material: " + m_Material->GetName() + "\n";

    auto color = m_Material->GetColor().GetValue();
    content += "Color: " + TEString::FromFloat(color.r) + " " + TEString::FromFloat(color.g) + " " +
               TEString::FromFloat(color.b) + " " + TEString::FromFloat(color.a) + "\n";

    const auto &stack = m_Material->GetPassStack();
    content += "PassStackCount: " + TEString::FromInt64((int64_t)stack.Num()) + "\n";
    for (const auto &node : stack)
    {
        content += "Node: " + node.Name + "|" + TEString::FromInt64((int64_t)node.Type) + "|" +
                   (node.Enabled ? "1" : "0") + "|" + node.TexturePath + "|" +
                   TEString::FromFloat(node.Color.x) + " " + TEString::FromFloat(node.Color.y) + " " +
                   TEString::FromFloat(node.Color.z) + " " + TEString::FromFloat(node.Color.w) + "|" +
                   TEString::FromFloat(node.FloatVal1) + "|" + TEString::FromFloat(node.FloatVal2) + "|" +
                   TEString::FromFloat(node.FloatVal3) + "|" + TEString::FromFloat(node.FloatVal4) + "|" +
                   TEString::FromInt64((int64_t)node.BlendMode) + "|" +
                   TEString::FromInt64((int64_t)node.TargetQueueIndex) + "|" + node.QueueName + "|" +
                   TEString::FromFloat(node.Position.x) + " " + TEString::FromFloat(node.Position.y) + "|" +
                   TEString::FromFloat(node.Size.x) + " " + TEString::FromFloat(node.Size.y) + "\n";
    }
    content += "---EndMetadata---\n";

    return TEFileSystem::WriteAllText(filepath, content);
}

bool MaterialSerializer::Deserialize(const TEString &filepath)
{
    auto &stack = m_Material->GetPassStack();
    stack.Empty();

    if (!TEFileSystem::Exists(filepath))
        return false;

    float currentAutoX = 60.0f;
    float currentAutoY = 100.0f;

    TEFileSystem::ForEachLine(filepath,
                              [&](const TEString &line) -> bool
                              {
                                  if (line.StartsWith("Material: "))
                                  {
                                      m_Material->SetName(line.Substr(10));
                                  }
                                  else if (line.StartsWith("Color: "))
                                  {
                                      TEArray<TEString> colorParts = line.Substr(7).Split(' ');
                                      float r = colorParts.Num() > 0 ? colorParts[0].ToFloat() : 0.0f;
                                      float g = colorParts.Num() > 1 ? colorParts[1].ToFloat() : 0.0f;
                                      float b = colorParts.Num() > 2 ? colorParts[2].ToFloat() : 0.0f;
                                      float a = colorParts.Num() > 3 ? colorParts[3].ToFloat() : 1.0f;
                                      m_Material->SetColor(TEColor(r, g, b, a));
                                  }
                                  else if (line.StartsWith("Node: "))
                                  {
                                      TEString content = line.Substr(6);
                                      TEArray<TEString> parts = content.Split('|');

                                      if (parts.Num() >= 10)
                                      {
                                          MaterialPassNode node;
                                          node.Name = parts[0];
                                          node.Type = (MaterialPassNodeType)parts[1].ToInt64();
                                          node.Enabled = (parts[2].ToInt64() != 0);
                                          node.TexturePath = parts[3];
                                          if (!node.TexturePath.IsEmpty() && TEFileSystem::Exists(node.TexturePath))
                                          {
                                              node.TextureRef = CreateRef<Texture>(node.TexturePath);
                                          }

                                          TEArray<TEString> colorParts = parts[4].Split(' ');
                                          node.Color.x = colorParts.Num() > 0 ? colorParts[0].ToFloat() : 0.0f;
                                          node.Color.y = colorParts.Num() > 1 ? colorParts[1].ToFloat() : 0.0f;
                                          node.Color.z = colorParts.Num() > 2 ? colorParts[2].ToFloat() : 0.0f;
                                          node.Color.w = colorParts.Num() > 3 ? colorParts[3].ToFloat() : 1.0f;

                                          node.FloatVal1 = parts[5].ToFloat();
                                          node.FloatVal2 = parts[6].ToFloat();
                                          node.FloatVal3 = parts[7].ToFloat();
                                          node.FloatVal4 = parts[8].ToFloat();
                                          node.BlendMode = (int)parts[9].ToInt64();

                                          if (parts.Num() >= 12)
                                          {
                                              node.TargetQueueIndex = (int)parts[10].ToInt64();
                                              node.QueueName = parts[11];
                                          }

                                          // Read Position (PosX PosY)
                                          if (parts.Num() >= 13)
                                          {
                                              TEArray<TEString> posParts = parts[12].Split(' ');
                                              if (posParts.Num() >= 2)
                                              {
                                                  node.Position.x = posParts[0].ToFloat();
                                                  node.Position.y = posParts[1].ToFloat();
                                              }
                                          }

                                          // Read Size (SizeX SizeY)
                                          if (parts.Num() >= 14)
                                          {
                                              TEArray<TEString> sizeParts = parts[13].Split(' ');
                                              if (sizeParts.Num() >= 2)
                                              {
                                                  node.Size.x = sizeParts[0].ToFloat();
                                                  node.Size.y = sizeParts[1].ToFloat();
                                              }
                                          }

                                          // Auto-layout fallback if position was never set
                                          if (node.Position.x == 0.0f && node.Position.y == 0.0f)
                                          {
                                              node.Position = TEVector2(currentAutoX, currentAutoY);
                                              currentAutoX += 240.0f;
                                          }

                                          stack.Add(node);
                                      }
                                  }
                                  return true;
                              });

    if (stack.IsEmpty())
    {
        // Re-add default nodes if none deserialized
        MaterialPassNode baseNode;
        baseNode.Name = "Base Surface Slab";
        baseNode.Type = MaterialPassNodeType::BaseSurfaceSlab;
        baseNode.Enabled = true;
        stack.Add(baseNode);
    }

    return true;
}
