#include "PreRequisites.h"
#include "TopDownGameManager.hpp"
#include "TopDownAudio.hpp"
#include "SceneManager.hpp"
#include "GameplayUtils.hpp"
#include "Log.h"

Entity TopDownGameManager::CreateObstacle(const TEString &name, const TEVector2 &position, const TEVector2 &size, const TEColor &color)
{
    if (!m_Scene)
        return Entity();

    Entity obsEntity = m_Scene->CreateEntity(name);
    
    // 1. Add all components to establish the final archetype
    obsEntity.AddComponent<SpriteComponent>(nullptr, color);

    auto *rb = obsEntity.AddComponent<RigidBody2DComponent>();
    if (rb)
    {
        rb->SetRigidBodyType(ERigidBodyType2D::Static);
        rb->GetInternalBody().Position = position;
        rb->GetInternalBody().IsStatic = true;
    }

    auto *box = obsEntity.AddComponent<BoxColliderComponent>();
    if (box)
    {
        box->Size = size;
        box->isStatic = true;
    }

    // 2. Set TransformComponent in final archetype storage
    auto *tc = obsEntity.GetComponent<TransformComponent>();
    if (tc)
    {
        tc->Transform.Position = {position.x, position.y, 0.0f};
        tc->Transform.Scale = {size.x, size.y, 1.0f};
    }

    return obsEntity;
}

void TopDownGameManager::BuildArena()
{
    TE_CORE_INFO("[TopDownGameManager] Constructing Expanded 2400x1400 Arena Floor, Walls & Obstacles...");

    TEVector2 arenaSize = m_Asset ? m_Asset->GetArenaSize() : TEVector2(2400.0f, 1400.0f);

    // 1. Arena Floor Background Entity
    if (m_Scene)
    {
        Entity floor = m_Scene->CreateEntity("Arena_Floor");
        floor.AddComponent<SpriteComponent>(nullptr, TEColor(0.08f, 0.10f, 0.14f, 1.0f));
        auto *floorTransform = floor.GetComponent<TransformComponent>();
        if (floorTransform)
        {
            floorTransform->Transform.Position = {0.0f, 0.0f, -0.1f};
            floorTransform->Transform.Scale = {arenaSize.x, arenaSize.y, 1.0f};
        }
    }

    TEColor wallColor(0.22f, 0.30f, 0.48f, 1.0f);       // Steel slate blue
    TEColor pillarRed(0.80f, 0.22f, 0.22f, 1.0f);       // Red pillar
    TEColor pillarGreen(0.22f, 0.78f, 0.32f, 1.0f);     // Green pillar
    TEColor centerObstacle(0.65f, 0.38f, 0.88f, 1.0f);  // Purple center crate

    float halfW = arenaSize.x * 0.5f;
    float halfH = arenaSize.y * 0.5f;

    // 2. Outer Bounds Walls
    CreateObstacle("Wall_Top",    {0.0f,  halfH}, {arenaSize.x, 40.0f}, wallColor);
    CreateObstacle("Wall_Bottom", {0.0f, -halfH}, {arenaSize.x, 40.0f}, wallColor);
    CreateObstacle("Wall_Left",   {-halfW, 0.0f}, {40.0f, arenaSize.y + 40.0f}, wallColor);
    CreateObstacle("Wall_Right",  { halfW, 0.0f}, {40.0f, arenaSize.y + 40.0f}, wallColor);

    // 3. Interior Obstacle Pillars across the large arena
    CreateObstacle("Pillar_NW", {-600.0f,  300.0f}, {120.0f, 120.0f}, pillarRed);
    CreateObstacle("Pillar_SE", { 600.0f, -300.0f}, {120.0f, 120.0f}, pillarRed);
    CreateObstacle("Pillar_SW", {-600.0f, -300.0f}, {100.0f, 100.0f}, pillarGreen);
    CreateObstacle("Pillar_NE", { 600.0f,  300.0f}, {100.0f, 100.0f}, pillarGreen);

    // 4. Center Landmark Crates
    CreateObstacle("Center_Box_1", {-180.0f, 0.0f}, {90.0f, 90.0f}, centerObstacle);
    CreateObstacle("Center_Box_2", { 180.0f, 0.0f}, {90.0f, 90.0f}, centerObstacle);
}

