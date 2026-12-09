#pragma once

#include "physics_world.h"
#include "scene/scene.h"
#include <memory>
#include <unordered_map>

namespace Physics {

    class ScenePhysics
    {
    public:
        void Build(const Scene& scene);
        void Clear();

        void Update(Scene& scene, float deltaTime);

        b2BodyId GetBody(int entityId) const;

        PhysicsWorld* GetWorld() const;

    private:
        std::unique_ptr<PhysicsWorld> m_world;

        std::unordered_map<int, b2BodyId> m_bodies;

        float m_accumulator = 0.0f;

        static constexpr float FixedTimeStep = 1.0f / 60.0f;
    };

}