#include "scene_physics.h"
#include "assets/asset_manager.h"
#include "scene/sprite.h"
#include <algorithm>
#include <cmath>

namespace Physics {

    void ScenePhysics::Build(const Scene& scene)
    {
        Clear();

        m_world = std::make_unique<PhysicsWorld>();

        for (const Entity& entity : scene.entities)
        {
            const auto* sprite = AssetManager::ResolveSprite(entity.type);

            if (!sprite || !AssetManager::IsSpriteValid(*sprite)) continue;

            const auto* physics = AssetManager::ResolvePhysics(entity);

            if (!physics || !physics->enabled) continue;

            if (physics->colliderType == ColliderType::Box)
            {
                if (physics->size.x <= 0.0f || physics->size.y <= 0.0f) continue;
            }
            else if (physics->colliderType == ColliderType::Circle)
            {
                if (physics->radius <= 0.0f) continue;
            }
            else
            {
                continue;
            }

            const auto [x, y] = spriteCentre(entity, *sprite, scene.grid.cellWidth, scene.grid.cellHeight);

            BodyProperties body = physics->body;

            body.rotation = static_cast<float>(entity.rotation);

            ColliderProperties collider = physics->collider;

            if (entity.flipX)
                collider.offset.x *= -1.0f;

            if (entity.flipY)
                collider.offset.y *= -1.0f;

            b2BodyId bodyId = m_world->CreateBody({ x, y }, body);

            if (!b2Body_IsValid(bodyId)) continue;

            b2ShapeId shapeId{};

            if (physics->colliderType == ColliderType::Box)
            {
                shapeId = m_world->AddBoxCollider(bodyId, physics->size, collider);
            }
            else
            {
                shapeId = m_world->AddCircleCollider(bodyId, physics->radius, collider);
            }

            if (!b2Shape_IsValid(shapeId))
            {
                m_world->DestroyBody(bodyId);
                continue;
            }

            m_bodies.emplace(entity.id, bodyId);
        }
    }

    void ScenePhysics::Clear()
    {
        m_bodies.clear();
        m_world.reset();
        m_accumulator = 0.0f;
    }

    void ScenePhysics::Update(Scene& scene, float deltaTime)
    {
        if (!m_world || !std::isfinite(deltaTime) || deltaTime <= 0.0f) return;

        m_accumulator += std::min(deltaTime, 0.25f);

        while (m_accumulator >= FixedTimeStep)
        {
            m_world->Step(FixedTimeStep);

            m_accumulator -= FixedTimeStep;
        }

        for (Entity& entity : scene.entities)
        {
            const auto found = m_bodies.find(entity.id);

            if (found == m_bodies.end()) continue;

            const b2BodyId body = found->second;

            if (!b2Body_IsValid(body)) continue;

            entity.runtimePosition = m_world->GetBodyPosition(body);

            entity.runtimeRotation = m_world->GetBodyRotation(body);
        }
    }

    b2BodyId ScenePhysics::GetBody(int entityId) const
    {
        const auto found = m_bodies.find(entityId);

        if (found == m_bodies.end())
            return b2BodyId{};

        return found->second;
    }

    PhysicsWorld* ScenePhysics::GetWorld() const
    {
        return m_world.get();
    }

}