void TopDownGameManager::SpawnCollectibles()
{
    if (!m_Scene)
        return;

    m_CollectibleEntities.Clear();

    // Spawn 8 Energy Shards across the 2400x1400 arena
    TEFixedArray<TEVector2, 8> shardPositions = {
        TEVector2(-400.0f,  200.0f),
        TEVector2( 400.0f,  200.0f),
        TEVector2(-400.0f, -200.0f),
        TEVector2( 400.0f, -200.0f),
        TEVector2(   0.0f,  450.0f),
        TEVector2(   0.0f, -450.0f),
        TEVector2(-900.0f,    0.0f),
        TEVector2( 900.0f,    0.0f)
    };

    TEColor shardColor = m_CollectibleAsset ? m_CollectibleAsset->GetColor() : TEColor(0.95f, 0.85f, 0.2f, 1.0f);

    for (size_t i = 0; i < shardPositions.Num(); ++i)
    {
        Entity shard = m_Scene->CreateEntity("EnergyShard_" + TEString::FromInt((int)i));
        shard.AddComponent<SpriteComponent>(nullptr, shardColor);

        auto *box = shard.AddComponent<BoxColliderComponent>();
        if (box)
        {
            box->Size = {32.0f, 32.0f};
            box->isStatic = true;
        }

        auto *tc = shard.GetComponent<TransformComponent>();
        if (tc)
        {
            tc->Transform.Position = {shardPositions[i].x, shardPositions[i].y, 0.0f};
            tc->Transform.Scale = {28.0f, 28.0f, 1.0f};
        }

        m_CollectibleEntities.Add(shard);
    }
}

void TopDownGameManager::SpawnHazards()
{
    if (!m_Scene)
        return;

    m_HazardEntities.Clear();

    // Spawn 4 Hazard Pylons with AudioSource2DComponent
    TEFixedArray<TEVector2, 4> hazardPositions = {
        TEVector2(-250.0f,  400.0f),
        TEVector2( 250.0f,  400.0f),
        TEVector2(-250.0f, -400.0f),
        TEVector2( 250.0f, -400.0f)
    };

    TEColor hazardColor = m_HazardAsset ? m_HazardAsset->GetColor() : TEColor(0.9f, 0.2f, 0.2f, 1.0f);

    for (size_t i = 0; i < hazardPositions.Num(); ++i)
    {
        Entity hazard = m_Scene->CreateEntity("HazardPylon_" + TEString::FromInt((int)i));
        hazard.AddComponent<SpriteComponent>(nullptr, hazardColor);

        auto *audioSrc = hazard.AddComponent<AudioSource2DComponent>();
        if (audioSrc)
        {
            audioSrc->Spatial = true;
            audioSrc->MinDistance = 50.0f;
            audioSrc->MaxDistance = 500.0f;
            audioSrc->Volume = 0.6f;
        }

        auto *box = hazard.AddComponent<BoxColliderComponent>();
        if (box)
        {
            box->Size = {44.0f, 44.0f};
            box->isStatic = true;
        }

        auto *tc = hazard.GetComponent<TransformComponent>();
        if (tc)
        {
            tc->Transform.Position = {hazardPositions[i].x, hazardPositions[i].y, 0.0f};
            tc->Transform.Scale = {44.0f, 44.0f, 1.0f};
        }

        m_HazardEntities.Add(hazard);
    }
}

void TopDownGameManager::SpawnPlayer()
{
    m_Player.Position = {0.0f, -250.0f};
    m_Player.Size = m_PlayerAsset ? m_PlayerAsset->GetColliderSize() : TEVector2(48.0f, 48.0f);
    m_Player.SetAsset(m_PlayerAsset);

    if (m_Scene)
    {
        m_PlayerEntity = m_Scene->CreateEntity("Player");
        m_PlayerEntity.AddComponent<SpriteComponent>(nullptr, TEColor(0.2f, 0.8f, 1.0f, 1.0f));

        // Attach AudioListenerComponent for automatic 2D spatial audio sync
        m_PlayerEntity.AddComponent<AudioListenerComponent>();

        // Attach PlayerCameraComponent for zoomed smooth camera tracking
        auto *cam = m_PlayerEntity.AddComponent<PlayerCameraComponent>();
        if (cam)
        {
            cam->bFollowOwner = true;
            cam->SmoothSpeed = 8.0f;
            cam->OrthographicSize = 6.0f;
            cam->bClampToBounds = true;
            cam->MinBounds = {-1150.0f, -650.0f};
            cam->MaxBounds = { 1150.0f,  650.0f};
        }

        auto *rb = m_PlayerEntity.AddComponent<RigidBody2DComponent>();
        if (rb)
        {
            rb->SetRigidBodyType(ERigidBodyType2D::Dynamic);
            rb->GravityScale = 0.0f; // 2D Top-down zero gravity
            rb->FixedRotation = true;
            rb->LinearDamping = 2.0f;
            rb->GetInternalBody().Position = m_Player.Position;
        }

        auto *box = m_PlayerEntity.AddComponent<BoxColliderComponent>();
        if (box)
        {
            box->Size = m_Player.Size;
            box->isStatic = false;
        }

        auto *tc = m_PlayerEntity.GetComponent<TransformComponent>();
        if (tc)
        {
            tc->Transform.Position = {m_Player.Position.x, m_Player.Position.y, 0.0f};
            tc->Transform.Scale = {m_Player.Size.x, m_Player.Size.y, 1.0f};
        }

        // Attach TopDownPlayerController component
        m_PlayerEntity.AddComponent<TopDownPlayerController>();
    }
}

