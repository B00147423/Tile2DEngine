#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>
#include <vector>
#include "physics_world.h"

namespace Physics
{
    class PhysicsDebugRenderer
    {
    public:
        PhysicsDebugRenderer() = default;
        ~PhysicsDebugRenderer();

        PhysicsDebugRenderer(const PhysicsDebugRenderer&) = delete;
        PhysicsDebugRenderer& operator=(const PhysicsDebugRenderer&) = delete;

        void Init();
        void Destroy();
        void Draw(const PhysicsWorld& physicsWorld, const glm::mat4& projection);

    private:
        GLuint m_vao = 0;
        GLuint m_vbo = 0;
        GLuint m_shader = 0;

        GLint m_projectionLoc = -1;
        GLint m_colorLoc = -1;

        static GLuint CompileShader(GLenum type, const char* source);

        void DrawVertices(const std::vector<glm::vec2>& vertices, GLenum mode, b2HexColor color);
        void DrawPolygon(b2WorldTransform transform, const b2Vec2* vertices, int vertexCount, b2HexColor color);
        void DrawCircle(b2Pos center, float radius, b2HexColor color);
        void DrawSegment(b2Pos start, b2Pos end, b2HexColor color);
    };
}