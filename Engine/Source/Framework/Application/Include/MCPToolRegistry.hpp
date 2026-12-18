#pragma once

#include "PreRequisites.h"
#include "GameplayUtils.hpp"
#include "EngineTypes/TEFunction.hpp"
#include "Threading/Threading.hpp"

struct TE_API MCPToolDefinition
{
    TEString Name;
    TEString Description;
    TEString InputSchemaJson;
    TEFunction<TEString(const TEString &paramsJson)> Handler;
};

class TE_API MCPToolRegistry
{
public:
    static void RegisterTool(const MCPToolDefinition &tool);
    static void UnregisterTool(const TEString &toolName);
    static void Clear();
    static const TEArray<MCPToolDefinition> &GetTools();
    static bool ExecuteTool(const TEString &toolName, const TEString &paramsJson, TEString &outResult);

private:
    static TEMutex &GetMutex();
    static TEMap<TEString, MCPToolDefinition> &GetToolsMap();
    static TEArray<MCPToolDefinition> &GetToolsList();
};

#define TE_REGISTER_MCP_TOOL(name, description, schemaJson, handlerFn)                                                 \
    namespace                                                                                                          \
    {                                                                                                                  \
    struct MCPToolAutoReg_##name                                                                                       \
    {                                                                                                                  \
        MCPToolAutoReg_##name() { MCPToolRegistry::RegisterTool({#name, description, schemaJson, handlerFn}); }        \
    } s_MCPToolAutoReg_##name;                                                                                         \
    }
