#pragma once
#include <glm/glm.hpp>
#include <cstdint>
#include <box2d/box2d.h>
namespace Physics
{
    struct BodyProperties
    {
        b2BodyType type = b2_dynamicBody;

        float rotation = 0.0f;
        float linearDamping = 0.0f;
        float angularDamping = 0.0f;
        float gravityScale = 1.0f;

        bool fixedRotation = false;

        bool operator==(const BodyProperties&) const = default;
    };

    struct ColliderProperties
    {
        glm::vec2 offset = { 0.0f, 0.0f };

        float density = 1.0f;
        float friction = 0.3f;
        float restitution = 0.0f;

        bool isSensor = false;
        bool enableContactEvents = true;
        bool enableSensorEvents = true;

        uint64_t categoryBits = 1;
        uint64_t maskBits = UINT64_MAX;
        int groupIndex = 0;

        bool operator==(const ColliderProperties&) const = default;
    };

    class PhysicsWorld
    {
    public:
        PhysicsWorld();
        ~PhysicsWorld();

        PhysicsWorld(const PhysicsWorld&) = delete;
        PhysicsWorld& operator=(const PhysicsWorld&) = delete;

        void Step(float deltaTime);

        // Body creation and destruction.
        b2BodyId CreateBody(glm::vec2 position, const BodyProperties& properties = {});
        void DestroyBody(b2BodyId body);

        // Attach colliders to existing bodies.
        b2ShapeId AddBoxCollider(b2BodyId body, glm::vec2 size, const ColliderProperties& properties = {});
        b2ShapeId AddCircleCollider(b2BodyId body, float radius, const ColliderProperties& properties = {});

        // Convenience functions.
        b2BodyId CreateDynamicBox(glm::vec2 position, glm::vec2 size);
        b2BodyId CreateStaticBox(glm::vec2 position, glm::vec2 size);

        // Transform controls.
        glm::vec2 GetBodyPosition(b2BodyId body) const;
        void SetBodyPosition(b2BodyId body, glm::vec2 position);

        float GetBodyRotation(b2BodyId body) const;
        void SetBodyRotation(b2BodyId body, float rotation);

        // Movement controls.
        void SetVelocity(b2BodyId body, glm::vec2 velocityPixels);
        glm::vec2 GetVelocity(b2BodyId body) const;

        // Collision filtering.
        void SetCollisionFilter(b2ShapeId shape, uint64_t categoryBits, uint64_t maskBits, int groupIndex = 0);

        // Collision and sensor events.
        b2ContactEvents GetContactEvents() const;
        b2SensorEvents GetSensorEvents() const;

        // World controls.
        void SetGravity(glm::vec2 gravity);
        b2WorldId GetWorld() const;

        static constexpr float PixelsPerMeter = 32.0f;

    private:
        b2WorldId m_world{};

        b2ShapeDef CreateShapeDefinition(const ColliderProperties& properties) const;
    };
}