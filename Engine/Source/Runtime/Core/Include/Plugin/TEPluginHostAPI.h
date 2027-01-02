#pragma once

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C"
{
#endif

#define TE_PLUGIN_API_VERSION 1u

    typedef uint64_t TEEntityID_C;
    typedef uint32_t TEComponentID_C;
    typedef uint64_t TEAssetHandle_C;

    typedef enum TEPluginLogLevel_C
    {
        TE_LOG_INFO = 0,
        TE_LOG_WARN = 1,
        TE_LOG_ERROR = 2
    } TEPluginLogLevel_C;

    typedef struct TEComponentDesc_C
    {
        const char *StableName;
        size_t SizeBytes;
        size_t AlignmentBytes;
        uint32_t Flags;
        const void *UserData;
        void (*ConstructFn)(void *dest, const void *userData);
        void (*CopyConstructFn)(void *dest, const void *src, const void *userData);
        void (*MoveConstructFn)(void *dest, void *src, const void *userData);
        void (*DestructFn)(void *dest, const void *userData);
    } TEComponentDesc_C;

    // Version-stamped C-ABI host table passed into TE_PluginInit.
    typedef struct TEPluginHostAPI
    {
        uint32_t ApiVersion;
        uint32_t StructSize;
        const char *EngineVersion;

        // Logging
        void (*Log)(int level, const char *message);

        // Component & Reflection Registration
        TEComponentID_C (*InternComponentID)(const char *stableName, uint64_t nameHash);
        void (*UnregisterPluginOwner)(const char *pluginName);

        // Entity / Component Raw Access (EntityManager passed as opaque void*)
        TEEntityID_C (*CreateEntity)(void *entityManager);
        void (*DestroyEntity)(void *entityManager, TEEntityID_C entity);
        int (*IsEntityValid)(const void *entityManager, TEEntityID_C entity);
        void *(*GetComponentRaw)(void *entityManager, TEEntityID_C entity, TEComponentID_C compID);
        void *(*AddComponentRaw)(void *entityManager, TEEntityID_C entity, TEComponentID_C compID);
        void (*RemoveComponentRaw)(void *entityManager, TEEntityID_C entity, TEComponentID_C compID);

        // Schema registration
        int (*RegisterSchemaFromString)(const char *schemaText, const char *ownerPlugin);

        // Pure-ECS AssetWorld & AssetTypeRegistry
        uint64_t (*RegisterAssetType)(const char *typeName, const char *ownerPlugin, TEComponentID_C dataComponentID);
        void (*UnregisterAssetTypesByOwner)(const char *ownerPlugin);
        void *(*GetAssetDataRaw)(TEAssetHandle_C handle, TEComponentID_C compID);

        // Host utilities
        const char *(*GetProjectDir)(void);
    } TEPluginHostAPI;

    // Standard C-ABI entrypoints exported by every native TimeEngine plugin.
    typedef int (*TE_PluginInitFn)(const TEPluginHostAPI *host, uint32_t apiVersion);
    typedef void (*TE_PluginShutdownFn)(void);
    typedef void *(*TE_PluginGetInstanceFn)(void);

#ifdef __cplusplus
}
#endif
