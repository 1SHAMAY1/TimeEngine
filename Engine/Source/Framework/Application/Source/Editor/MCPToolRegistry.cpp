#include "PreRequisites.h"
#include "MCPToolRegistry.hpp"

TEMutex &MCPToolRegistry::GetMutex()
{
    static TEMutex s_Mutex;
    return s_Mutex;
}

TEMap<TEString, MCPToolDefinition> &MCPToolRegistry::GetToolsMap()
{
    static TEMap<TEString, MCPToolDefinition> s_Map;
    return s_Map;
}

TEArray<MCPToolDefinition> &MCPToolRegistry::GetToolsList()
{
    static TEArray<MCPToolDefinition> s_List;
    return s_List;
}

void MCPToolRegistry::RegisterTool(const MCPToolDefinition &tool)
{
    TELockGuard<TEMutex> lock(GetMutex());
    auto &map = GetToolsMap();
    if (!map.Contains(tool.Name))
    {
        GetToolsList().Add(tool);
        map[tool.Name] = tool;
    }
    else
    {
        map[tool.Name] = tool;
        for (auto &t : GetToolsList())
        {
            if (t.Name == tool.Name)
            {
                t = tool;
                break;
            }
        }
    }
}

void MCPToolRegistry::UnregisterTool(const TEString &toolName)
{
    TELockGuard<TEMutex> lock(GetMutex());
    GetToolsMap().Remove(toolName);
    auto &list = GetToolsList();
    for (size_t i = 0; i < list.Num(); ++i)
    {
        if (list[i].Name == toolName)
        {
            list.RemoveAt(i);
            break;
        }
    }
}

void MCPToolRegistry::Clear()
{
    TELockGuard<TEMutex> lock(GetMutex());
    GetToolsMap().Clear();
    GetToolsList().Clear();
}

const TEArray<MCPToolDefinition> &MCPToolRegistry::GetTools()
{
    TELockGuard<TEMutex> lock(GetMutex());
    return GetToolsList();
}

bool MCPToolRegistry::ExecuteTool(const TEString &toolName, const TEString &paramsJson, TEString &outResult)
{
    TELockGuard<TEMutex> lock(GetMutex());
    auto &map = GetToolsMap();
    if (map.Contains(toolName))
    {
        const auto &def = map[toolName];
        if (def.Handler)
        {
            outResult = def.Handler(paramsJson);
            return true;
        }
    }
    return false;
}
