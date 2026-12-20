#pragma once
#include "ComponentRegistry.hpp"
#include "TComponent.hpp"
#include "Renderer2D.hpp"
#include "TEColor.hpp"
#include "MathUtils.hpp"

enum class TELightType
{
    Point = 0,
    Spot = 1,
    Line = 2
};

class TE_API LightComponent : public TComponent
{
public:
    GENERATED_BODY(LightComponent)

    TE_PROPERTY(float, Intensity, "Intensity", 1.0f, Intensity, Intensity)
    TE_PROPERTY(TEColor, Color, "Color", TEColor::White())
    TE_PROPERTY(float, Radius, "Radius", 5.0f)
    TE_PROPERTY(float, InnerAngle, "Inner Angle", 15.0f)
    TE_PROPERTY(float, OuterAngle, "Outer Angle", 30.0f)
    TE_PROPERTY(TEVector2, Direction, "Direction", TEVector2(0.0f, -1.0f))
    TE_PROPERTY(TEVector2, LineOffset, "Line Offset", TEVector2(0.0f, 2.0f))
    TE_PROPERTY(float, Width, "Width", 0.5f)
    TE_PROPERTY(float, FalloffExponent, "Falloff Exponent", 2.0f)

    TELightType Type = TELightType::Point;

    LightComponent() = default;
    virtual ~LightComponent() = default;

    virtual TEString GetClassName() const override { return StaticClassName; }

    virtual void OnRender(class Renderer2D *renderer, const TEMatrix4 &worldModel,
                          const TERef<class Material> &material) const override
    {
        if (renderer)
        {
            TEVector2 pos = {worldModel.m[3][0], worldModel.m[3][1]};
            float rot = Atan2(worldModel.m[0][1], worldModel.m[0][0]);
            renderer->DrawLight(*this, pos, rot);
        }
    }

    bool ContainsPoint(const TEMatrix4 &worldModel, const TEVector2 &point) const override
    {
        TEVector2 pos = {worldModel.m[3][0], worldModel.m[3][1]};
        float clickRadius = 0.5f;
        float dx = point.x - pos.x, dy = point.y - pos.y;
        return (dx * dx + dy * dy) <= clickRadius * clickRadius;
    }
};

#ifdef TE_EDITOR
TE_REGISTER_ENUM(TELightType, {"Point", TELightType::Point}, {"Spot", TELightType::Spot}, {"Line", TELightType::Line})

TE_REGISTER_COMPONENT(LightComponent, "Light Component")
TE_REGISTER_PROPERTY(LightComponent, TELightType, Type, "Light Type")
TE_REGISTER_PROPERTY(LightComponent, float, Intensity, "Intensity")
TE_REGISTER_PROPERTY(LightComponent, TEColor, Color, "Color")

TE_REGISTER_PROPERTY(LightComponent, float, Radius, "Radius",
                         [](void *inst)
                         {
                             return ((LightComponent *)inst)->Type == TELightType::Point ||
                                    ((LightComponent *)inst)->Type == TELightType::Spot;
                         })
TE_REGISTER_PROPERTY(LightComponent, float, FalloffExponent, "Falloff Exponent",
                         [](void *inst) { return ((LightComponent *)inst)->Type != TELightType::Line; })

TE_REGISTER_PROPERTY(LightComponent, float, InnerAngle, "Inner Angle",
                         [](void *inst) { return ((LightComponent *)inst)->Type == TELightType::Spot; })
TE_REGISTER_PROPERTY(LightComponent, float, OuterAngle, "Outer Angle",
                         [](void *inst) { return ((LightComponent *)inst)->Type == TELightType::Spot; })
TE_REGISTER_PROPERTY(LightComponent, TEVector2, Direction, "Direction",
                         [](void *inst) { return ((LightComponent *)inst)->Type == TELightType::Spot; })

TE_REGISTER_PROPERTY(LightComponent, TEVector2, LineOffset, "Line Offset",
                         [](void *inst) { return ((LightComponent *)inst)->Type == TELightType::Line; })
TE_REGISTER_PROPERTY(LightComponent, float, Width, "Width",
                         [](void *inst) { return ((LightComponent *)inst)->Type == TELightType::Line; })

// Entity presets registered here - no need to touch EditorLayer.cpp for new light types
TE_REGISTER_PRESET(PointLight, "Point Light", "Lights",
                  ([](EntityID id, EntityManager *em) { em->AddComponent<LightComponent>(id); }))
TE_REGISTER_PRESET(SpotLight, "Spot Light", "Lights",
                  (
                      [](EntityID id, EntityManager *em)
                      {
                          auto *l = em->AddComponent<LightComponent>(id);
                          if (l)
                              l->Type = TELightType::Spot;
                      }))
TE_REGISTER_PRESET(LineLight, "Line Light", "Lights",
                  (
                      [](EntityID id, EntityManager *em)
                      {
                          auto *l = em->AddComponent<LightComponent>(id);
                          if (l)
                              l->Type = TELightType::Line;
                      }))
#endif
