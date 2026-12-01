#pragma once

#include <glad/glad.h>
#include <glm/glm.hpp>

#include "Camera.h"
#include "Level.h"

#include <string>
#include <vector>

struct Vertex
{
    glm::vec3 p;
    glm::vec3 n;
    glm::vec2 uv;
};

struct HudVertex
{
    glm::vec2 p;
    glm::vec2 uv;
    glm::vec4 color;
};

struct GlowVertex
{
    glm::vec3 p;
    glm::vec2 uv;
    glm::vec4 color;
};

struct Batch
{
    std::string name;
    GLuint texture = 0;
    glm::vec3 tint{1.0f, 1.0f, 1.0f};
    float emissive = 0.0f;
    int vertexCount = 0;
    std::vector<Vertex> verts;
    GLuint vao = 0;
    GLuint vbo = 0;
};

class Renderer
{
public:
    bool init(Level& level, const std::string& shaderDir);
    void drawScene(const Camera& camera, Level& level, int fbWidth, int fbHeight, float time, float fps);
    void shutdown();

    int triangleCount() const { return totalTriangles_; }

    static float lampPower(const Lamp& lamp, float time);

private:
    void buildLevel(Level& level);
    void uploadBatches();
    void buildHud(int width, int height, const Camera& camera, const Level& level, float fps);
    void drawHud(int width, int height, const Camera& camera, const Level& level, float fps);

    Batch& batch(const std::string& name, GLuint texture, glm::vec3 tint = glm::vec3(1.0f), float emissive = 0.0f);

    void addQuad(Batch& b, const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
                 const glm::vec3& n0, const glm::vec3& n1, const glm::vec3& n2, const glm::vec3& n3,
                 const glm::vec2& t0, const glm::vec2& t1, const glm::vec2& t2, const glm::vec2& t3);

    glm::vec3 surfaceNormal(const Level& level, float x, float z, bool ceiling) const;

    void hudQuad(std::vector<HudVertex>& out, float x0, float y0, float x1, float y1, const glm::vec4& c,
                 float u0 = 0.0f, float v0 = 0.0f, float u1 = 1.0f, float v1 = 1.0f);
    void hudText(std::vector<HudVertex>& out, const std::string& text, float x, float y, float scale,
                 const glm::vec4& color);

    GLuint sceneProgram_ = 0;
    GLuint glowProgram_ = 0;
    GLuint hudProgram_ = 0;

    std::vector<Batch> batches_;
    GLuint fontTexture_ = 0;
    GLuint whiteTexture_ = 0;

    GLuint hudVao_ = 0;
    GLuint hudVbo_ = 0;

    GLuint glowVao_ = 0;
    GLuint glowVbo_ = 0;

    std::vector<HudVertex> hudSolid_;
    std::vector<HudVertex> hudText_;

    int totalTriangles_ = 0;
};
