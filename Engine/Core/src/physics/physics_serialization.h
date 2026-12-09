#pragma once
#pragma once

#include "physics/physics_component.h"
#include <nlohmann/json.hpp>

namespace Physics {

    inline nlohmann::json Serialize(const PhysicsComponent& p)
    {
        return {
            { "enabled", p.enabled },
            { "colliderType", static_cast<int>(p.colliderType) },
            { "width", p.size.x },
            { "height", p.size.y },
            { "radius", p.radius },

            { "body",{
                { "type", static_cast<int>(p.body.type) },
                { "rotation", p.body.rotation },
                { "linearDamping", p.body.linearDamping },
                { "angularDamping", p.body.angularDamping },
                { "gravityScale", p.body.gravityScale },
                { "fixedRotation", p.body.fixedRotation }
            } },

            { "collider",{
                { "offsetX", p.collider.offset.x },
                { "offsetY", p.collider.offset.y },
                { "density", p.collider.density },
                { "friction", p.collider.friction },
                { "restitution", p.collider.restitution },
                { "isSensor", p.collider.isSensor },
                { "enableContactEvents", p.collider.enableContactEvents },
                { "enableSensorEvents", p.collider.enableSensorEvents },
                { "categoryBits", p.collider.categoryBits },
                { "maskBits", p.collider.maskBits },
                { "groupIndex", p.collider.groupIndex }
            } }
        };
    }

    inline PhysicsComponent Deserialize(const nlohmann::json& j)
    {
        PhysicsComponent p;

        p.enabled = j.value("enabled", false);
        p.colliderType = static_cast<ColliderType>(j.value("colliderType", 0));
        p.size.x = j.value("width", 0.0f);
        p.size.y = j.value("height", 0.0f);
        p.radius = j.value("radius", 0.0f);

        if (j.contains("body"))
        {
            const auto& b = j.at("body");

            p.body.type = static_cast<b2BodyType>(b.value("type", static_cast<int>(p.body.type)));
            p.body.rotation = b.value("rotation", 0.0f);
            p.body.linearDamping = b.value("linearDamping", 0.0f);
            p.body.angularDamping = b.value("angularDamping", 0.0f);
            p.body.gravityScale = b.value("gravityScale", 1.0f);
            p.body.fixedRotation = b.value("fixedRotation", false);
        }

        if (j.contains("collider"))
        {
            const auto& c = j.at("collider");

            p.collider.offset.x = c.value("offsetX", 0.0f);
            p.collider.offset.y = c.value("offsetY", 0.0f);
            p.collider.density = c.value("density", 1.0f);
            p.collider.friction = c.value("friction", 0.3f);
            p.collider.restitution = c.value("restitution", 0.0f);
            p.collider.isSensor = c.value("isSensor", false);
            p.collider.enableContactEvents = c.value("enableContactEvents", true);
            p.collider.enableSensorEvents = c.value("enableSensorEvents", true);
            p.collider.categoryBits = c.value("categoryBits", uint64_t{ 1 });
            p.collider.maskBits = c.value("maskBits", UINT64_MAX);
            p.collider.groupIndex = c.value("groupIndex", 0);
        }

        const bool validBody = p.body.type == b2_staticBody || p.body.type == b2_dynamicBody || p.body.type == b2_kinematicBody;

        const bool validShape =
            (p.colliderType == ColliderType::Box && p.size.x > 0.0f && p.size.y > 0.0f) ||
            (p.colliderType == ColliderType::Circle && p.radius > 0.0f);

        if (!validBody || !validShape)
            p.enabled = false;

        return p;
    }

}