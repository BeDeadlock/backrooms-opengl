#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>

#include "Camera.h"
#include "Level.h"
#include "Renderer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

namespace fs = std::filesystem;

static Camera g_camera(glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f), -90.0f, 0.0f);
static float g_lastX = 0.0f;
static float g_lastY = 0.0f;
static bool g_firstMouse = true;

static void mouseCallback(GLFWwindow* window, double xpos, double ypos)
{
    (void)window;
    if (g_firstMouse)
    {
        g_lastX = static_cast<float>(xpos);
        g_lastY = static_cast<float>(ypos);
        g_firstMouse = false;
    }
    float dx = static_cast<float>(xpos) - g_lastX;
    float dy = g_lastY - static_cast<float>(ypos);
    g_lastX = static_cast<float>(xpos);
    g_lastY = static_cast<float>(ypos);
    g_camera.ProcessMouseMovement(dx, dy);
}

static void framebufferSizeCallback(GLFWwindow* window, int width, int height)
{
    (void)window;
    glViewport(0, 0, width, height);
}

// ------------------------------------------------------------------ helpers
struct Player
{
    glm::vec2 pos{0.0f};
    glm::vec2 vel{0.0f};
    float bobPhase = 0.0f;
    float eye = 1.62f;
};

static glm::vec3 eyePosition(const Level& level, float x, float z, float eye = 1.62f)
{
    return glm::vec3(x, level.heightAt(x, z) + eye, z);
}

static float wrapAngle(float deg)
{
    while (deg > 180.0f)
        deg -= 360.0f;
    while (deg < -180.0f)
        deg += 360.0f;
    return deg;
}

// --------------------------------------------------------------------- bmp
#pragma pack(push, 1)
struct BmpFileHeader
{
    uint16_t type;
    uint32_t size;
    uint16_t reserved1;
    uint16_t reserved2;
    uint32_t offset;
};
struct BmpInfoHeader
{
    uint32_t size;
    int32_t width;
    int32_t height;
    uint16_t planes;
    uint16_t bpp;
    uint32_t compression;
    uint32_t imageSize;
    int32_t xppm;
    int32_t yppm;
    uint32_t colorsUsed;
    uint32_t colorsImportant;
};
#pragma pack(pop)

static bool saveBMP(const std::string& path, int width, int height)
{
    std::vector<unsigned char> pixels(static_cast<size_t>(width) * height * 3);
    glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());

    int rowSize = (width * 3 + 3) & ~3;
    BmpFileHeader fh{};
    BmpInfoHeader ih{};
    fh.type = 0x4D42;
    fh.size = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader) + static_cast<uint32_t>(rowSize) * height;
    fh.offset = sizeof(BmpFileHeader) + sizeof(BmpInfoHeader);
    ih.size = sizeof(BmpInfoHeader);
    ih.width = width;
    ih.height = height;
    ih.planes = 1;
    ih.bpp = 24;
    ih.imageSize = static_cast<uint32_t>(rowSize) * height;

    std::ofstream out(path, std::ios::binary);
    if (!out)
        return false;
    out.write(reinterpret_cast<char*>(&fh), sizeof(fh));
    out.write(reinterpret_cast<char*>(&ih), sizeof(ih));

    std::vector<unsigned char> row(rowSize, 0);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            size_t src = (static_cast<size_t>(y) * width + x) * 3;
            row[x * 3 + 0] = pixels[src + 2];
            row[x * 3 + 1] = pixels[src + 1];
            row[x * 3 + 2] = pixels[src + 0];
        }
        out.write(reinterpret_cast<const char*>(row.data()), static_cast<std::streamsize>(row.size()));
    }
    return true;
}

// ------------------------------------------------------------------- poses
struct Pose
{
    std::string name;
    glm::vec3 pos{0.0f};
    float yaw = 0.0f;
    float pitch = 0.0f;
    float time = 0.0f;
};

