
#include "physics/physics_world.h"
namespace Physics
{
    // Supports Box2D headers with either rotation-lock API.
    template<typename T>
    static void ConfigureFixedRotation(T& bodyDef, bool fixedRotation)
    {
        if constexpr (requires { bodyDef.fixedRotation; })
            bodyDef.fixedRotation = fixedRotation;
        else
            bodyDef.motionLocks.angularZ = fixedRotation;
    }

    PhysicsWorld::PhysicsWorld()
    {
        b2WorldDef worldDef = b2DefaultWorldDef();
        worldDef.gravity = { 0.0f, 0.0f };

        m_world = b2CreateWorld(&worldDef);
    }

    PhysicsWorld::~PhysicsWorld()
    {
        if (b2World_IsValid(m_world))
            b2DestroyWorld(m_world);
    }

    void PhysicsWorld::Step(float deltaTime)
    {
        if (deltaTime <= 0.0f) return;

        b2World_Step(m_world, deltaTime, 4);
    }

    b2BodyId PhysicsWorld::CreateBody(glm::vec2 position, const BodyProperties& properties)
    {
        b2BodyDef bodyDef = b2DefaultBodyDef();

        bodyDef.type = properties.type;
        bodyDef.position = { position.x / PixelsPerMeter, position.y / PixelsPerMeter };
        bodyDef.rotation = b2MakeRot(glm::radians(properties.rotation));

        bodyDef.linearDamping = properties.linearDamping;
        bodyDef.angularDamping = properties.angularDamping;
        bodyDef.gravityScale = properties.gravityScale;

        ConfigureFixedRotation(bodyDef, properties.fixedRotation);

        return b2CreateBody(m_world, &bodyDef);
    }

    void PhysicsWorld::DestroyBody(b2BodyId body)
    {
        if (!b2World_IsValid(m_world) || !b2Body_IsValid(body)) return;

        if (b2StoreWorldId(b2Body_GetWorld(body)) != b2StoreWorldId(m_world)) return;

        b2DestroyBody(body);
    }

    b2ShapeDef PhysicsWorld::CreateShapeDefinition(const ColliderProperties& properties) const
    {
        b2ShapeDef shapeDef = b2DefaultShapeDef();

        shapeDef.density = properties.density;
        shapeDef.material.friction = properties.friction;
        shapeDef.material.restitution = properties.restitution;

        shapeDef.isSensor = properties.isSensor;
        shapeDef.enableContactEvents = properties.enableContactEvents;
        shapeDef.enableSensorEvents = properties.enableSensorEvents;

        shapeDef.filter.categoryBits = properties.categoryBits;
        shapeDef.filter.maskBits = properties.maskBits;
        shapeDef.filter.groupIndex = properties.groupIndex;

        return shapeDef;
    }

    b2ShapeId PhysicsWorld::AddBoxCollider(b2BodyId body, glm::vec2 size, const ColliderProperties& properties)
    {
        if (!b2Body_IsValid(body)) return {};
        if (b2StoreWorldId(b2Body_GetWorld(body)) != b2StoreWorldId(m_world)) return {};
        if (size.x <= 0.0f || size.y <= 0.0f) return {};

        const float halfWidth = (size.x * 0.5f) / PixelsPerMeter;
        const float halfHeight = (size.y * 0.5f) / PixelsPerMeter;

        const b2Vec2 offset = { properties.offset.x / PixelsPerMeter, properties.offset.y / PixelsPerMeter };

        const b2Polygon shape = b2MakeOffsetBox(halfWidth, halfHeight, offset, b2MakeRot(0.0f));

        b2ShapeDef shapeDef = CreateShapeDefinition(properties);

        return b2CreatePolygonShape(body, &shapeDef, &shape);
    }

