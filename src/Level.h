#pragma once

#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

// A ceiling fluorescent fixture. Position is the panel center (ceiling level).
struct Lamp
{
    glm::vec3 pos{0.0f};
    glm::vec3 color{1.0f, 0.92f, 0.78f};
    float basePower = 1.6f;
    bool alive = true;
    bool alongX = true;
    float phase = 0.0f;
    float speed = 1.0f;
    float slowPhase = 0.0f;
};

// A cell plus a facing direction (0:+x 1:-x 2:+z 3:-z).
struct DirCell
{
    int i = -1;
    int j = -1;
    int dir = 0;
};

class Level
{
public:
    int W = 27;
    int H = 27;
    float cellSize = 3.0f;
    float ceilingHeight = 3.0f;

    std::vector<uint8_t> open;   // W*H, 1 = walkable cell
    std::vector<float> cellH;    // floor height at the cell center
    std::vector<float> vh;       // (W+1)*(H+1) floor height at grid vertices

    std::vector<Lamp> lamps;
    std::vector<DirCell> doors;  // wall recesses shaped like a door that leads nowhere
    std::vector<int> holes;      // cells whose ceiling tile is missing (black void above)
    DirCell exitSign;            // wall that carries the green EXIT plate
    std::vector<int> altCells;   // cells whose walls use the repeated-door wallpaper

    int startI = 1;
    int startJ = 1;
    unsigned seed = 0u;

    // generation statistics (printed at startup, quoted in the documentation)
    int openCount = 0;
    int junctionCount = 0;
    int straightSegments = 0;
    int slopeUpCells = 0;
    int slopeDownCells = 0;
    int flatCells = 0;
    int maxDepth = 0;
    float hMin = 0.0f;
    float hMax = 0.0f;

    void generate(unsigned seedValue);

    bool isOpen(int i, int j) const
    {
        return i >= 0 && j >= 0 && i < W && j < H && open[static_cast<size_t>(j) * W + i] != 0;
    }

    int indexOf(int i, int j) const { return j * W + i; }
    glm::vec3 cellCenter(int i, int j) const;
    float heightAt(float x, float z) const;
    float cellFloorY(int i, int j) const;
    bool hasLineOfSight(const glm::vec3& a, const glm::vec3& b) const;
    bool canStand(float x, float z, float radius) const;
    glm::vec3 spawnPos() const;
    float spawnYaw() const;
    float lightLevelAt(int i, int j) const;

    // Direction helper: neighbour cell index along dir.
    static void dirOffset(int dir, int& dx, int& dz);
    static glm::vec3 dirVector(int dir);
    static float yawForDir(int dir);
};
