#pragma once

#include "PreRequisites.h"
#include "MathUtils.hpp"
#include "TEColor.hpp"
#include "Texture.hpp"
#include "Material.hpp"
#include "EngineTypes/TEArray.hpp"
#include "EngineTypes/TEFunction.hpp"

class Renderer2D;

enum class EShadingMode : uint8
{
    Lit = 0,
    Wireframe = 1,
    Unlit = 2
};

enum class ERenderLightType : uint8
{
    Point = 0,
    Spot = 1,
    Line = 2,
    Directional = 3
};

struct RenderLightData
{
    ERenderLightType Type = ERenderLightType::Point;
    TEVector Position = {0.0f, 0.0f, 0.0f};
    TEVector Direction = {0.0f, -1.0f, 0.0f};
    TEVector2 LineOffset = {0.0f, 2.0f};
    TEColor Color = TEColor::White();
    float32 Intensity = 1.0f;
    float32 Radius = 5.0f;
    float32 InnerAngle = 15.0f;
    float32 OuterAngle = 30.0f;
    float32 Width = 0.5f;
    float32 FalloffExponent = 2.0f;
    float32 RotationRadians = 0.0f;
};

struct RenderAmbientData
{
    TEColor SkyColor = TEColor(0.05f, 0.05f, 0.07f, 1.0f);
    TEColor HorizonColor = TEColor(0.12f, 0.12f, 0.15f, 1.0f);
    TEColor GroundColor = TEColor(0.04f, 0.03f, 0.02f, 1.0f);
    float32 Intensity = 1.0f;
    float32 HorizonHeight = 0.5f;
    float32 HorizonSpread = 0.2f;
};

struct RenderCameraData
{
    TEMatrix4 ViewMatrix = TEMatrix4(1.0f);
    TEMatrix4 ProjectionMatrix = TEMatrix4(1.0f);
    TEMatrix4 ViewProjection = TEMatrix4(1.0f);
    TEVector Position = {0.0f, 0.0f, 0.0f};
    float32 OrthographicSize = 5.0f;
    bool bPerspective = false;
};

enum class ERenderPacketKind : uint16
{
    SpriteQuad = 0,
    SubRectQuad = 1,
    TilemapChunk = 2,
    BoxShape = 3,
    CircleShape = 4,
    TriangleShape = 5,
    LineSegment = 6,
    Mesh3D = 7,
    CustomPluginBase = 1024
};

struct RenderPacket
{
    TEMatrix4 WorldTransform = TEMatrix4(1.0f);
    uint64 SortKey = 0;
    uint64 SourceEntity = 0;
    TERef<Texture> TextureRef;
    TERef<Material> MaterialRef;
    TEColor Color = TEColor::White();
    TEVector4 Params0 = {0.0f, 0.0f, 1.0f, 1.0f}; // UVRect / Triangle P0+P1 / Line P0+P1
    TEVector4 Params1 = {1.0f, 1.0f, 0.0f, 0.0f}; // Size / Radius+Thickness / Triangle P2
    ERenderPacketKind Kind = ERenderPacketKind::SpriteQuad;
    uint16 Flags = 0;
};

struct RenderFrameData
{
    RenderCameraData Camera;
    RenderAmbientData Ambient;
    EShadingMode ShadingMode = EShadingMode::Lit;
    bool HasAmbient = false;
    TEArray<RenderLightData> Lights;
    TEArray<RenderPacket> Packets;
    TEArray<TEFunction<void(Renderer2D *)>> CustomCallbacks;

    void Clear()
    {
        ShadingMode = EShadingMode::Lit;
        HasAmbient = false;
        Lights.Clear();
        Packets.Clear();
        CustomCallbacks.Clear();
    }
};
