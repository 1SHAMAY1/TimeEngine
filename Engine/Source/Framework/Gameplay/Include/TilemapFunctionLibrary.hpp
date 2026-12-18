#pragma once
#include "PreRequisites.h"
#include "TFunctionLibrary.hpp"
#include "MathUtils.hpp"

class TE_API TilemapFunctionLibrary : public TFunctionLibrary
{
public:
    inline static const TEString StaticClassName = "TilemapFunctionLibrary";

    // Reflection APIs
    static void SetTile(uint32_t entityID, int layerIndex, int x, int y, int tileID);
    static int GetTile(uint32_t entityID, int layerIndex, int x, int y);
    static void FillRect(uint32_t entityID, int layerIndex, int x0, int y0, int x1, int y1, int tileID);
    static void FloodFill(uint32_t entityID, int layerIndex, int startX, int startY, int newTileID);
    static void ClearTile(uint32_t entityID, int layerIndex, int x, int y);
    static void ClearAll(uint32_t entityID);
    static int AddLayer(uint32_t entityID, const TEString &layerName, int zIndex);
    static int GetLayerCount(uint32_t entityID);
};
