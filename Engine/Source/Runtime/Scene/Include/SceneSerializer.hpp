#pragma once
#include "Scene.hpp"

class TE_API SceneSerializer
{
public:
    SceneSerializer(const TERef<Scene> &scene);

    bool Serialize(const TEString &filepath);
    bool Deserialize(const TEString &filepath);
    bool DeserializeInto(const TEString &filepath, EntityID parentEntity, TEArray<EntityID> &outSpawnedRoots,
                         TEArray<EntityID> &outAllSpawnedEntities);

    bool SerializeToString(TEString &outString);
    bool DeserializeFromString(const TEString &inString);

    static bool SerializeEntityToString(Scene *scene, Entity entity, TEString &outString);
    static Entity DeserializeEntityFromString(Scene *scene, const TEString &inString, EntityID preferredID = 0);

private:
    TERef<Scene> m_Scene;
};
