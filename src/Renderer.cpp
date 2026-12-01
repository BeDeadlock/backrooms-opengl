#include "Renderer.h"

#include "Shader.h"
#include "Textures.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>

namespace
{
const char* kSceneVert = "scene.vert";
const char* kSceneFrag = "scene.frag";
const char* kGlowVert = "glow.vert";
const char* kGlowFrag = "glow.frag";
const char* kHudVert = "hud.vert";
const char* kHudFrag = "hud.frag";

glm::vec3 mixColor(const glm::vec3& a, const glm::vec3& b, float t)
{
    return a * (1.0f - t) + b * t;
}

struct LightSample
{
    glm::vec3 pos;
    glm::vec3 color;
    float power;
    float dist;
};
} // namespace

float Renderer::lampPower(const Lamp& lamp, float time)
{
    if (!lamp.alive)
        return 0.0f;

    // slow breathing of the tube
    float breathe = 0.90f + 0.10f * std::sin(time * lamp.speed * 1.7f + lamp.phase) +
                    0.035f * std::sin(time * lamp.speed * 6.3f + lamp.phase * 2.7f);

    // rare, smooth brown-outs: the tube sinks to ~45 % for roughly a second
    float slow = 0.5f + 0.5f * std::sin(time * 0.11f + lamp.slowPhase);
    if (slow > 0.90f)
    {
        float k = (slow - 0.90f) / 0.10f;
        breathe *= 1.0f - 0.55f * k * k;
    }
    return lamp.basePower * std::max(0.0f, breathe);
}

Batch& Renderer::batch(const std::string& name, GLuint texture, glm::vec3 tint, float emissive)
{
    for (Batch& b : batches_)
    {
        if (b.name == name)
            return b;
    }
    Batch b;
    b.name = name;
    b.texture = texture;
    b.tint = tint;
    b.emissive = emissive;
    batches_.push_back(std::move(b));
    return batches_.back();
}

void Renderer::addQuad(Batch& b, const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2, const glm::vec3& p3,
                       const glm::vec3& n0, const glm::vec3& n1, const glm::vec3& n2, const glm::vec3& n3,
                       const glm::vec2& t0, const glm::vec2& t1, const glm::vec2& t2, const glm::vec2& t3)
{
    b.verts.push_back({p0, n0, t0});
    b.verts.push_back({p1, n1, t1});
    b.verts.push_back({p2, n2, t2});
    b.verts.push_back({p0, n0, t0});
    b.verts.push_back({p2, n2, t2});
    b.verts.push_back({p3, n3, t3});
}

glm::vec3 Renderer::surfaceNormal(const Level& level, float x, float z, bool ceiling) const
{
    float e = 0.05f;
    float dx = (level.heightAt(x + e, z) - level.heightAt(x - e, z)) / (2.0f * e);
    float dz = (level.heightAt(x, z + e) - level.heightAt(x, z - e)) / (2.0f * e);
    glm::vec3 n = ceiling ? glm::vec3(dx, -1.0f, dz) : glm::vec3(-dx, 1.0f, -dz);
    return glm::normalize(n);
}

bool Renderer::init(Level& level, const std::string& shaderDir)
{
    try
    {
        std::string sv = shaderDir + "/" + kSceneVert;
        std::string sf = shaderDir + "/" + kSceneFrag;
        std::string gv = shaderDir + "/" + kGlowVert;
        std::string gf = shaderDir + "/" + kGlowFrag;
        std::string hv = shaderDir + "/" + kHudVert;
        std::string hf = shaderDir + "/" + kHudFrag;

        Shader scene(sv.c_str(), sf.c_str());
        Shader glow(gv.c_str(), gf.c_str());
        Shader hud(hv.c_str(), hf.c_str());
        sceneProgram_ = scene.ID;
        glowProgram_ = glow.ID;
        hudProgram_ = hud.ID;
        // keep the Shader objects from deleting their programs on scope exit
        scene.ID = 0;
        glow.ID = 0;
        hud.ID = 0;
    }
    catch (std::exception& e)
    {
        std::printf("[render] shader load failed: %s\n", e.what());
        return false;
    }

    fontTexture_ = proc::fontAtlas();
    whiteTexture_ = proc::white();

    buildLevel(level);
    uploadBatches();

    glGenVertexArrays(1, &hudVao_);
    glGenBuffers(1, &hudVbo_);
    glBindVertexArray(hudVao_);
    glBindBuffer(GL_ARRAY_BUFFER, hudVbo_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(HudVertex), (void*)offsetof(HudVertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(HudVertex), (void*)offsetof(HudVertex, uv));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(HudVertex), (void*)offsetof(HudVertex, color));

    glGenVertexArrays(1, &glowVao_);
    glGenBuffers(1, &glowVbo_);
    glBindVertexArray(glowVao_);
    glBindBuffer(GL_ARRAY_BUFFER, glowVbo_);
    glBufferData(GL_ARRAY_BUFFER, 0, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(GlowVertex), (void*)offsetof(GlowVertex, p));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(GlowVertex), (void*)offsetof(GlowVertex, uv));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, sizeof(GlowVertex), (void*)offsetof(GlowVertex, color));
    glBindVertexArray(0);

    std::printf("[render] geometry: %d triangles in %d batches\n", totalTriangles_,
                static_cast<int>(batches_.size()));
    return true;
}

