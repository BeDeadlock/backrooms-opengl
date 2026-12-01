#include "Level.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <random>

namespace
{
constexpr float kSlopeStep = 0.50f;   // floor rise per cell along a ramp (3 m cell => 17 %)
constexpr float kHeightMin = -3.0f;
constexpr float kHeightMax = 3.6f;
constexpr float kEyeLamp = 0.12f;     // lamp panel hangs slightly below the ceiling
}

void Level::dirOffset(int dir, int& dx, int& dz)
{
    dx = 0;
    dz = 0;
    switch (dir)
    {
    case 0: dx = 1; break;
    case 1: dx = -1; break;
    case 2: dz = 1; break;
    default: dz = -1; break;
    }
}

glm::vec3 Level::dirVector(int dir)
{
    int dx, dz;
    dirOffset(dir, dx, dz);
    return glm::vec3(static_cast<float>(dx), 0.0f, static_cast<float>(dz));
}

float Level::yawForDir(int dir)
{
    switch (dir)
    {
    case 0: return 0.0f;
    case 1: return 180.0f;
    case 2: return 90.0f;
    default: return -90.0f;
    }
}

glm::vec3 Level::cellCenter(int i, int j) const
{
    return glm::vec3((static_cast<float>(i) + 0.5f) * cellSize, 0.0f,
                     (static_cast<float>(j) + 0.5f) * cellSize);
}

float Level::cellFloorY(int i, int j) const
{
    if (i < 0 || j < 0 || i >= W || j >= H)
        return 0.0f;
    return cellH[static_cast<size_t>(j) * W + i];
}

float Level::heightAt(float x, float z) const
{
    float gx = x / cellSize;
    float gz = z / cellSize;
    int i = static_cast<int>(std::floor(gx));
    int j = static_cast<int>(std::floor(gz));
    i = std::clamp(i, 0, W - 1);
    j = std::clamp(j, 0, H - 1);
    float u = std::clamp(gx - static_cast<float>(i), 0.0f, 1.0f);
    float v = std::clamp(gz - static_cast<float>(j), 0.0f, 1.0f);

    auto V = [&](int a, int b) { return vh[static_cast<size_t>(b) * (W + 1) + a]; };
    float h0 = V(i, j) * (1.0f - u) + V(i + 1, j) * u;
    float h1 = V(i, j + 1) * (1.0f - u) + V(i + 1, j + 1) * u;
    return h0 * (1.0f - v) + h1 * v;
}

bool Level::hasLineOfSight(const glm::vec3& a, const glm::vec3& b) const
{
    glm::vec3 delta = b - a;
    float len = std::sqrt(delta.x * delta.x + delta.z * delta.z);
    if (len < 1e-4f)
        return true;
    int steps = std::max(2, static_cast<int>(len / 0.3f));
    for (int s = 1; s < steps; ++s)
    {
        float t = static_cast<float>(s) / static_cast<float>(steps);
        float x = a.x + delta.x * t;
        float z = a.z + delta.z * t;
        int i = static_cast<int>(std::floor(x / cellSize));
        int j = static_cast<int>(std::floor(z / cellSize));
        if (!isOpen(i, j))
            return false;
    }
    return true;
}

bool Level::canStand(float x, float z, float radius) const
{
    int i0 = static_cast<int>(std::floor((x - radius) / cellSize));
    int i1 = static_cast<int>(std::floor((x + radius) / cellSize));
    int j0 = static_cast<int>(std::floor((z - radius) / cellSize));
    int j1 = static_cast<int>(std::floor((z + radius) / cellSize));

    for (int j = j0; j <= j1; ++j)
    {
        for (int i = i0; i <= i1; ++i)
        {
            if (isOpen(i, j))
                continue;

            glm::vec2 lo(static_cast<float>(i) * cellSize, static_cast<float>(j) * cellSize);
            glm::vec2 hi(lo.x + cellSize, lo.y + cellSize);
            glm::vec2 p(x, z);
            glm::vec2 c(std::clamp(p.x, lo.x, hi.x), std::clamp(p.y, lo.y, hi.y));
            glm::vec2 d = p - c;
            if (glm::dot(d, d) < radius * radius)
                return false;
        }
    }
    return true;
}

glm::vec3 Level::spawnPos() const
{
    glm::vec3 c = cellCenter(startI, startJ);
    c.y = heightAt(c.x, c.z);
    return c;
}

float Level::spawnYaw() const
{
    for (int d = 0; d < 4; ++d)
    {
        int dx, dz;
        dirOffset(d, dx, dz);
        if (isOpen(startI + dx, startJ + dz))
            return yawForDir(d);
    }
    return 0.0f;
}

