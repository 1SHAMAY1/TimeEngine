#include "PreRequisites.h"
#include "TilemapFunctionLibrary.hpp"
#include "TilemapComponent.hpp"
#include "SceneManager.hpp"
#include "Scene.hpp"
#include "EntityManager.hpp"
#include "Reflection/TEReflection.hpp"
#include "TScriptValue.hpp"

// ── Declarative Function Auto-Registrations via TE_FUNCTION ──────────────────
TE_FUNCTION("Tilemap.SetTile", &TilemapFunctionLibrary::SetTile)
TE_FUNCTION("Tilemap.GetTile", &TilemapFunctionLibrary::GetTile)
TE_FUNCTION("Tilemap.FillRect", &TilemapFunctionLibrary::FillRect)
TE_FUNCTION("Tilemap.FloodFill", &TilemapFunctionLibrary::FloodFill)
TE_FUNCTION("Tilemap.ClearTile", &TilemapFunctionLibrary::ClearTile)
TE_FUNCTION("Tilemap.ClearAll", &TilemapFunctionLibrary::ClearAll)
TE_FUNCTION("Tilemap.AddLayer", &TilemapFunctionLibrary::AddLayer)
TE_FUNCTION("Tilemap.GetLayerCount", &TilemapFunctionLibrary::GetLayerCount)

static TilemapComponent *GetTilemapComp(uint32_t entityID)
{
    auto scene = SceneManager::Get().GetActiveScene();
    if (!scene)
        return nullptr;

    EntityManager &em = scene->GetEntityManager();
    Entity e(static_cast<EntityID>(entityID), &em);
    if (!e.IsValid())
        return nullptr;

    return e.GetComponent<TilemapComponent>();
}

void TilemapFunctionLibrary::SetTile(uint32_t entityID, int layerIndex, int x, int y, int tileID)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        tm->SetTileOnLayer(TECast<size_t>(Max(0, layerIndex)), x, y, tileID);
    }
}

int TilemapFunctionLibrary::GetTile(uint32_t entityID, int layerIndex, int x, int y)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        return tm->GetTileOnLayer(TECast<size_t>(Max(0, layerIndex)), x, y).TileID;
    }
    return -1;
}

void TilemapFunctionLibrary::FillRect(uint32_t entityID, int layerIndex, int x0, int y0, int x1, int y1, int tileID)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        tm->FillRect(TECast<size_t>(Max(0, layerIndex)), x0, y0, x1, y1, tileID);
    }
}

void TilemapFunctionLibrary::FloodFill(uint32_t entityID, int layerIndex, int startX, int startY, int newTileID)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        tm->FloodFill(TECast<size_t>(Max(0, layerIndex)), startX, startY, newTileID);
    }
}

void TilemapFunctionLibrary::ClearTile(uint32_t entityID, int layerIndex, int x, int y)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        tm->ClearTileOnLayer(TECast<size_t>(Max(0, layerIndex)), x, y);
    }
}

void TilemapFunctionLibrary::ClearAll(uint32_t entityID)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        tm->ClearAll();
    }
}

int TilemapFunctionLibrary::AddLayer(uint32_t entityID, const TEString &layerName, int zIndex)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        return tm->AddLayer(layerName, zIndex);
    }
    return -1;
}

int TilemapFunctionLibrary::GetLayerCount(uint32_t entityID)
{
    auto *tm = GetTilemapComp(entityID);
    if (tm)
    {
        return static_cast<int>(tm->GetLayerCount());
    }
    return 0;
}