void Renderer::buildLevel(Level& level)
{
    batches_.clear();
    batches_.reserve(16); // keep references returned by batch() valid while building
    totalTriangles_ = 0;

    GLuint texWall = proc::wallpaper(0);
    GLuint texWallDoors = proc::wallpaper(1);
    GLuint texCarpet = proc::carpet();
    GLuint texCeiling = proc::ceiling();
    GLuint texLamp = proc::lampPanel();
    GLuint texSign = proc::exitSign();

    const int SUB = 4;
    const float cs = level.cellSize;
    const float ch = level.ceilingHeight;

    Batch& floor = batch("floor", texCarpet, glm::vec3(1.0f), 0.0f);
    Batch& ceil = batch("ceiling", texCeiling, glm::vec3(1.0f), 0.0f);
    Batch& wall = batch("wall", texWall, glm::vec3(1.0f), 0.0f);
    Batch& wallDoors = batch("wall_doors", texWallDoors, glm::vec3(1.0f), 0.0f);
    Batch& trim = batch("trim", whiteTexture_, glm::vec3(0.20f, 0.16f, 0.12f), 0.0f);
    Batch& lampOn = batch("lamp_on", texLamp, glm::vec3(1.0f), 1.35f);
    Batch& lampOff = batch("lamp_off", texLamp, glm::vec3(0.30f, 0.29f, 0.25f), 0.10f);
    Batch& housing = batch("lamp_housing", whiteTexture_, glm::vec3(0.16f, 0.15f, 0.13f), 0.0f);
    Batch& door = batch("door_void", whiteTexture_, glm::vec3(0.020f, 0.019f, 0.018f), 0.0f);
    Batch& sign = batch("sign", texSign, glm::vec3(1.0f), 1.6f);

    auto isAlt = [&](int idx) {
        return std::find(level.altCells.begin(), level.altCells.end(), idx) != level.altCells.end();
    };
    auto isHole = [&](int idx) {
        return std::find(level.holes.begin(), level.holes.end(), idx) != level.holes.end();
    };

    for (int j = 0; j < level.H; ++j)
    {
        for (int i = 0; i < level.W; ++i)
        {
            if (!level.isOpen(i, j))
                continue;

            int idx = level.indexOf(i, j);
            float x0 = static_cast<float>(i) * cs;
            float z0 = static_cast<float>(j) * cs;

            // ------------------------------------------------------- floor
            for (int sy = 0; sy < SUB; ++sy)
            {
                for (int sx = 0; sx < SUB; ++sx)
                {
                    float u0 = static_cast<float>(sx) / SUB;
                    float u1 = static_cast<float>(sx + 1) / SUB;
                    float v0 = static_cast<float>(sy) / SUB;
                    float v1 = static_cast<float>(sy + 1) / SUB;

                    float ax = x0 + u0 * cs, az = z0 + v0 * cs;
                    float bx = x0 + u1 * cs, bz = z0 + v0 * cs;
                    float cx = x0 + u1 * cs, cz = z0 + v1 * cs;
                    float dx = x0 + u0 * cs, dz = z0 + v1 * cs;

                    glm::vec3 p0(ax, level.heightAt(ax, az), az);
                    glm::vec3 p1(bx, level.heightAt(bx, bz), bz);
                    glm::vec3 p2(cx, level.heightAt(cx, cz), cz);
                    glm::vec3 p3(dx, level.heightAt(dx, dz), dz);

                    // smooth normals from the height field
                    glm::vec3 n0 = surfaceNormal(level, ax, az, false);
                    glm::vec3 n1 = surfaceNormal(level, bx, bz, false);
                    glm::vec3 n2 = surfaceNormal(level, cx, cz, false);
                    glm::vec3 n3 = surfaceNormal(level, dx, dz, false);

                    addQuad(floor, p0, p1, p2, p3, n0, n1, n2, n3,
                            glm::vec2(ax / cs, az / cs), glm::vec2(bx / cs, bz / cs),
                            glm::vec2(cx / cs, cz / cs), glm::vec2(dx / cs, dz / cs));
                }
            }

            // ----------------------------------------------------- ceiling
            if (!isHole(idx))
            {
                for (int sy = 0; sy < SUB; ++sy)
                {
                    for (int sx = 0; sx < SUB; ++sx)
                    {
                        float u0 = static_cast<float>(sx) / SUB;
                        float u1 = static_cast<float>(sx + 1) / SUB;
                        float v0 = static_cast<float>(sy) / SUB;
                        float v1 = static_cast<float>(sy + 1) / SUB;

                        float ax = x0 + u0 * cs, az = z0 + v0 * cs;
                        float bx = x0 + u1 * cs, bz = z0 + v0 * cs;
                        float cx = x0 + u1 * cs, cz = z0 + v1 * cs;
                        float dx = x0 + u0 * cs, dz = z0 + v1 * cs;

                        glm::vec3 p0(ax, level.heightAt(ax, az) + ch, az);
                        glm::vec3 p1(bx, level.heightAt(bx, bz) + ch, bz);
                        glm::vec3 p2(cx, level.heightAt(cx, cz) + ch, cz);
                        glm::vec3 p3(dx, level.heightAt(dx, dz) + ch, dz);

                        glm::vec3 n0 = surfaceNormal(level, ax, az, true);
                        glm::vec3 n1 = surfaceNormal(level, bx, bz, true);
                        glm::vec3 n2 = surfaceNormal(level, cx, cz, true);
                        glm::vec3 n3 = surfaceNormal(level, dx, dz, true);

                        addQuad(ceil, p0, p3, p2, p1, n0, n3, n2, n1,
                                glm::vec2(ax / cs, az / cs), glm::vec2(dx / cs, dz / cs),
                                glm::vec2(cx / cs, cz / cs), glm::vec2(bx / cs, bz / cs));
                    }
                }
            }

            // ------------------------------------------------------- walls
            Batch& wallBatch = isAlt(idx) ? wallDoors : wall;
            for (int d = 0; d < 4; ++d)
            {
                int ddx, ddz;
                Level::dirOffset(d, ddx, ddz);
                if (level.isOpen(i + ddx, j + ddz))
                    continue;

                glm::vec3 a(0.0f), b(0.0f), n(0.0f);
                float uA = 0.0f, uB = cs;
                auto V = [&](int vi, int vj) { return level.vh[static_cast<size_t>(vj) * (level.W + 1) + vi]; };

                if (d == 0)
                {
                    a = glm::vec3(x0 + cs, V(i + 1, j), z0);
                    b = glm::vec3(x0 + cs, V(i + 1, j + 1), z0 + cs);
                    n = glm::vec3(-1.0f, 0.0f, 0.0f);
                }
                else if (d == 1)
                {
                    a = glm::vec3(x0, V(i, j), z0);
                    b = glm::vec3(x0, V(i, j + 1), z0 + cs);
                    n = glm::vec3(1.0f, 0.0f, 0.0f);
                }
                else if (d == 2)
                {
                    a = glm::vec3(x0, V(i, j + 1), z0 + cs);
                    b = glm::vec3(x0 + cs, V(i + 1, j + 1), z0 + cs);
                    n = glm::vec3(0.0f, 0.0f, -1.0f);
                }
                else
                {
                    a = glm::vec3(x0, V(i, j), z0);
                    b = glm::vec3(x0 + cs, V(i + 1, j), z0);
                    n = glm::vec3(0.0f, 0.0f, 1.0f);
                }

                glm::vec3 at = a + glm::vec3(0.0f, ch, 0.0f);
                glm::vec3 bt = b + glm::vec3(0.0f, ch, 0.0f);

                addQuad(wallBatch, a, b, bt, at, n, n, n, n,
                        glm::vec2(uA / cs, 0.0f), glm::vec2(uB / cs, 0.0f),
                        glm::vec2(uB / cs, 1.0f), glm::vec2(uA / cs, 1.0f));

                // baseboard, slightly proud of the wall
                glm::vec3 offset = n * 0.025f;
                glm::vec3 a2 = a + offset + glm::vec3(0.0f, 0.02f, 0.0f);
                glm::vec3 b2 = b + offset + glm::vec3(0.0f, 0.02f, 0.0f);
                glm::vec3 a3 = a2 + glm::vec3(0.0f, 0.14f, 0.0f);
                glm::vec3 b3 = b2 + glm::vec3(0.0f, 0.14f, 0.0f);
                addQuad(trim, a2, b2, b3, a3, n, n, n, n, glm::vec2(0.0f), glm::vec2(1.0f),
                        glm::vec2(1.0f, 1.0f), glm::vec2(0.0f, 1.0f));
            }
        }
    }

    // -------------------------------------------------------------- lamps
    for (const Lamp& l : level.lamps)
    {
        int li = static_cast<int>(std::floor(l.pos.x / cs));
        int lj = static_cast<int>(std::floor(l.pos.z / cs));
        int idx = level.indexOf(li, lj);
        if (isHole(idx))
            continue;

        float y = l.pos.y;
        float hx = l.alongX ? 0.52f : 0.24f;
        float hz = l.alongX ? 0.24f : 0.52f;
        glm::vec3 c(l.pos.x, y + 0.05f, l.pos.z);

        // slim housing above the diffuser
        glm::vec3 hidx(hx + 0.06f, 0.0f, hz + 0.06f);
        glm::vec3 h0(c.x - hidx.x, c.y, c.z - hidx.z);
        glm::vec3 h1(c.x + hidx.x, c.y, c.z - hidx.z);
        glm::vec3 h2(c.x + hidx.x, c.y, c.z + hidx.z);
        glm::vec3 h3(c.x - hidx.x, c.y, c.z + hidx.z);
        glm::vec3 down(0.0f, -1.0f, 0.0f);
        addQuad(housing, h0, h1, h2, h3, down, down, down, down,
                glm::vec2(0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f), glm::vec2(0.0f, 1.0f));

        glm::vec3 p0(c.x - hx, y, c.z - hz);
        glm::vec3 p1(c.x + hx, y, c.z - hz);
        glm::vec3 p2(c.x + hx, y, c.z + hz);
        glm::vec3 p3(c.x - hx, y, c.z + hz);
        Batch& target = l.alive ? lampOn : lampOff;
        addQuad(target, p0, p1, p2, p3, down, down, down, down,
                glm::vec2(0.0f), glm::vec2(1.0f, 0.0f), glm::vec2(1.0f), glm::vec2(0.0f, 1.0f));
    }

    // ---------------------------------------------------------- fake doors
    for (const DirCell& dc : level.doors)
    {
        int i = dc.i;
        int j = dc.j;
        int d = dc.dir;
        float x0 = static_cast<float>(i) * cs;
        float z0 = static_cast<float>(j) * cs;

        glm::vec3 center(0.0f), normal(0.0f), along(0.0f);
        if (d == 0)
        {
            center = glm::vec3(x0 + cs, 0.0f, z0 + cs * 0.5f);
            normal = glm::vec3(-1.0f, 0.0f, 0.0f);
            along = glm::vec3(0.0f, 0.0f, 1.0f);
        }
        else if (d == 1)
        {
            center = glm::vec3(x0, 0.0f, z0 + cs * 0.5f);
            normal = glm::vec3(1.0f, 0.0f, 0.0f);
            along = glm::vec3(0.0f, 0.0f, 1.0f);
        }
        else if (d == 2)
        {
            center = glm::vec3(x0 + cs * 0.5f, 0.0f, z0 + cs);
            normal = glm::vec3(0.0f, 0.0f, -1.0f);
            along = glm::vec3(1.0f, 0.0f, 0.0f);
        }
        else
        {
            center = glm::vec3(x0 + cs * 0.5f, 0.0f, z0);
            normal = glm::vec3(0.0f, 0.0f, 1.0f);
            along = glm::vec3(1.0f, 0.0f, 0.0f);
        }

        float floorY = level.heightAt(center.x, center.z);
        center.y = floorY;
        glm::vec3 off = normal * 0.012f;

        // frame
        glm::vec3 f0 = center - along * 0.62f + off;
        glm::vec3 f1 = center + along * 0.62f + off;
        glm::vec3 f2 = center + along * 0.62f + off + glm::vec3(0.0f, 2.26f, 0.0f);
        glm::vec3 f3 = center - along * 0.62f + off + glm::vec3(0.0f, 2.26f, 0.0f);
        addQuad(trim, f0, f1, f2, f3, normal, normal, normal, normal, glm::vec2(0.0f), glm::vec2(1.0f),
                glm::vec2(1.0f), glm::vec2(0.0f, 1.0f));

        // dark leaf that never opens
        glm::vec3 off2 = normal * 0.03f;
        glm::vec3 d0 = center - along * 0.50f + off2 + glm::vec3(0.0f, 0.05f, 0.0f);
        glm::vec3 d1 = center + along * 0.50f + off2 + glm::vec3(0.0f, 0.05f, 0.0f);
        glm::vec3 d2 = d1 + glm::vec3(0.0f, 2.10f, 0.0f);
        glm::vec3 d3 = d0 + glm::vec3(0.0f, 2.10f, 0.0f);
        addQuad(door, d0, d1, d2, d3, normal, normal, normal, normal, glm::vec2(0.0f), glm::vec2(1.0f),
                glm::vec2(1.0f), glm::vec2(0.0f, 1.0f));
    }

    // ----------------------------------------------------------- exit sign
    if (level.exitSign.i >= 0)
    {
        int i = level.exitSign.i;
        int j = level.exitSign.j;
        int d = level.exitSign.dir;
        glm::vec3 c = level.cellCenter(i, j);
        glm::vec3 normal = -Level::dirVector(d);   // points into the corridor
        glm::vec3 along = glm::vec3(normal.z, 0.0f, -normal.x);
        glm::vec3 p = c + Level::dirVector(d) * (cs * 0.5f - 0.02f);
        float y = level.heightAt(p.x, p.z) + 2.28f;

        glm::vec3 q0 = p - along * 0.31f + glm::vec3(0.0f, y - 0.155f, 0.0f);
        glm::vec3 q1 = p + along * 0.31f + glm::vec3(0.0f, y - 0.155f, 0.0f);
        glm::vec3 q2 = p + along * 0.31f + glm::vec3(0.0f, y + 0.155f, 0.0f);
        glm::vec3 q3 = p - along * 0.31f + glm::vec3(0.0f, y + 0.155f, 0.0f);
        addQuad(sign, q0, q1, q2, q3, normal, normal, normal, normal, glm::vec2(0.0f, 1.0f),
                glm::vec2(1.0f, 1.0f), glm::vec2(1.0f, 0.0f), glm::vec2(0.0f, 0.0f));
        // NOTE: sign is deliberately drawn with both sides visible (culling is off),
        // so it reads correctly from the corridor as well as from further away.
    }

}