void TopDownGameManager::Initialize(TERef<Scene> scene)
{
    TE_CORE_INFO("[TopDownGameManager] Initializing TopDown Arena Game Manager with Assets...");

    // Create & configure gameplay child assets
    m_Asset = CreateRef<TopDownGameManagerAsset>();
    m_PlayerAsset = CreateRef<TopDownPlayerAsset>();
    m_ControllerAsset = CreateRef<TopDownPlayerControllerAsset>();
    m_UIAsset = CreateRef<TopDownUIAsset>();
    m_CollectibleAsset = CreateRef<TopDownCollectibleAsset>();
    m_HazardAsset = CreateRef<TopDownHazardAsset>();

    if (scene)
    {
        m_Scene = scene;
    }
    else
    {
        m_Scene = CreateRef<Scene>("TopDownArena");
    }
    SceneManager::Get().SetActiveScene(m_Scene);

    BuildArena();
    SpawnPlayer();
    SpawnCollectibles();
    SpawnHazards();

    // Initialize HUD on controller
    auto *controller = GetController();
    if (controller)
    {
        controller->InitializeHUD(*m_Scene, m_UIAsset);
    }

    if (!m_Scene->IsRuntimeRunning())
    {
        m_Scene->OnRuntimeStart();
    }
    TE_CORE_INFO("[TopDownGameManager] 2400x1400 Arena, Player, HUD, Shards, and Hazards initialized.");
}