static std::vector<Pose> buildPoses(Level& level)
{
    std::vector<Pose> poses;

    // 1) longest straight corridor without side openings
    struct Run
    {
        int i = 0;
        int j = 0;
        int len = 0;
        int dir = 0;
    } bestH, bestV;

    for (int j = 1; j < level.H - 1; ++j)
    {
        int run = 0;
        for (int i = 1; i < level.W - 1; ++i)
        {
            bool cell = level.isOpen(i, j) && level.isOpen(i + 1, j) &&
                        !level.isOpen(i, j - 1) && !level.isOpen(i, j + 1);
            if (cell)
            {
                ++run;
                if (run > bestH.len)
                    bestH = {i - run + 1, j, run, 0};
            }
            else
            {
                run = 0;
            }
        }
    }
    for (int i = 1; i < level.W - 1; ++i)
    {
        int run = 0;
        for (int j = 1; j < level.H - 1; ++j)
        {
            bool cell = level.isOpen(i, j) && level.isOpen(i, j + 1) &&
                        !level.isOpen(i - 1, j) && !level.isOpen(i + 1, j);
            if (cell)
            {
                ++run;
                if (run > bestV.len)
                    bestV = {i, j - run + 1, run, 2};
            }
            else
            {
                run = 0;
            }
        }
    }
    Run best = bestH.len >= bestV.len ? bestH : bestV;
    if (best.len > 0)
    {
        glm::vec3 c = level.cellCenter(best.i, best.j);
        poses.push_back({"01_corridor_bright", eyePosition(level, c.x, c.z),
                         Level::yawForDir(best.dir), -1.5f, 4.0f});
    }

    // 2) long downhill ramp, camera at the top looking down the slope
    {
        int bestLen = 0;
        float bestTotal = 0.0f;
        int bi = -1, bj = -1, bd = 0;
        for (int j = 0; j < level.H; ++j)
        {
            for (int i = 0; i < level.W; ++i)
            {
                if (!level.isOpen(i, j))
                    continue;
                for (int d = 0; d < 4; ++d)
                {
                    int dx, dz;
                    Level::dirOffset(d, dx, dz);
                    if (!level.isOpen(i + dx, j + dz))
                        continue;
                    int ci = i, cj = j;
                    float prev = level.cellH[level.indexOf(i, j)];
                    int len = 0;
                    float total = 0.0f;
                    for (int k = 0; k < 8; ++k)
                    {
                        int ni = ci + dx;
                        int nj = cj + dz;
                        if (!level.isOpen(ni, nj))
                            break;
                        float dh = prev - level.cellH[level.indexOf(ni, nj)];
                        if (dh < 0.06f)
                            break;
                        ++len;
                        total += dh;
                        prev = level.cellH[level.indexOf(ni, nj)];
                        ci = ni;
                        cj = nj;
                    }
                    if (len > bestLen || (len == bestLen && total > bestTotal))
                    {
                        bestLen = len;
                        bestTotal = total;
                        bi = i;
                        bj = j;
                        bd = d;
                    }
                }
            }
        }
        if (bi >= 0 && bestLen >= 1)
        {
            // stand one cell before the crest so the whole slope fits in frame
            int dx, dz;
            Level::dirOffset(bd, dx, dz);
            int oi = bi - dx;
            int oj = bj - dz;
            if (level.isOpen(oi, oj))
            {
                bi = oi;
                bj = oj;
            }
            glm::vec3 c = level.cellCenter(bi, bj);
            poses.push_back({"02_ramp_down", eyePosition(level, c.x, c.z), Level::yawForDir(bd), -14.0f, 7.0f});
        }
    }

    // 3) a junction, looking into the fork
    {
        int bi = -1, bj = -1, bd = 0;
        float bestLight = -1.0f;
        for (int j = 1; j < level.H - 1; ++j)
        {
            for (int i = 1; i < level.W - 1; ++i)
            {
                if (!level.isOpen(i, j))
                    continue;
                int cnt = 0;
                int bestDir = -1;
                int bestOpen = -1;
                for (int d = 0; d < 4; ++d)
                {
                    int dx, dz;
                    Level::dirOffset(d, dx, dz);
                    if (!level.isOpen(i + dx, j + dz))
                        continue;
                    ++cnt;
                    int depth = 1;
                    while (level.isOpen(i + dx * (depth + 1), j + dz * (depth + 1)) && depth < 6)
                        ++depth;
                    if (depth > bestOpen)
                    {
                        bestOpen = depth;
                        bestDir = d;
                    }
                }
                float light = level.lightLevelAt(i, j);
                if (cnt >= 3 && bestDir >= 0 && light > bestLight)
                {
                    bestLight = light;
                    bi = i;
                    bj = j;
                    bd = bestDir;
                }
            }
        }
        if (bi >= 0)
        {
            // stand a couple of cells down one branch and look back at the fork
            int dx, dz;
            Level::dirOffset(bd, dx, dz);
            int oi = bi + dx * 2;
            int oj = bj + dz * 2;
            if (!level.isOpen(oi, oj))
            {
                oi = bi + dx;
                oj = bj + dz;
            }
            glm::vec3 c = level.cellCenter(oi, oj);
            poses.push_back({"03_junction", eyePosition(level, c.x, c.z), Level::yawForDir(bd ^ 1), -3.0f, 10.0f});
        }
    }

    // 4) the repeated door wallpaper
    if (!level.altCells.empty())
    {
        int idx = level.altCells[level.altCells.size() / 2];
        int i = idx % level.W;
        int j = idx / level.W;
        int dir = level.isOpen(i + 1, j) ? 0 : (level.isOpen(i, j + 1) ? 2 : 2);
        glm::vec3 c = level.cellCenter(i, j);
        poses.push_back({"04_door_wall", eyePosition(level, c.x, c.z), Level::yawForDir(dir), 0.0f, 13.0f});
    }

    // 5) the darkest stretch that still has a little light
    {
        float dimmest = 1e9f;
        int bi = -1, bj = -1, bd = 0;
        for (int j = 1; j < level.H - 1; ++j)
        {
            for (int i = 1; i < level.W - 1; ++i)
            {
                if (!level.isOpen(i, j))
                    continue;
                float l = level.lightLevelAt(i, j);
                if (l < 0.15f || l > 0.9f)
                    continue;
                if (l < dimmest)
                {
                    for (int d = 0; d < 4; ++d)
                    {
                        int dx, dz;
                        Level::dirOffset(d, dx, dz);
                        if (level.isOpen(i + dx, j + dz))
                        {
                            dimmest = l;
                            bi = i;
                            bj = j;
                            bd = d;
                            break;
                        }
                    }
                }
            }
        }
        if (bi >= 0)
        {
            glm::vec3 c = level.cellCenter(bi, bj);
            poses.push_back({"05_dark_stretch", eyePosition(level, c.x, c.z), Level::yawForDir(bd), 0.0f, 16.0f});
        }
    }

    // 6) the missing ceiling tile, seen from the neighbouring cell
    if (!level.holes.empty())
    {
        int idx = level.holes.front();
        int i = idx % level.W;
        int j = idx / level.W;
        int fromDir = -1;
        for (int d = 0; d < 4; ++d)
        {
            int dx, dz;
            Level::dirOffset(d, dx, dz);
            if (level.isOpen(i + dx, j + dz))
            {
                fromDir = d;
                break;
            }
        }
        glm::vec3 c = level.cellCenter(i, j);
        if (fromDir >= 0)
        {
            glm::vec3 back = Level::dirVector(fromDir);
            int oi = i + static_cast<int>(back.x) * 2;
            int oj = j + static_cast<int>(back.z) * 2;
            if (!level.isOpen(oi, oj))
            {
                oi = i + static_cast<int>(back.x);
                oj = j + static_cast<int>(back.z);
            }
            glm::vec3 p = level.cellCenter(oi, oj);
            poses.push_back({"06_ceiling_void", eyePosition(level, p.x, p.z), Level::yawForDir(fromDir ^ 1),
                             30.0f, 17.0f});
        }
        else
        {
            poses.push_back({"06_ceiling_void", eyePosition(level, c.x, c.z), 0.0f, 42.0f, 17.0f});
        }
    }

    // 7) a door that never opens
    if (!level.doors.empty())
    {
        const DirCell& dc = level.doors.front();
        glm::vec3 c = level.cellCenter(dc.i, dc.j);
        glm::vec3 back = Level::dirVector(dc.dir);
        glm::vec3 eye = eyePosition(level, c.x - back.x * 0.6f, c.z - back.z * 0.6f);
        poses.push_back({"07_fake_door", eye, Level::yawForDir(dc.dir), 2.0f, 18.0f});
    }

    // 8) the green EXIT plate
    if (level.exitSign.i >= 0)
    {
        glm::vec3 c = level.cellCenter(level.exitSign.i, level.exitSign.j);
        glm::vec3 back = Level::dirVector(level.exitSign.dir);
        glm::vec3 eye = eyePosition(level, c.x - back.x * 0.5f, c.z - back.z * 0.5f);
        poses.push_back({"08_exit_sign", eye, Level::yawForDir(level.exitSign.dir), 10.0f, 19.0f});
    }

    return poses;
}

