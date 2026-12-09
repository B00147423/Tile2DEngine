#pragma once

#include "physics_world.h"

namespace Physics
{
    enum class ColliderType
    {
        Box,
        Circle
    };

    struct PhysicsComponent
    {
        bool enabled = false;

        ColliderType colliderType = ColliderType::Box;

        glm::vec2 size = { 16.0f, 16.0f };
        float radius = 8.0f;

        BodyProperties body;
        ColliderProperties collider;

        bool operator==(const PhysicsComponent&) const = default;
    };
}