void TopDownGameManager::Update(float dt)
{
    m_SurvivalTime += dt;
    m_TotalAnimTime += dt;

    if (m_ImpactDebounceTimer > 0.0f)
        m_ImpactDebounceTimer -= dt;

    auto *controller = GetController();
    if (controller)
    {
        controller->Update(dt);
        m_Player.Update(dt, *controller);
    }

    // 1. Resolve player collision against static BoxColliderComponents (Walls & Pillars)
    if (m_Scene && m_PlayerEntity.IsValid())
    {
        auto &em = m_Scene->GetEntityManager();
        auto *playerBox = m_PlayerEntity.GetComponent<BoxColliderComponent>();
        if (playerBox)
        {
            float pHalfW = m_Player.Size.x * 0.5f;
            float pHalfH = m_Player.Size.y * 0.5f;

            for (EntityID id : em.GetAliveEntities())
            {
                if (id == m_PlayerEntity.GetID())
                    continue;

                auto *box = em.GetComponent<BoxColliderComponent>(id);
                auto *tc = em.GetComponent<TransformComponent>(id);
                if (box && box->isStatic && tc)
                {
                    float obsHalfW = box->Size.x * 0.5f;
                    float obsHalfH = box->Size.y * 0.5f;
                    TEVector2 obsPos = {tc->Transform.Position.x, tc->Transform.Position.y};

                    float dx = m_Player.Position.x - obsPos.x;
                    float dy = m_Player.Position.y - obsPos.y;
                    float px = (pHalfW + obsHalfW) - Abs(dx);
                    float py = (pHalfH + obsHalfH) - Abs(dy);

                    if (px > 0.0f && py > 0.0f)
                    {
                        if (px < py)
                        {
                            m_Player.Position.x += (dx > 0.0f) ? px : -px;
                            m_Player.Velocity.x = 0.0f;
                        }
                        else
                        {
                            m_Player.Position.y += (dy > 0.0f) ? py : -py;
                            m_Player.Velocity.y = 0.0f;
                        }

                        if (m_ImpactDebounceTimer <= 0.0f)
                        {
                            m_ImpactDebounceTimer = 0.15f;
                            TopDownAudio::PlayImpactSound(0.85f);
                            
                            auto *cam = m_PlayerEntity.GetComponent<PlayerCameraComponent>();
                            if (cam)
                                cam->AddTrauma(0.2f);
                        }
                    }
                }
            }
        }
    }

    // 2. Check Collectible Overlaps & Sine Bobbing Animation
    float bobSpeed = m_CollectibleAsset ? m_CollectibleAsset->GetBobbingSpeed() : 3.5f;
    float bobHeight = m_CollectibleAsset ? m_CollectibleAsset->GetBobbingHeight() : 6.0f;
    int32_t shardVal = m_CollectibleAsset ? m_CollectibleAsset->GetScoreValue() : 100;

    for (int32_t i = (int32_t)m_CollectibleEntities.Num() - 1; i >= 0; --i)
    {
        Entity shard = m_CollectibleEntities[i];
        if (!shard.IsValid())
            continue;

        auto *tc = shard.GetComponent<TransformComponent>();
        if (tc)
        {
            float dist = (m_Player.Position - TEVector2(tc->Transform.Position.x, tc->Transform.Position.y)).Length();
            if (dist < 40.0f) // Pickup radius
            {
                m_Score += shardVal;
                TopDownAudio::PlayPickupSound(0.85f);
                m_Scene->DestroyEntity(shard);
                m_CollectibleEntities.RemoveAt(i);
            }
            else
            {
                // Sine bobbing animation
                tc->Transform.Scale = {28.0f + Sin(m_TotalAnimTime * bobSpeed) * 3.0f, 28.0f + Sin(m_TotalAnimTime * bobSpeed) * 3.0f, 1.0f};
            }
        }
    }

    // 3. Check Hazard Pylon Proximity & Knockback
    float hazardDamage = m_HazardAsset ? m_HazardAsset->GetDamage() : 15.0f;
    float knockbackForce = m_HazardAsset ? m_HazardAsset->GetKnockbackImpulse() : 450.0f;

    for (Entity hazard : m_HazardEntities)
    {
        if (!hazard.IsValid())
            continue;

        auto *tc = hazard.GetComponent<TransformComponent>();
        if (tc)
        {
            TEVector2 hPos = {tc->Transform.Position.x, tc->Transform.Position.y};
            float dist = (m_Player.Position - hPos).Length();
            if (dist < 50.0f) // Damage contact radius
            {
                m_Player.TakeDamage(hazardDamage * dt);
                TEVector2 knockDir = (m_Player.Position - hPos);
                if (knockDir.LengthSquared() > 0.01f)
                {
                    knockDir = knockDir.Normalized();
                    m_Player.ApplyKnockback(knockDir * knockbackForce * dt);
                }
                
                if (m_ImpactDebounceTimer <= 0.0f)
                {
                    m_ImpactDebounceTimer = 0.25f;
                    TopDownAudio::PlayHazardSound(0.8f);
                    
                    auto *cam = m_PlayerEntity.GetComponent<PlayerCameraComponent>();
                    if (cam)
                        cam->AddTrauma(0.35f);
                }
            }
        }
    }

    // 4. Sync Player Entity components
    if (m_PlayerEntity.IsValid())
    {
        auto *tc = m_PlayerEntity.GetComponent<TransformComponent>();
        if (tc)
        {
            tc->Transform.Position = {m_Player.Position.x, m_Player.Position.y, 0.0f};
        }

        auto *rb = m_PlayerEntity.GetComponent<RigidBody2DComponent>();
        if (rb)
        {
            rb->GetInternalBody().Position = m_Player.Position;
            rb->SetLinearVelocity(m_Player.Velocity);
        }

        auto *sprite = m_PlayerEntity.GetComponent<SpriteComponent>();
        if (sprite)
        {
            sprite->Color = (controller && controller->IsDashing()) ? TEColor(1.0f, 0.85f, 0.2f, 1.0f) : TEColor(0.2f, 0.8f, 1.0f, 1.0f);
        }
    }

    // 5. Update Screen HUD via Controller
    if (controller)
    {
        controller->UpdateHUD(m_Player.GetHealth(), m_Player.GetMaxHealth(), controller->GetDashCooldownPercent(), m_Score, m_SurvivalTime);
    }
}