// -------------------------------------------------------------------- input
static void processInput(GLFWwindow* window, Level& level, Player& player, float dt, float time)
{
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    bool w = glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS;
    bool s = glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS;
    bool a = glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS;
    bool d = glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS;
    bool run = glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS ||
               glfwGetKey(window, GLFW_KEY_RIGHT_SHIFT) == GLFW_PRESS;

    float yawRad = glm::radians(g_camera.Yaw);
    glm::vec3 front(std::cos(yawRad), 0.0f, std::sin(yawRad));
    glm::vec3 right = glm::normalize(glm::cross(front, glm::vec3(0.0f, 1.0f, 0.0f)));

    glm::vec2 wish(0.0f);
    if (w)
        wish += glm::vec2(front.x, front.z);
    if (s)
        wish -= glm::vec2(front.x, front.z);
    if (d)
        wish += glm::vec2(right.x, right.z);
    if (a)
        wish -= glm::vec2(right.x, right.z);

    float speed = run ? 5.3f : 3.2f;
    if (glm::length(wish) > 1e-4f)
        wish = glm::normalize(wish) * speed;

    float k = 1.0f - std::exp(-11.0f * dt);
    player.vel += (wish - player.vel) * k;

    glm::vec2 delta = player.vel * dt;
    float len = glm::length(delta);
    int steps = std::max(1, static_cast<int>(std::ceil(len / 0.06f)));
    glm::vec2 step = delta / static_cast<float>(steps);
    const float radius = 0.33f;
    for (int i = 0; i < steps; ++i)
    {
        glm::vec2 cand(player.pos.x + step.x, player.pos.y);
        if (level.canStand(cand.x, cand.y, radius))
            player.pos.x = cand.x;

        cand = glm::vec2(player.pos.x, player.pos.y + step.y);
        if (level.canStand(cand.x, cand.y, radius))
            player.pos.y = cand.y;
    }

    float moveSpeed = glm::length(player.vel);
    float amp = std::min(1.0f, moveSpeed / 3.0f);
    player.bobPhase += dt * (5.4f + moveSpeed * 0.85f) * amp;

    // breathing sway while standing still, walking bob while moving
    float bob = std::sin(player.bobPhase) * 0.030f * amp;
    float breathe = std::sin(time * 1.15f) * 0.006f * (1.0f - amp);

    glm::vec3 head(player.pos.x, level.heightAt(player.pos.x, player.pos.y) + player.eye + bob + breathe,
                   player.pos.y);
    g_camera.Position = head;
}

