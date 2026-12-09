#include "physics_debug_renderer.h"
#include <glm/gtc/type_ptr.hpp>
#include <stdexcept>
#include <cmath>

namespace Physics
{
    PhysicsDebugRenderer::~PhysicsDebugRenderer()
    {
        Destroy();
    }

    GLuint PhysicsDebugRenderer::CompileShader(GLenum type, const char* source)
    {
        GLuint shader = glCreateShader(type);

        glShaderSource(shader, 1, &source, nullptr);
        glCompileShader(shader);

        GLint success = GL_FALSE;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &success);

        if (!success)
        {
            char infoLog[1024]{};

            glGetShaderInfoLog(shader, sizeof(infoLog), nullptr, infoLog);
            glDeleteShader(shader);

            throw std::runtime_error(infoLog);
        }

        return shader;
    }

    void PhysicsDebugRenderer::Init()
    {
        if (m_shader != 0) return;

        const char* vertexSource = R"(
            #version 330 core

            layout (location = 0) in vec2 aPosition;

            uniform mat4 uProjection;

            void main()
            {
                gl_Position = uProjection * vec4(aPosition, 0.0, 1.0);
            }
        )";

        const char* fragmentSource = R"(
            #version 330 core

            uniform vec3 uColor;

            out vec4 FragColor;

            void main()
            {
                FragColor = vec4(uColor, 1.0);
            }
        )";

        GLuint vertex = CompileShader(GL_VERTEX_SHADER, vertexSource);
        GLuint fragment = 0;

        try
        {
            fragment = CompileShader(GL_FRAGMENT_SHADER, fragmentSource);
        }
        catch (...)
        {
            glDeleteShader(vertex);
            throw;
        }

        m_shader = glCreateProgram();

        glAttachShader(m_shader, vertex);
        glAttachShader(m_shader, fragment);
        glLinkProgram(m_shader);

        glDeleteShader(vertex);
        glDeleteShader(fragment);

        GLint success = GL_FALSE;
        glGetProgramiv(m_shader, GL_LINK_STATUS, &success);

        if (!success)
        {
            char infoLog[1024]{};

            glGetProgramInfoLog(m_shader, sizeof(infoLog), nullptr, infoLog);

            Destroy();

            throw std::runtime_error(infoLog);
        }

        m_projectionLoc = glGetUniformLocation(m_shader, "uProjection");
        m_colorLoc = glGetUniformLocation(m_shader, "uColor");

        glGenVertexArrays(1, &m_vao);
        glGenBuffers(1, &m_vbo);

        glBindVertexArray(m_vao);
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(glm::vec2), nullptr);
        glEnableVertexAttribArray(0);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    void PhysicsDebugRenderer::Destroy()
    {
        if (m_vao) glDeleteVertexArrays(1, &m_vao);
        if (m_vbo) glDeleteBuffers(1, &m_vbo);
        if (m_shader) glDeleteProgram(m_shader);

        m_vao = 0;
        m_vbo = 0;
        m_shader = 0;

        m_projectionLoc = -1;
        m_colorLoc = -1;
    }

    void PhysicsDebugRenderer::DrawVertices(const std::vector<glm::vec2>& vertices, GLenum mode, b2HexColor color)
    {
        if (vertices.empty()) return;

        const unsigned int hex = static_cast<unsigned int>(color);

        const float red = ((hex >> 16) & 0xFF) / 255.0f;
        const float green = ((hex >> 8) & 0xFF) / 255.0f;
        const float blue = (hex & 0xFF) / 255.0f;

        glUniform3f(m_colorLoc, red, green, blue);

        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec2), vertices.data(), GL_DYNAMIC_DRAW);

        glDrawArrays(mode, 0, static_cast<GLsizei>(vertices.size()));
    }

    void PhysicsDebugRenderer::DrawPolygon(b2WorldTransform transform, const b2Vec2* vertices, int vertexCount, b2HexColor color)
    {
        if (vertexCount < 2) return;

        std::vector<glm::vec2> points;
        points.reserve(vertexCount);

        for (int i = 0; i < vertexCount; i++)
        {
            const b2Vec2 local = vertices[i];

            const float rotatedX = transform.q.c * local.x - transform.q.s * local.y;
            const float rotatedY = transform.q.s * local.x + transform.q.c * local.y;

            const float x = static_cast<float>((transform.p.x + rotatedX) * PhysicsWorld::PixelsPerMeter);
            const float y = static_cast<float>((transform.p.y + rotatedY) * PhysicsWorld::PixelsPerMeter);

            points.emplace_back(x, y);
        }

        DrawVertices(points, GL_LINE_LOOP, color);
    }

    void PhysicsDebugRenderer::DrawCircle(b2Pos center, float radius, b2HexColor color)
    {
        constexpr int segments = 32;
        constexpr float twoPi = 6.28318530718f;

        std::vector<glm::vec2> points;
        points.reserve(segments);

        for (int i = 0; i < segments; i++)
        {
            const float angle = twoPi * i / segments;

            const float x = std::cos(angle) * radius;
            const float y = std::sin(angle) * radius;

            const float worldX = static_cast<float>((center.x + x) * PhysicsWorld::PixelsPerMeter);
            const float worldY = static_cast<float>((center.y + y) * PhysicsWorld::PixelsPerMeter);

            points.emplace_back(worldX, worldY);
        }

        DrawVertices(points, GL_LINE_LOOP, color);
    }

    void PhysicsDebugRenderer::DrawSegment(b2Pos start, b2Pos end, b2HexColor color)
    {
        const float startX = static_cast<float>(start.x * PhysicsWorld::PixelsPerMeter);
        const float startY = static_cast<float>(start.y * PhysicsWorld::PixelsPerMeter);

        const float endX = static_cast<float>(end.x * PhysicsWorld::PixelsPerMeter);
        const float endY = static_cast<float>(end.y * PhysicsWorld::PixelsPerMeter);

        std::vector<glm::vec2> points = { { startX, startY },{ endX, endY } };

        DrawVertices(points, GL_LINES, color);
    }

    void PhysicsDebugRenderer::Draw(const PhysicsWorld& physicsWorld, const glm::mat4& projection)
    {
        if (m_shader == 0) return;
        if (!b2World_IsValid(physicsWorld.GetWorld())) return;

        glUseProgram(m_shader);
        glUniformMatrix4fv(m_projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

        glBindVertexArray(m_vao);
        glBindBuffer(GL_ARRAY_BUFFER, m_vbo);

        b2DebugDraw debugDraw = b2DefaultDebugDraw();

        debugDraw.context = this;
        debugDraw.drawShapes = true;

        debugDraw.DrawPolygonFcn = [](b2WorldTransform transform, const b2Vec2* vertices, int vertexCount, b2HexColor color, void* context)
            {
                auto* renderer = static_cast<PhysicsDebugRenderer*>(context);

                renderer->DrawPolygon(transform, vertices, vertexCount, color);
            };

        debugDraw.DrawSolidPolygonFcn = [](b2WorldTransform transform, const b2Vec2* vertices, int vertexCount, float radius, b2HexColor color, void* context)
            {
                auto* renderer = static_cast<PhysicsDebugRenderer*>(context);

                renderer->DrawPolygon(transform, vertices, vertexCount, color);
            };

        debugDraw.DrawCircleFcn = [](b2Pos center, float radius, b2HexColor color, void* context)
            {
                auto* renderer = static_cast<PhysicsDebugRenderer*>(context);

                renderer->DrawCircle(center, radius, color);
            };

        debugDraw.DrawSolidCircleFcn = [](b2WorldTransform transform, b2Vec2 center, float radius, b2HexColor color, void* context)
            {
                auto* renderer = static_cast<PhysicsDebugRenderer*>(context);

                b2Pos worldCenter = transform.p;

                worldCenter.x += transform.q.c * center.x - transform.q.s * center.y;
                worldCenter.y += transform.q.s * center.x + transform.q.c * center.y;

                renderer->DrawCircle(worldCenter, radius, color);
            };

        debugDraw.DrawLineFcn = [](b2Pos start, b2Pos end, b2HexColor color, void* context)
            {
                auto* renderer = static_cast<PhysicsDebugRenderer*>(context);

                renderer->DrawSegment(start, end, color);
            };

        b2World_Draw(physicsWorld.GetWorld(), &debugDraw);

        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glUseProgram(0);
    }
}