void Renderer::uploadBatches()
{
    for (Batch& b : batches_)
    {
        if (b.verts.empty())
            continue;
        b.vertexCount = static_cast<int>(b.verts.size());
        totalTriangles_ += b.vertexCount / 3;

        glGenVertexArrays(1, &b.vao);
        glGenBuffers(1, &b.vbo);
        glBindVertexArray(b.vao);
        glBindBuffer(GL_ARRAY_BUFFER, b.vbo);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(b.verts.size() * sizeof(Vertex)), b.verts.data(),
                     GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, p));
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, n));
        glEnableVertexAttribArray(2);
        glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, uv));
        glBindVertexArray(0);

        std::vector<Vertex>().swap(b.verts); // free CPU copy
    }
}

void Renderer::drawScene(const Camera& camera, Level& level, int fbWidth, int fbHeight, float time, float fps)
{
    glViewport(0, 0, fbWidth, fbHeight);
    glClearColor(0.006f, 0.006f, 0.007f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);

    float aspect = static_cast<float>(fbWidth) / static_cast<float>(std::max(1, fbHeight));
    glm::mat4 proj = glm::perspective(glm::radians(camera.Zoom), aspect, 0.05f, 250.0f);
    // GetViewMatrix() is non const in the supplied Camera header, use a local copy
    Camera cameraCopy = camera;
    glm::mat4 view = cameraCopy.GetViewMatrix();

    // gather the closest visible lamps
    std::vector<LightSample> lights;
    lights.reserve(level.lamps.size());
    for (const Lamp& l : level.lamps)
    {
        float power = lampPower(l, time);
        if (power < 0.03f)
            continue;
        float dist = glm::length(l.pos - camera.Position);
        if (dist > 46.0f)
            continue;
        if (!level.hasLineOfSight(camera.Position, l.pos))
            continue;
        lights.push_back({l.pos, l.color, power, dist});
    }
    std::sort(lights.begin(), lights.end(), [](const LightSample& a, const LightSample& b) {
        return a.dist < b.dist;
    });
    if (lights.size() > 16)
        lights.resize(16);

    glUseProgram(sceneProgram_);
    glUniformMatrix4fv(glGetUniformLocation(sceneProgram_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
    glUniformMatrix4fv(glGetUniformLocation(sceneProgram_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
    glUniform3fv(glGetUniformLocation(sceneProgram_, "uViewPos"), 1, glm::value_ptr(camera.Position));
    glUniform1f(glGetUniformLocation(sceneProgram_, "uTime"), time);
    glUniform1f(glGetUniformLocation(sceneProgram_, "uAmbientScale"),
                0.94f + 0.06f * std::sin(time * 0.17f));
    glUniform1f(glGetUniformLocation(sceneProgram_, "uFogDensity"), 0.042f);
    glUniform3f(glGetUniformLocation(sceneProgram_, "uFogColor"), 0.095f, 0.086f, 0.063f);
    glUniform2f(glGetUniformLocation(sceneProgram_, "uResolution"), static_cast<float>(fbWidth),
                static_cast<float>(fbHeight));

    int count = static_cast<int>(lights.size());
    glUniform1i(glGetUniformLocation(sceneProgram_, "uLightCount"), count);
    if (count > 0)
    {
        float pos[16 * 3];
        float col[16 * 3];
        float pow[16];
        for (int i = 0; i < count; ++i)
        {
            pos[i * 3 + 0] = lights[i].pos.x;
            pos[i * 3 + 1] = lights[i].pos.y;
            pos[i * 3 + 2] = lights[i].pos.z;
            col[i * 3 + 0] = lights[i].color.r;
            col[i * 3 + 1] = lights[i].color.g;
            col[i * 3 + 2] = lights[i].color.b;
            pow[i] = lights[i].power;
        }
        glUniform3fv(glGetUniformLocation(sceneProgram_, "uLightPos"), count, pos);
        glUniform3fv(glGetUniformLocation(sceneProgram_, "uLightColor"), count, col);
        glUniform1fv(glGetUniformLocation(sceneProgram_, "uLightPower"), count, pow);
    }

    glActiveTexture(GL_TEXTURE0);
    glUniform1i(glGetUniformLocation(sceneProgram_, "uTexture"), 0);

    for (Batch& b : batches_)
    {
        if (b.vao == 0)
            continue;
        glBindTexture(GL_TEXTURE_2D, b.texture);
        glUniform3fv(glGetUniformLocation(sceneProgram_, "uTint"), 1, glm::value_ptr(b.tint));
        glUniform1f(glGetUniformLocation(sceneProgram_, "uEmissive"), b.emissive);
        glBindVertexArray(b.vao);
        glDrawArrays(GL_TRIANGLES, 0, b.vertexCount);
    }

    glBindVertexArray(0);

    // ------------------------------------------------------- light halos
    std::vector<GlowVertex> halos;
    halos.reserve(level.lamps.size() * 6);
    glm::vec3 right = glm::normalize(glm::cross(camera.Front, camera.Up));
    glm::vec3 up = camera.Up;
    for (const Lamp& l : level.lamps)
    {
        float power = lampPower(l, time);
        if (power < 0.05f)
            continue;
        float dist = glm::length(l.pos - camera.Position);
        if (dist > 42.0f)
            continue;

        float size = 0.85f + power * 0.55f;
        glm::vec3 c = l.pos - camera.Up * 0.18f;
        glm::vec3 a = c - right * size - up * size;
        glm::vec3 b = c + right * size - up * size;
        glm::vec3 d = c + right * size + up * size;
        glm::vec3 e = c - right * size + up * size;

        float fade = std::min(1.0f, power * 0.9f);
        glm::vec4 col(l.color.r * 0.85f, l.color.g * 0.75f, l.color.b * 0.5f, 0.55f * fade);

        halos.push_back({a, glm::vec2(0.0f, 0.0f), col});
        halos.push_back({b, glm::vec2(1.0f, 0.0f), col});
        halos.push_back({d, glm::vec2(1.0f, 1.0f), col});
        halos.push_back({a, glm::vec2(0.0f, 0.0f), col});
        halos.push_back({d, glm::vec2(1.0f, 1.0f), col});
        halos.push_back({e, glm::vec2(0.0f, 1.0f), col});
    }

    if (!halos.empty())
    {
        glUseProgram(glowProgram_);
        glUniformMatrix4fv(glGetUniformLocation(glowProgram_, "uProj"), 1, GL_FALSE, glm::value_ptr(proj));
        glUniformMatrix4fv(glGetUniformLocation(glowProgram_, "uView"), 1, GL_FALSE, glm::value_ptr(view));
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glBindVertexArray(glowVao_);
        glBindBuffer(GL_ARRAY_BUFFER, glowVbo_);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(halos.size() * sizeof(GlowVertex)), halos.data(),
                     GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(halos.size()));
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glBindVertexArray(0);
    }

    drawHud(fbWidth, fbHeight, camera, level, fps);
}

void Renderer::hudQuad(std::vector<HudVertex>& out, float x0, float y0, float x1, float y1, const glm::vec4& c,
                       float u0, float v0, float u1, float v1)
{
    out.push_back({glm::vec2(x0, y0), glm::vec2(u0, v0), c});
    out.push_back({glm::vec2(x1, y0), glm::vec2(u1, v0), c});
    out.push_back({glm::vec2(x1, y1), glm::vec2(u1, v1), c});
    out.push_back({glm::vec2(x0, y0), glm::vec2(u0, v0), c});
    out.push_back({glm::vec2(x1, y1), glm::vec2(u1, v1), c});
    out.push_back({glm::vec2(x0, y1), glm::vec2(u0, v1), c});
}

void Renderer::hudText(std::vector<HudVertex>& out, const std::string& text, float x, float y, float scale,
                       const glm::vec4& color)
{
    float advance = 6.0f * scale;
    float tw = static_cast<float>(proc::kFontW);
    float th = static_cast<float>(proc::kFontH);

    for (size_t i = 0; i < text.size(); ++i)
    {
        char ch = text[i];
        int k = static_cast<int>(ch) - 32;
        if (k < 0 || k >= 95)
            continue;
        int gx = (k % proc::kFontCols) * proc::kFontCell;
        int gy = (k / proc::kFontCols) * proc::kFontCell;

        float px = x + static_cast<float>(i) * advance;
        out.push_back({glm::vec2(px, y), glm::vec2(gx / tw, gy / th), color});
        out.push_back({glm::vec2(px + 5.0f * scale, y), glm::vec2((gx + 5.0f) / tw, gy / th), color});
        out.push_back({glm::vec2(px + 5.0f * scale, y + 7.0f * scale),
                       glm::vec2((gx + 5.0f) / tw, (gy + 7.0f) / th), color});
        out.push_back({glm::vec2(px, y), glm::vec2(gx / tw, gy / th), color});
        out.push_back({glm::vec2(px + 5.0f * scale, y + 7.0f * scale),
                       glm::vec2((gx + 5.0f) / tw, (gy + 7.0f) / th), color});
        out.push_back({glm::vec2(px, y + 7.0f * scale), glm::vec2(gx / tw, (gy + 7.0f) / th), color});
    }
}

void Renderer::buildHud(int width, int height, const Camera& camera, const Level& level, float fps)
{
    hudSolid_.clear();
    hudText_.clear();

    const float pad = 12.0f;

    // top-left readout
    char line1[160];
    char line2[160];
    std::snprintf(line1, sizeof(line1), "BACKROOMS  SEED %u", level.seed);
    std::snprintf(line2, sizeof(line2), "FPS %d  |  X %.1f  Y %.2f  Z %.1f", static_cast<int>(fps + 0.5f),
                  camera.Position.x, camera.Position.y, camera.Position.z);

    hudQuad(hudSolid_, pad, pad, pad + 430.0f, pad + 66.0f, glm::vec4(0.0f, 0.0f, 0.0f, 0.42f));
    hudText(hudText_, line1, pad + 12.0f, pad + 10.0f, 2.0f, glm::vec4(0.80f, 0.74f, 0.52f, 0.92f));
    hudText(hudText_, line2, pad + 12.0f, pad + 34.0f, 2.4f, glm::vec4(0.88f, 0.86f, 0.76f, 0.95f));

    // minimap, top right
    float mp = 248.0f;
    float mx = static_cast<float>(width) - pad - mp;
    float my = pad;
    hudQuad(hudSolid_, mx, my, mx + mp, my + mp, glm::vec4(0.02f, 0.025f, 0.02f, 0.55f));
    hudQuad(hudSolid_, mx, my, mx + mp, my + 1.0f, glm::vec4(0.55f, 0.50f, 0.32f, 0.8f));
    hudQuad(hudSolid_, mx, my + mp - 1.0f, mx + mp, my + mp, glm::vec4(0.55f, 0.50f, 0.32f, 0.8f));
    hudQuad(hudSolid_, mx, my, mx + 1.0f, my + mp, glm::vec4(0.55f, 0.50f, 0.32f, 0.8f));
    hudQuad(hudSolid_, mx + mp - 1.0f, my, mx + mp, my + mp, glm::vec4(0.55f, 0.50f, 0.32f, 0.8f));

    float inner = mp - 26.0f;
    float mscale = std::min(inner / (level.W * level.cellSize), inner / (level.H * level.cellSize));
    float ox = mx + 13.0f;
    float oy = my + 13.0f;

    for (int j = 0; j < level.H; ++j)
    {
        for (int i = 0; i < level.W; ++i)
        {
            if (!level.isOpen(i, j))
                continue;
            float x0 = ox + static_cast<float>(i) * level.cellSize * mscale;
            float z0 = oy + static_cast<float>(j) * level.cellSize * mscale;
            float x1 = x0 + level.cellSize * mscale;
            float z1 = z0 + level.cellSize * mscale;

            float light = std::min(1.0f, level.lightLevelAt(i, j) * 0.55f);
            float hN = (level.cellH[level.indexOf(i, j)] - level.hMin) /
                       std::max(0.05f, (level.hMax - level.hMin));
            glm::vec3 base = mixColor(glm::vec3(0.14f, 0.16f, 0.15f), glm::vec3(0.34f, 0.36f, 0.27f), hN);
            glm::vec3 warm(0.86f, 0.74f, 0.42f);
            glm::vec3 c = mixColor(base, warm, light * 0.85f);
            hudQuad(hudSolid_, x0, z0, x1 + 0.5f, z1 + 0.5f, glm::vec4(c, 0.85f));
        }
    }

    for (const Lamp& l : level.lamps)
    {
        if (!l.alive)
            continue;
        float x = ox + l.pos.x * mscale;
        float z = oy + l.pos.z * mscale;
        glm::vec4 c = (l.color.g > l.color.r * 1.2f) ? glm::vec4(0.25f, 0.95f, 0.4f, 0.95f)
                                                    : glm::vec4(1.0f, 0.86f, 0.45f, 0.95f);
        hudQuad(hudSolid_, x - 2.0f, z - 2.0f, x + 2.0f, z + 2.0f, c);
    }

    // player marker
    float px = ox + camera.Position.x * mscale;
    float pz = oy + camera.Position.z * mscale;
    float yaw = glm::radians(camera.Yaw);
    float dx = std::cos(yaw);
    float dz = std::sin(yaw);
    glm::vec2 fwd(px + dx * 9.0f, pz + dz * 9.0f);
    glm::vec2 side(-dz, dx);
    glm::vec4 pc(1.0f, 0.42f, 0.22f, 0.95f);
    auto tri = [&](glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec4 col) {
        hudSolid_.push_back({a, glm::vec2(0.0f), col});
        hudSolid_.push_back({b, glm::vec2(0.0f), col});
        hudSolid_.push_back({c, glm::vec2(0.0f), col});
    };
    tri(fwd, glm::vec2(px, pz) + side * 4.0f - glm::vec2(dx, dz) * 4.0f,
        glm::vec2(px, pz) - side * 4.0f - glm::vec2(dx, dz) * 4.0f, pc);

    hudText(hudText_, "MAP", mx + mp - 58.0f, my + mp - 22.0f, 1.8f, glm::vec4(0.75f, 0.70f, 0.52f, 0.85f));

    // bottom hint
    hudText(hudText_, "WASD MOVE  |  MOUSE LOOK  |  SHIFT RUN  |  F12 SHOT  |  ESC QUIT",
            pad + 4.0f, static_cast<float>(height) - 30.0f, 1.7f, glm::vec4(0.75f, 0.72f, 0.60f, 0.7f));

    // crosshair
    float cx = static_cast<float>(width) * 0.5f;
    float cy = static_cast<float>(height) * 0.5f;
    hudQuad(hudSolid_, cx - 2.0f, cy - 2.0f, cx + 2.0f, cy + 2.0f, glm::vec4(0.9f, 0.86f, 0.7f, 0.35f));
}

void Renderer::drawHud(int width, int height, const Camera& camera, const Level& level, float fps)
{
    buildHud(width, height, camera, level, fps);

    glm::mat4 ortho = glm::ortho(0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, -1.0f, 1.0f);
    glUseProgram(hudProgram_);
    glUniformMatrix4fv(glGetUniformLocation(hudProgram_, "uProj"), 1, GL_FALSE, glm::value_ptr(ortho));
    glUniform1i(glGetUniformLocation(hudProgram_, "uTexture"), 0);

    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    glBindVertexArray(hudVao_);
    glBindBuffer(GL_ARRAY_BUFFER, hudVbo_);

    glUniform1f(glGetUniformLocation(hudProgram_, "uUseTex"), 0.0f);
    glBindTexture(GL_TEXTURE_2D, whiteTexture_);
    if (!hudSolid_.empty())
    {
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(hudSolid_.size() * sizeof(HudVertex)),
                     hudSolid_.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(hudSolid_.size()));
    }

    glUniform1f(glGetUniformLocation(hudProgram_, "uUseTex"), 1.0f);
    glBindTexture(GL_TEXTURE_2D, fontTexture_);
    if (!hudText_.empty())
    {
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(hudText_.size() * sizeof(HudVertex)),
                     hudText_.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, static_cast<GLsizei>(hudText_.size()));
    }

    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::shutdown()
{
    for (Batch& b : batches_)
    {
        if (b.vbo)
            glDeleteBuffers(1, &b.vbo);
        if (b.vao)
            glDeleteVertexArrays(1, &b.vao);
    }
    batches_.clear();
}