// ------------------------------------------------------------ shader lookup
static std::string findShaderDir(const char* argv0)
{
    std::vector<fs::path> candidates;
    candidates.push_back(fs::current_path() / "shaders");
    if (argv0)
    {
        fs::path exe = fs::absolute(fs::path(argv0)).parent_path();
        candidates.push_back(exe / "shaders");
        candidates.push_back(exe / ".." / "shaders");
        candidates.push_back(exe / ".." / ".." / "shaders");
    }
#ifdef BACKROOMS_SOURCE_DIR
    candidates.push_back(fs::path(BACKROOMS_SOURCE_DIR) / "shaders");
#endif
    for (const fs::path& p : candidates)
    {
        if (fs::exists(p / "scene.frag"))
            return p.string();
    }
    return "shaders";
}

int main(int argc, char** argv)
{
    std::string shotDir;
    unsigned seedValue = 0u;
    bool shotMode = false;
    int winW = 1600;
    int winH = 900;

    for (int i = 1; i < argc; ++i)
    {
        std::string a = argv[i];
        if (a == "--shots" && i + 1 < argc)
        {
            shotMode = true;
            shotDir = argv[++i];
        }
        else if (a == "--seed" && i + 1 < argc)
        {
            seedValue = static_cast<unsigned>(std::atoi(argv[++i]));
        }
        else if (a == "--width" && i + 1 < argc)
        {
            winW = std::atoi(argv[++i]);
        }
        else if (a == "--height" && i + 1 < argc)
        {
            winH = std::atoi(argv[++i]);
        }
    }
    if (seedValue == 0u)
        seedValue = static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count());

    glfwInit();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
    if (shotMode)
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    GLFWwindow* window = glfwCreateWindow(winW, winH, "Backrooms // Level 0", nullptr, nullptr);
    if (!window)
    {
        std::printf("Failed to create GLFW window\n");
        glfwTerminate();
        return -1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(shotMode ? 0 : 1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress)))
    {
        std::printf("Failed to initialise GLAD\n");
        glfwTerminate();
        return -1;
    }
    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);

    Level level;
    level.generate(seedValue);
    std::printf("[level] seed %u | open cells %d | straight segments %d | junctions %d\n", level.seed,
                level.openCount, level.straightSegments, level.junctionCount);
    std::printf("[level] slope up cells %d | slope down cells %d | flat cells %d | height %.2f .. %.2f\n",
                level.slopeUpCells, level.slopeDownCells, level.flatCells, level.hMin, level.hMax);
    std::printf("[level] lamps %d | fake doors %d | ceiling gaps %d\n", static_cast<int>(level.lamps.size()),
                static_cast<int>(level.doors.size()), static_cast<int>(level.holes.size()));

    Renderer renderer;
    std::string shaderDir = findShaderDir(argc > 0 ? argv[0] : nullptr);
    if (!renderer.init(level, shaderDir))
    {
        std::printf("Renderer init failed (shader dir: %s)\n", shaderDir.c_str());
        glfwTerminate();
        return -1;
    }
    std::printf("[render] shaders: %s\n", shaderDir.c_str());

    glm::vec3 spawn = level.spawnPos();
    Player player;
    player.pos = glm::vec2(spawn.x, spawn.z);
    g_camera.Position = eyePosition(level, spawn.x, spawn.z);
    g_camera.Yaw = level.spawnYaw();
    g_camera.Pitch = -2.0f;
    g_camera.Zoom = 62.0f;
    g_camera.MovementSpeed = 3.2f;
    g_camera.MouseSensitivity = 0.11f;
    g_camera.ProcessMouseMovement(0.0f, 0.0f);

    if (shotMode)
    {
        glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_NORMAL);
        fs::create_directories(shotDir);

        std::vector<Pose> poses = buildPoses(level);
        std::printf("[shots] %d poses\n", static_cast<int>(poses.size()));

        int fbW = 0, fbH = 0;
        glfwGetFramebufferSize(window, &fbW, &fbH);

        for (const Pose& p : poses)
        {
            g_camera.Position = p.pos;
            g_camera.Yaw = wrapAngle(p.yaw);
            g_camera.Pitch = p.pitch;
            g_camera.ProcessMouseMovement(0.0f, 0.0f);

            // a few warm-up frames, measured so the HUD can show a real FPS number
            double acc = 0.0;
            for (int k = 0; k < 3; ++k)
            {
                auto t0 = std::chrono::high_resolution_clock::now();
                renderer.drawScene(g_camera, level, fbW, fbH, p.time + k * 0.016f, 60.0f);
                glfwSwapBuffers(window);
                glfwPollEvents();
                std::this_thread::sleep_for(std::chrono::milliseconds(6));
                auto t1 = std::chrono::high_resolution_clock::now();
                acc += std::chrono::duration<double, std::milli>(t1 - t0).count();
            }
            float fps = static_cast<float>(1000.0 / std::max(1.0, acc / 3.0));

            renderer.drawScene(g_camera, level, fbW, fbH, p.time, fps);
            glFinish();
            glfwSwapBuffers(window);
            glFinish();
            std::string path = (fs::path(shotDir) / (p.name + ".bmp")).string();
            if (!saveBMP(path, fbW, fbH))
                std::printf("[shots] failed to write %s\n", path.c_str());
            else
                std::printf("[shots] %s  fps %.0f  eye (%.1f, %.2f, %.1f)\n", path.c_str(), fps, p.pos.x,
                            p.pos.y, p.pos.z);
        }

        renderer.shutdown();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 0;
    }

    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
    glfwSetWindowUserPointer(window, &player);

    float lastFrame = static_cast<float>(glfwGetTime());
    float timeAccum = 0.0f;
    float fpsTimer = 0.0f;
    int frameCount = 0;
    float fpsValue = 60.0f;
    int shotCounter = 0;

    while (!glfwWindowShouldClose(window))
    {
        float now = static_cast<float>(glfwGetTime());
        float dt = std::min(0.05f, now - lastFrame);
        lastFrame = now;
        timeAccum += dt;

        processInput(window, level, player, dt, timeAccum);

        if (glfwGetKey(window, GLFW_KEY_F12) == GLFW_PRESS)
        {
            int fbW = 0, fbH = 0;
            glfwGetFramebufferSize(window, &fbW, &fbH);
            fs::create_directories("screenshots");
            char name[64];
            std::snprintf(name, sizeof(name), "screenshots/frame_%03d.bmp", shotCounter++);
            renderer.drawScene(g_camera, level, fbW, fbH, timeAccum, fpsValue);
            glFinish();
            glfwSwapBuffers(window);
            glFinish();
            if (saveBMP(name, fbW, fbH))
                std::printf("[shot] %s\n", name);
        }

        int fbW = 0, fbH = 0;
        glfwGetFramebufferSize(window, &fbW, &fbH);

        renderer.drawScene(g_camera, level, fbW, fbH, timeAccum, fpsValue);

        glfwSwapBuffers(window);
        glfwPollEvents();

        ++frameCount;
        fpsTimer += dt;
        if (fpsTimer >= 0.35f)
        {
            fpsValue = static_cast<float>(frameCount) / fpsTimer;
            frameCount = 0;
            fpsTimer = 0.0f;

            char title[192];
            std::snprintf(title, sizeof(title), "Backrooms // Level 0 | FPS %.0f | X %.1f  Y %.2f  Z %.1f",
                          fpsValue, g_camera.Position.x, g_camera.Position.y, g_camera.Position.z);
            glfwSetWindowTitle(window, title);
        }
    }

    renderer.shutdown();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
