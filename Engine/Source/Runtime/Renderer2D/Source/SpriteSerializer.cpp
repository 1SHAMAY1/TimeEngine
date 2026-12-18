#include "PreRequisites.h"
#include "SpriteSerializer.hpp"
#include "Log.h"
#include "Project/Project.hpp"
#include "Utils/TEFileSystem.hpp"

SpriteSerializer::SpriteSerializer(const TERef<Sprite> &sprite) : m_Sprite(sprite) {}

bool SpriteSerializer::Serialize(const TEString &filepath)
{
    if (!m_Sprite)
        return false;

    TEString content = "Sprite: " + m_Sprite->GetName() + "\n";
    content += "TexturePath: " + m_Sprite->GetTexturePath() + "\n";

    float u0, v0, u1, v1;
    m_Sprite->GetUVs(u0, v0, u1, v1);
    content += "UVs: " + TEString::FromFloat(u0) + " " + TEString::FromFloat(v0) + " " + TEString::FromFloat(u1) + " " +
               TEString::FromFloat(v1) + "\n";

    float px, py;
    m_Sprite->GetPivot(px, py);
    content += "Pivot: " + TEString::FromFloat(px) + " " + TEString::FromFloat(py) + "\n";

    content += "PixelsPerUnit: " + TEString::FromFloat(m_Sprite->GetPixelsPerUnit()) + "\n";

    const auto &pts = m_Sprite->GetCustomColliderPoints();
    content += "ColliderPoints: " + TEString::FromInt64(static_cast<int64_t>(pts.Num()));
    for (const auto &pt : pts)
    {
        content += " " + TEString::FromFloat(pt.x) + " " + TEString::FromFloat(pt.y);
    }
    content += "\n";

    return TEFileSystem::WriteAllText(filepath, content);
}

bool SpriteSerializer::Deserialize(const TEString &filepath)
{
    if (!m_Sprite)
        return false;

    if (!TEFileSystem::Exists(filepath))
        return false;

    bool success = TEFileSystem::ForEachLine(
        filepath,
        [this, &filepath](const TEString &line)
        {
            if (line.StartsWith("Sprite: "))
            {
                m_Sprite->SetName(line.Mid(8).Trim());
            }
            else if (line.StartsWith("TexturePath: "))
            {
                TEString texPath = line.Mid(13).Trim();
                if (!texPath.IsEmpty())
                {
                    TEString resolvedPath = texPath.LexicallyNormal();
                    if (!TEFileSystem::Exists(resolvedPath))
                    {
                        // 1. Check relative to .tesprite file directory
                        TEString parentRel = (filepath.GetParentPath() / texPath).LexicallyNormal();
                        if (TEFileSystem::Exists(parentRel))
                        {
                            resolvedPath = parentRel;
                        }
                        else
                        {
                            // 2. Check filename in same directory as .tesprite
                            TEString fileInSameDir =
                                (filepath.GetParentPath() / texPath.GetFilename()).LexicallyNormal();
                            if (TEFileSystem::Exists(fileInSameDir))
                            {
                                resolvedPath = fileInSameDir;
                            }
                            else if (Project::GetActive())
                            {
                                // 3. Check relative to active project Asset Directory
                                TEString assetDirRel = (Project::GetAssetDirectory() / texPath).LexicallyNormal();
                                if (TEFileSystem::Exists(assetDirRel))
                                {
                                    resolvedPath = assetDirRel;
                                }
                            }
                        }
                    }
                    m_Sprite->SetTexturePath(resolvedPath);
                }
            }
            else if (line.StartsWith("UVs: "))
            {
                TEArray<TEString> parts = line.Mid(5).Split(' ');
                if (parts.Num() >= 4)
                {
                    float u0 = parts[0].ToFloat();
                    float v0 = parts[1].ToFloat();
                    float u1 = parts[2].ToFloat();
                    float v1 = parts[3].ToFloat();
                    m_Sprite->SetUVs(u0, v0, u1, v1);
                }
            }
            else if (line.StartsWith("Pivot: "))
            {
                TEArray<TEString> parts = line.Mid(7).Split(' ');
                if (parts.Num() >= 2)
                {
                    float px = parts[0].ToFloat();
                    float py = parts[1].ToFloat();
                    m_Sprite->SetPivot(px, py);
                }
            }
            else if (line.StartsWith("PixelsPerUnit: "))
            {
                float ppu = line.Mid(15).Trim().ToFloat();
                m_Sprite->SetPixelsPerUnit(ppu);
            }
            else if (line.StartsWith("ColliderPoints: "))
            {
                TEArray<TEString> parts = line.Mid(16).Split(' ');
                if (parts.Num() >= 1)
                {
                    size_t count = static_cast<size_t>(parts[0].ToUInt64());
                    TEArray<TEVector2> pts;
                    size_t idx = 1;
                    for (size_t i = 0; i < count && idx + 1 < parts.Num(); ++i)
                    {
                        float x = parts[idx++].ToFloat();
                        float y = parts[idx++].ToFloat();
                        pts.Add({x, y});
                    }
                    m_Sprite->SetCustomColliderPoints(pts);
                }
            }
            return true;
        });

    if (success)
    {
        TE_CORE_INFO("SpriteSerializer: Deserialized sprite '", m_Sprite->GetName(), "' from '", filepath,
                     "' -> Texture: '", m_Sprite->GetTexturePath(), "'");
    }
    return success;
}