float Level::lightLevelAt(int i, int j) const
{
    float sum = 0.0f;
    glm::vec3 c = cellCenter(i, j);
    for (const Lamp& l : lamps)
    {
        if (!l.alive)
            continue;
        float dx = l.pos.x - c.x;
        float dz = l.pos.z - c.z;
        float d2 = dx * dx + dz * dz;
        sum += l.basePower * 1.4f / (1.0f + d2 * 0.55f);
    }
    return sum;
}

void Level::generate(unsigned seedValue)
{
    seed = seedValue;
    std::mt19937 rng(seedValue);

    open.assign(static_cast<size_t>(W) * H, 0);
    cellH.assign(static_cast<size_t>(W) * H, 0.0f);
    vh.assign(static_cast<size_t>(W + 1) * (H + 1), 0.0f);
    lamps.clear();
    doors.clear();
    holes.clear();
    altCells.clear();
    exitSign = DirCell();

    // ---------------------------------------------------------------- maze
    // Perfect maze carved on the odd grid nodes: guarantees full connectivity,
    // many corridors, many turns, and forks (dead ends / branches).
    std::vector<uint8_t> visited(static_cast<size_t>(W) * H, 0);
    std::vector<std::pair<int, int>> stack;
    startI = 1;
    startJ = 1;
    visited[static_cast<size_t>(startJ) * W + startI] = 1;
    open[static_cast<size_t>(startJ) * W + startI] = 1;
    stack.emplace_back(startI, startJ);

    const int step[4][2] = {{2, 0}, {-2, 0}, {0, 2}, {0, -2}};
    while (!stack.empty())
    {
        int i = stack.back().first;
        int j = stack.back().second;
        std::vector<int> options;
        options.reserve(4);
        for (int k = 0; k < 4; ++k)
        {
            int ni = i + step[k][0];
            int nj = j + step[k][1];
            if (ni >= 1 && nj >= 1 && ni <= W - 2 && nj <= H - 2 &&
                !visited[static_cast<size_t>(nj) * W + ni])
                options.push_back(k);
        }
        if (options.empty())
        {
            stack.pop_back();
            continue;
        }
        int k = options[rng() % options.size()];
        int ni = i + step[k][0];
        int nj = j + step[k][1];
        int mi = i + step[k][0] / 2;
        int mj = j + step[k][1] / 2;
        open[static_cast<size_t>(mj) * W + mi] = 1;
        open[static_cast<size_t>(nj) * W + ni] = 1;
        visited[static_cast<size_t>(nj) * W + ni] = 1;
        stack.emplace_back(ni, nj);
    }

    // ------------------------------------------------------- spanning tree
    std::vector<int> parent(static_cast<size_t>(W) * H, -1);
    std::vector<int> depth(static_cast<size_t>(W) * H, 0);
    std::vector<int> order;
    order.reserve(static_cast<size_t>(W) * H);

    std::queue<int> queue;
    int startIdx = indexOf(startI, startJ);
    parent[startIdx] = startIdx;
    queue.push(startIdx);
    while (!queue.empty())
    {
        int cur = queue.front();
        queue.pop();
        order.push_back(cur);
        int ci = cur % W;
        int cj = cur / W;
        for (int d = 0; d < 4; ++d)
        {
            int dx, dz;
            dirOffset(d, dx, dz);
            int ni = ci + dx;
            int nj = cj + dz;
            if (!isOpen(ni, nj))
                continue;
            int nIdx = indexOf(ni, nj);
            if (parent[nIdx] != -1)
                continue;
            parent[nIdx] = cur;
            depth[nIdx] = depth[cur] + 1;
            queue.push(nIdx);
        }
    }
    maxDepth = 0;
    for (int idx : order)
        maxDepth = std::max(maxDepth, depth[idx]);

    // ------------------------------------------------------------- heights
    struct SlopeState
    {
        float h = 0.0f;
        float grade = 0.0f;
        int left = 0;
        int sign = 0;
    };
    std::vector<SlopeState> state(order.size() > 0 ? static_cast<size_t>(W) * H : 0);

    // Pre-pick a few ramp starts so that up-hill, down-hill sections always exist.
    std::vector<int> candidates;
    for (int idx : order)
    {
        int dep = depth[idx];
        if (dep >= 6 && dep <= maxDepth - 7)
            candidates.push_back(idx);
    }
    std::vector<int> rampStarts;
    if (!candidates.empty())
    {
        for (int n = 0; n < 6; ++n)
        {
            int pick = candidates[rng() % candidates.size()];
            if (std::find(rampStarts.begin(), rampStarts.end(), pick) == rampStarts.end())
                rampStarts.push_back(pick);
        }
    }
    // guarantee at least one ascent and one descent
    auto markSign = [&](int sign) {
        if (candidates.empty())
            return;
        for (int tries = 0; tries < 24; ++tries)
        {
            int pick = candidates[rng() % candidates.size()];
            int ci = pick % W;
            int cj = pick / W;
            // only accept cells that continue straight for a few cells
            int d = -1;
            for (int k = 0; k < 4; ++k)
            {
                int dx, dz;
                dirOffset(k, dx, dz);
                if (isOpen(ci + dx, cj + dz))
                {
                    d = k;
                    break;
                }
            }
            if (d < 0)
                continue;
            for (int k = 0; k < 3; ++k)
            {
                int dx, dz;
                dirOffset(d, dx, dz);
                ci += dx;
                cj += dz;
                if (!isOpen(ci, cj))
                    break;
                int idx = indexOf(ci, cj);
                if (depth[idx] > 5 && std::find(rampStarts.begin(), rampStarts.end(), idx) == rampStarts.end())
                {
                    rampStarts.push_back(idx);
                    return;
                }
            }
        }
    };
    markSign(+1);
    markSign(-1);

    state[startIdx].h = 0.0f;
    for (int idx : order)
    {
        int p = parent[idx];
        if (p == -1 || p == idx)
            continue;

        SlopeState s = state[p];
        if (s.left > 0)
        {
            s.h = state[p].h + s.grade;
            s.left -= 1;
            if (s.left == 0)
                s.grade = 0.0f;
        }
        else
        {
            bool forced = std::find(rampStarts.begin(), rampStarts.end(), idx) != rampStarts.end();
            bool spontaneous = depth[idx] > 5 && (rng() % 100) < 5;
            if (forced || spontaneous)
            {
                int sign = (rng() % 2 == 0) ? +1 : -1;
                if (forced && !rampStarts.empty())
                {
                    // the two explicitly marked ramps alternate up / down
                    int pos = static_cast<int>(std::find(rampStarts.begin(), rampStarts.end(), idx) - rampStarts.begin());
                    sign = (pos < 2) ? (pos == 0 ? +1 : -1) : sign;
                }
                int len = 4 + static_cast<int>(rng() % 3);
                float target = s.h + sign * kSlopeStep * static_cast<float>(len);
                if (target > kHeightMax || target < kHeightMin)
                    sign = -sign;
                target = s.h + sign * kSlopeStep * static_cast<float>(len);
                if (target <= kHeightMax && target >= kHeightMin)
                {
                    s.grade = sign * kSlopeStep;
                    s.left = len - 1;
                    s.sign = sign;
                    s.h = state[p].h + s.grade;
                }
            }
        }
        state[idx] = s;
        cellH[idx] = s.h;
    }

    // ----------------------------------------------------- vertex height field
    for (int j = 0; j <= H; ++j)
    {
        for (int i = 0; i <= W; ++i)
        {
            float sum = 0.0f;
            int count = 0;
            for (int dj = -1; dj <= 0; ++dj)
            {
                for (int di = -1; di <= 0; ++di)
                {
                    int ci = i + di;
                    int cj = j + dj;
                    if (isOpen(ci, cj))
                    {
                        sum += cellH[static_cast<size_t>(cj) * W + ci];
                        ++count;
                    }
                }
            }
            vh[static_cast<size_t>(j) * (W + 1) + i] = count > 0 ? sum / static_cast<float>(count) : 0.0f;
        }
    }

    // ------------------------------------------------------------- statistics
    openCount = 0;
    junctionCount = 0;
    slopeUpCells = 0;
    slopeDownCells = 0;
    flatCells = 0;
    straightSegments = 0;
    hMin = 1e9f;
    hMax = -1e9f;

    for (int j = 0; j < H; ++j)
    {
        for (int i = 0; i < W; ++i)
        {
            if (!isOpen(i, j))
                continue;
            ++openCount;
            int openNeighbours = 0;
            for (int d = 0; d < 4; ++d)
            {
                int dx, dz;
                dirOffset(d, dx, dz);
                if (isOpen(i + dx, j + dz))
                    ++openNeighbours;
            }
            if (openNeighbours >= 3)
                ++junctionCount;

            int idx = indexOf(i, j);
            int p = parent[idx];
            float diff = (p >= 0 && p != idx) ? cellH[idx] - cellH[p] : 0.0f;
            if (diff > 0.08f)
                ++slopeUpCells;
            else if (diff < -0.08f)
                ++slopeDownCells;
            else
                ++flatCells;

            hMin = std::min(hMin, cellH[idx]);
            hMax = std::max(hMax, cellH[idx]);
        }
    }

    // count maximal straight corridor runs
    for (int j = 0; j < H; ++j)
    {
        for (int i = 0; i < W; ++i)
        {
            bool cur = isOpen(i, j) && isOpen(i - 1, j) && isOpen(i + 1, j) &&
                       !isOpen(i, j - 1) && !isOpen(i, j + 1);
            bool prev = isOpen(i - 1, j) && isOpen(i - 2, j) && !isOpen(i - 1, j - 1) &&
                        !isOpen(i - 1, j + 1);
            if (cur && !prev)
                ++straightSegments;
        }
    }
    for (int i = 0; i < W; ++i)
    {
        for (int j = 0; j < H; ++j)
        {
            bool cur = isOpen(i, j) && isOpen(i, j - 1) && isOpen(i, j + 1) &&
                       !isOpen(i - 1, j) && !isOpen(i + 1, j);
            bool prev = isOpen(i, j - 1) && isOpen(i, j - 2) && !isOpen(i - 1, j - 1) &&
                        !isOpen(i + 1, j - 1);
            if (cur && !prev)
                ++straightSegments;
        }
    }

    // ---------------------------------------------------------------- lamps
    auto tooClose = [&](int ci, int cj, int minDist) {
        for (const Lamp& l : lamps)
        {
            int li = static_cast<int>(std::floor(l.pos.x / cellSize));
            int lj = static_cast<int>(std::floor(l.pos.z / cellSize));
            if (std::abs(li - ci) <= minDist && std::abs(lj - cj) <= minDist)
                return true;
        }
        return false;
    };

    std::vector<int> lampCells;
    for (int idx : order)
    {
        int i = idx % W;
        int j = idx / W;
        if (depth[idx] < 2 || tooClose(i, j, 1))
            continue;
        int chance = 44;
        if (static_cast<int>(rng() % 100) >= chance)
            continue;
        if (lamps.size() >= 120)
            break;

        Lamp l;
        l.pos = cellCenter(i, j);
        l.pos.y = heightAt(l.pos.x, l.pos.z) + ceilingHeight - kEyeLamp;
        l.alongX = isOpen(i + 1, j) || isOpen(i - 1, j);
        l.alive = (rng() % 100) < 78;
        l.basePower = 1.35f + static_cast<float>(rng() % 100) / 100.0f * 0.5f;
        l.phase = static_cast<float>(rng() % 1000) / 1000.0f * 6.283f;
        l.speed = 0.6f + static_cast<float>(rng() % 100) / 100.0f * 1.4f;
        l.slowPhase = static_cast<float>(rng() % 1000) / 1000.0f * 6.283f;
        lamps.push_back(l);
        lampCells.push_back(idx);
    }

    // make sure the start area is lit and that the level contains dark stretches
    {
        int aliveCount = 0;
        for (const Lamp& l : lamps)
            if (l.alive)
                ++aliveCount;
        if (aliveCount < 3 && !lamps.empty())
            lamps[0].alive = true;

        int startCell = indexOf(startI, startJ);
        if (startCell >= 0)
        {
            bool nearLight = false;
            for (const Lamp& l : lamps)
            {
                float d = glm::distance(glm::vec2(l.pos.x, l.pos.z), glm::vec2(cellCenter(startI, startJ).x, cellCenter(startI, startJ).z));
                if (d < 12.0f)
                    nearLight = true;
            }
            if (!nearLight)
            {
                Lamp l;
                l.pos = cellCenter(startI, startJ);
                l.pos.y = heightAt(l.pos.x, l.pos.z) + ceilingHeight - kEyeLamp;
                l.alongX = true;
                l.alive = true;
                l.basePower = 1.9f;
                l.phase = 1.0f;
                l.speed = 0.7f;
                lamps.push_back(l);
            }
        }
    }

    // ---------------------------------------------------------------- doors
    int doorTries = 0;
    while (static_cast<int>(doors.size()) < 7 && doorTries < 400)
    {
        ++doorTries;
        int idx = order[rng() % order.size()];
        int i = idx % W;
        int j = idx / W;
        if (depth[idx] < 4)
            continue;
        int d = static_cast<int>(rng() % 4);
        int dx, dz;
        dirOffset(d, dx, dz);
        if (isOpen(i + dx, j + dz))
            continue;
        bool clash = false;
        for (const DirCell& dc : doors)
        {
            if (std::abs(dc.i - i) <= 3 && std::abs(dc.j - j) <= 3)
            {
                clash = true;
                break;
            }
        }
        if (clash)
            continue;
        doors.push_back({i, j, d});
    }

    // -------------------------------------------------------- ceiling holes
    {
        int tries = 0;
        std::vector<int> holeCells;
        while (static_cast<int>(holes.size()) < 3 && tries < 300)
        {
            ++tries;
            int idx = order[rng() % order.size()];
            int i = idx % W;
            int j = idx / W;
            if (depth[idx] < 12)
                continue;
            bool clash = false;
            for (int hc : holes)
            {
                int hi = hc % W;
                int hj = hc / W;
                if (std::abs(hi - i) <= 5 && std::abs(hj - j) <= 5)
                {
                    clash = true;
                    break;
                }
            }
            if (clash)
                continue;
            holes.push_back(idx);
            holeCells.push_back(idx);
        }
    }

    // ------------------------------------------------------------- exit sign
    {
        for (int tries = 0; tries < 200; ++tries)
        {
            int idx = order[rng() % order.size()];
            int i = idx % W;
            int j = idx / W;
            if (depth[idx] < 3 || depth[idx] > 14)
                continue;
            for (int d = 0; d < 4; ++d)
            {
                int dx, dz;
                dirOffset(d, dx, dz);
                if (isOpen(i + dx, j + dz))
                    continue;
                exitSign = {i, j, d};
                break;
            }
            if (exitSign.i >= 0)
                break;
        }
        if (exitSign.i < 0)
        {
            exitSign = {startI, startJ, 1};
        }

        Lamp l;
        glm::vec3 c = cellCenter(exitSign.i, exitSign.j);
        glm::vec3 dirv = dirVector(exitSign.dir);
        l.pos = glm::vec3(c.x + dirv.x * 1.15f, heightAt(c.x, c.z) + 2.35f, c.z + dirv.z * 1.15f);
        l.color = glm::vec3(0.28f, 0.95f, 0.45f);
        l.basePower = 0.55f;
        l.alive = true;
        l.phase = 0.0f;
        l.speed = 0.35f;
        l.slowPhase = 0.0f;
        lamps.push_back(l);
    }

    // ------------------------------------------------- repeated-door wallpaper
    {
        // longest plain corridor stays available for the "endless hallway" view
        struct Run
        {
            int i = 0;
            int j = 0;
            int len = 0;
            int dir = 0;
        };
        std::vector<Run> runs;
        for (int j = 1; j < H - 1; ++j)
        {
            int i = 1;
            while (i < W - 1)
            {
                bool member = isOpen(i, j) && isOpen(i + 1, j) && !isOpen(i, j - 1) && !isOpen(i, j + 1);
                if (!member)
                {
                    ++i;
                    continue;
                }
                int start = i;
                int len = 0;
                while (i < W - 1 && isOpen(i, j) && isOpen(i + 1, j) && !isOpen(i, j - 1) && !isOpen(i, j + 1))
                {
                    ++len;
                    ++i;
                }
                if (len >= 3)
                    runs.push_back({start, j, len, 0});
            }
        }
        for (int i = 1; i < W - 1; ++i)
        {
            int j = 1;
            while (j < H - 1)
            {
                bool member = isOpen(i, j) && isOpen(i, j + 1) && !isOpen(i - 1, j) && !isOpen(i + 1, j);
                if (!member)
                {
                    ++j;
                    continue;
                }
                int start = j;
                int len = 0;
                while (j < H - 1 && isOpen(i, j) && isOpen(i, j + 1) && !isOpen(i - 1, j) && !isOpen(i + 1, j))
                {
                    ++len;
                    ++j;
                }
                if (len >= 3)
                    runs.push_back({i, start, len, 2});
            }
        }
        std::sort(runs.begin(), runs.end(), [](const Run& a, const Run& b) { return a.len > b.len; });
        if (!runs.empty())
        {
            int pick = runs.size() > 1 ? 1 : 0;
            const Run& r = runs[pick];
            for (int k = 0; k < std::min(r.len, 8); ++k)
            {
                int i = r.i + (r.dir == 0 ? k : 0);
                int j = r.j + (r.dir == 2 ? k : 0);
                altCells.push_back(indexOf(i, j));
            }
        }
    }

    // a missing ceiling tile must not leave its fixture hanging in the void
    for (auto it = lamps.begin(); it != lamps.end();)
    {
        int li = static_cast<int>(std::floor(it->pos.x / cellSize));
        int lj = static_cast<int>(std::floor(it->pos.z / cellSize));
        if (std::find(holes.begin(), holes.end(), indexOf(li, lj)) != holes.end())
            it = lamps.erase(it);
        else
            ++it;
    }
}