    b2ShapeId PhysicsWorld::AddCircleCollider(b2BodyId body, float radius, const ColliderProperties& properties)
    {
        if (!b2Body_IsValid(body)) return {};
        if (b2StoreWorldId(b2Body_GetWorld(body)) != b2StoreWorldId(m_world)) return {};
        if (radius <= 0.0f) return {};

        b2Circle circle{};

        circle.center = { properties.offset.x / PixelsPerMeter, properties.offset.y / PixelsPerMeter };
        circle.radius = radius / PixelsPerMeter;

        b2ShapeDef shapeDef = CreateShapeDefinition(properties);

        return b2CreateCircleShape(body, &shapeDef, &circle);
    }

    b2BodyId PhysicsWorld::CreateDynamicBox(glm::vec2 position, glm::vec2 size)
    {
        if (size.x <= 0.0f || size.y <= 0.0f) return {};

        BodyProperties properties;
        properties.type = b2_dynamicBody;

        b2BodyId body = CreateBody(position, properties);

        AddBoxCollider(body, size);

        return body;
    }

    b2BodyId PhysicsWorld::CreateStaticBox(glm::vec2 position, glm::vec2 size)
    {
        if (size.x <= 0.0f || size.y <= 0.0f) return {};

        BodyProperties properties;
        properties.type = b2_staticBody;

        b2BodyId body = CreateBody(position, properties);

        AddBoxCollider(body, size);

        return body;
    }

    glm::vec2 PhysicsWorld::GetBodyPosition(b2BodyId body) const
    {
        if (!b2Body_IsValid(body)) return {};

        const auto position = b2Body_GetPosition(body);

        return {
            static_cast<float>(position.x * PixelsPerMeter),
            static_cast<float>(position.y * PixelsPerMeter)
        };
    }

    void PhysicsWorld::SetBodyPosition(b2BodyId body, glm::vec2 position)
    {
        if (!b2Body_IsValid(body)) return;

        const auto rotation = b2Body_GetRotation(body);

        b2Body_SetTransform(body, { position.x / PixelsPerMeter, position.y / PixelsPerMeter }, rotation);
    }

    float PhysicsWorld::GetBodyRotation(b2BodyId body) const
    {
        if (!b2Body_IsValid(body)) return 0.0f;

        const b2Rot rotation = b2Body_GetRotation(body);

        return glm::degrees(b2Rot_GetAngle(rotation));
    }

    void PhysicsWorld::SetBodyRotation(b2BodyId body, float rotation)
    {
        if (!b2Body_IsValid(body)) return;

        const auto position = b2Body_GetPosition(body);

        b2Body_SetTransform(body, position, b2MakeRot(glm::radians(rotation)));
    }

    void PhysicsWorld::SetVelocity(b2BodyId body, glm::vec2 velocityPixels)
    {
        if (!b2Body_IsValid(body)) return;

        b2Body_SetLinearVelocity(body, { velocityPixels.x / PixelsPerMeter, velocityPixels.y / PixelsPerMeter });
    }

    glm::vec2 PhysicsWorld::GetVelocity(b2BodyId body) const
    {
        if (!b2Body_IsValid(body)) return {};

        const b2Vec2 velocity = b2Body_GetLinearVelocity(body);

        return { velocity.x * PixelsPerMeter, velocity.y * PixelsPerMeter };
    }

    void PhysicsWorld::SetCollisionFilter(b2ShapeId shape, uint64_t categoryBits, uint64_t maskBits, int groupIndex)
    {
        if (!b2Shape_IsValid(shape)) return;

        b2Filter filter = b2DefaultFilter();

        filter.categoryBits = categoryBits;
        filter.maskBits = maskBits;
        filter.groupIndex = groupIndex;

        b2Shape_SetFilter(shape, filter);
    }

    b2ContactEvents PhysicsWorld::GetContactEvents() const
    {
        return b2World_GetContactEvents(m_world);
    }

    b2SensorEvents PhysicsWorld::GetSensorEvents() const
    {
        return b2World_GetSensorEvents(m_world);
    }

    void PhysicsWorld::SetGravity(glm::vec2 gravity)
    {
        b2World_SetGravity(m_world, { gravity.x / PixelsPerMeter, gravity.y / PixelsPerMeter });
    }

    b2WorldId PhysicsWorld::GetWorld() const
    {
        return m_world;
    }
}