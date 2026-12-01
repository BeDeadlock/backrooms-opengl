#include "Textures.h"
#include "Font.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace
{
constexpr float kPi = 3.14159265358979f;

float hash2(int x, int y, int s)
{
    uint32_t h = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u +
                 static_cast<uint32_t>(s) * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return static_cast<float>(h & 0xFFFFFFu) / 16777216.0f;
}

float smoothstep01(float t)
{
    return t * t * (3.0f - 2.0f * t);
}

float valueNoise(float x, float y, int seed)
{
    int xi = static_cast<int>(std::floor(x));
    int yi = static_cast<int>(std::floor(y));
    float fx = smoothstep01(x - static_cast<float>(xi));
    float fy = smoothstep01(y - static_cast<float>(yi));
    float a = hash2(xi, yi, seed);
    float b = hash2(xi + 1, yi, seed);
    float c = hash2(xi, yi + 1, seed);
    float d = hash2(xi + 1, yi + 1, seed);
    return a * (1.0f - fx) * (1.0f - fy) + b * fx * (1.0f - fy) + c * (1.0f - fx) * fy + d * fx * fy;
}

float fbm(float x, float y, int octaves, int seed)
{
    float sum = 0.0f;
    float amp = 0.5f;
    float freq = 1.0f;
    for (int o = 0; o < octaves; ++o)
    {
        sum += valueNoise(x * freq, y * freq, seed + o * 37) * amp;
        freq *= 2.03f;
        amp *= 0.5f;
    }
    return sum;
}

struct Img
{
    int w = 0;
    int h = 0;
    std::vector<unsigned char> data;
};

void setPx(Img& img, int x, int y, float r, float g, float b, float a = 1.0f)
{
    if (x < 0 || y < 0 || x >= img.w || y >= img.h)
        return;
    size_t o = (static_cast<size_t>(y) * img.w + x) * 4;
    img.data[o + 0] = static_cast<unsigned char>(std::clamp(r, 0.0f, 1.0f) * 255.0f + 0.5f);
    img.data[o + 1] = static_cast<unsigned char>(std::clamp(g, 0.0f, 1.0f) * 255.0f + 0.5f);
    img.data[o + 2] = static_cast<unsigned char>(std::clamp(b, 0.0f, 1.0f) * 255.0f + 0.5f);
    img.data[o + 3] = static_cast<unsigned char>(std::clamp(a, 0.0f, 1.0f) * 255.0f + 0.5f);
}

Img newImg(int w, int h)
{
    Img img;
    img.w = w;
    img.h = h;
    img.data.assign(static_cast<size_t>(w) * h * 4, 0);
    return img;
}

// ---------------------------------------------------------------- wallpaper
Img buildWallpaper(int variant)
{
    const int S = 512;
    Img img = newImg(S, S);
    for (int y = 0; y < S; ++y)
    {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x)
        {
            float u = static_cast<float>(x) / S;
            float r = 0.76f, g = 0.70f, b = 0.50f;

            // thin vertical stripes of the wall covering
            float stripe = std::sin(u * 2.0f * kPi * 26.0f);
            float stripeMix = 0.030f * stripe;

            // paper fibre
            float fibre = fbm(u * 26.0f, v * 26.0f, 4, 7) - 0.5f;

            r += stripeMix + fibre * 0.09f;
            g += stripeMix + fibre * 0.09f;
            b += stripeMix * 0.8f + fibre * 0.08f;

            // glue seam between two rolls of paper
            float seam = std::abs(v - 0.497f);
            if (seam < 0.006f)
            {
                float k = 1.0f - seam / 0.006f;
                r -= 0.10f * k;
                g -= 0.10f * k;
                b -= 0.09f * k;
            }

            // damp stains, stronger near the skirting board
            float stain = fbm(u * 4.0f + 11.0f, v * 4.0f + 3.0f, 5, 21);
            if (stain > 0.56f)
            {
                float k = std::min(1.0f, (stain - 0.56f) * 2.6f) * (0.25f + 0.75f * (1.0f - v));
                r = r * (1.0f - k * 0.55f) + 0.30f * k * 0.55f;
                g = g * (1.0f - k * 0.55f) + 0.27f * k * 0.55f;
                b = b * (1.0f - k * 0.55f) + 0.17f * k * 0.55f;
            }

            // darkening towards the floor and the ceiling
            float band = 1.0f;
            if (v < 0.10f)
                band *= 0.80f + 6.0f * v;
            if (v > 0.90f)
                band *= 1.0f - 2.5f * (v - 0.90f);

            if (variant == 1)
            {
                // one closed doorway per wall tile, printed straight onto the paper
                const float doorU0 = 0.28f;
                const float doorU1 = 0.60f;
                const float doorV1 = 0.70f;
                bool inLeaf = (u > doorU0 && u < doorU1 && v > 0.0f && v < doorV1);
                bool inFrame = (u > doorU0 - 0.025f && u < doorU1 + 0.025f && v < doorV1 + 0.025f);

                if (inLeaf)
                {
                    float k = v / doorV1;
                    r = 0.050f * (0.55f + 0.45f * k);
                    g = 0.049f * (0.55f + 0.45f * k);
                    b = 0.046f * (0.55f + 0.45f * k);
                    // a faint reflection along the top edge
                    if (v > doorV1 - 0.02f)
                    {
                        r += 0.05f;
                        g += 0.05f;
                        b += 0.04f;
                    }
                    // door knob
                    float du = u - (doorU1 - 0.03f);
                    float dv = v - 0.36f;
                    if (du * du + dv * dv < 0.0004f)
                    {
                        r = 0.42f;
                        g = 0.38f;
                        b = 0.28f;
                    }
                }
                else if (inFrame)
                {
                    r = 0.46f;
                    g = 0.42f;
                    b = 0.31f;
                }
            }

            setPx(img, x, y, r * band, g * band, b * band);
        }
    }
    return img;
}

// ------------------------------------------------------------------- carpet
Img buildCarpet()
{
    const int S = 512;
    Img img = newImg(S, S);
    for (int y = 0; y < S; ++y)
    {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x)
        {
            float u = static_cast<float>(x) / S;
            float speck = hash2(x, y, 3) - 0.5f;
            float speck2 = hash2(x + 91, y + 17, 5) - 0.5f;
            float fibre = fbm(u * 60.0f, v * 140.0f, 3, 31) - 0.5f;
            float wear = fbm(u * 3.0f + 4.0f, v * 3.0f + 9.0f, 4, 41);

            float r = 0.33f + speck * 0.05f + fibre * 0.05f;
            float g = 0.29f + speck * 0.05f + fibre * 0.05f;
            float b = 0.23f + speck * 0.04f + fibre * 0.04f;

            // carpet tiles: subtle seams every quarter of the texture
            float su = std::abs(u - 0.0f);
            float seam = std::min(std::min(u, 1.0f - u), 0.5f);
            if (seam < 0.004f || std::abs(u - 0.25f) < 0.004f || std::abs(u - 0.5f) < 0.004f ||
                std::abs(u - 0.75f) < 0.004f || std::abs(v - 0.25f) < 0.004f || std::abs(v - 0.5f) < 0.004f ||
                std::abs(v - 0.75f) < 0.004f)
            {
                r *= 0.82f;
                g *= 0.82f;
                b *= 0.82f;
            }
            (void)su;

            if (wear > 0.60f)
            {
                float k = std::min(1.0f, (wear - 0.60f) * 3.0f) * 0.45f;
                r = r * (1.0f - k) + 0.19f * k;
                g = g * (1.0f - k) + 0.16f * k;
                b = b * (1.0f - k) + 0.12f * k;
            }

            // dark blotches, dust pressed into the pile
            float dirt = hash2(x / 8, y / 8, 13);
            if (dirt > 0.86f)
            {
                r *= 0.85f;
                g *= 0.85f;
                b *= 0.85f;
            }

            r += speck2 * 0.02f;
            setPx(img, x, y, r, g, b);
        }
    }
    return img;
}

// ------------------------------------------------------------------ ceiling
Img buildCeiling()
{
    const int S = 512;
    Img img = newImg(S, S);
    for (int y = 0; y < S; ++y)
    {
        float v = static_cast<float>(y) / S;
        for (int x = 0; x < S; ++x)
        {
            float u = static_cast<float>(x) / S;
            float fibre = fbm(u * 40.0f, v * 40.0f, 3, 61) - 0.5f;
            float r = 0.80f + fibre * 0.05f;
            float g = 0.78f + fibre * 0.05f;
            float b = 0.68f + fibre * 0.05f;

            // mineral fibre tile grid
            float gx = std::min(u, 1.0f - u);
            float gy = std::min(v, 1.0f - v);
            if (gx < 0.008f || gy < 0.008f || std::abs(u - 0.5f) < 0.006f || std::abs(v - 0.5f) < 0.006f)
            {
                r *= 0.72f;
                g *= 0.72f;
                b *= 0.72f;
            }

            // water stains
            float d1 = glm::dot(glm::vec2(u - 0.23f, v - 0.31f), glm::vec2(u - 0.23f, v - 0.31f));
            float d2 = glm::dot(glm::vec2(u - 0.71f, v - 0.62f), glm::vec2(u - 0.71f, v - 0.62f));
            float d3 = glm::dot(glm::vec2(u - 0.44f, v - 0.86f), glm::vec2(u - 0.44f, v - 0.86f));
            float stain = std::exp(-d1 * 90.0f) * 0.6f + std::exp(-d2 * 55.0f) * 0.45f + std::exp(-d3 * 130.0f) * 0.7f;
            if (stain > 0.15f)
            {
                float k = std::min(1.0f, (stain - 0.15f) * 2.0f) * 0.35f;
                r = r * (1.0f - k) + 0.52f * k;
                g = g * (1.0f - k) + 0.45f * k;
                b = b * (1.0f - k) + 0.33f * k;
            }
            setPx(img, x, y, r, g, b);
        }
    }
    return img;
}

// ---------------------------------------------------------------- lamp panel
Img buildLamp()
{
    Img img = newImg(256, 128);
    for (int y = 0; y < 128; ++y)
    {
        for (int x = 0; x < 256; ++x)
        {
            float u = static_cast<float>(x) / 256.0f;
            float v = static_cast<float>(y) / 128.0f;
            float r = 1.0f, g = 0.985f, b = 0.94f;

            // diffuser ribs
            float rib = std::sin(v * kPi * 26.0f);
            r *= 1.0f + rib * 0.03f;
            g *= 1.0f + rib * 0.03f;
            b *= 1.0f + rib * 0.02f;

            // border frame
            if (u < 0.05f || u > 0.95f || v < 0.09f || v > 0.91f)
            {
                r = 0.86f;
                g = 0.84f;
                b = 0.79f;
            }
            // dead / aged ends of the tube
            float edgeDim = 1.0f - 0.5f * std::pow(std::max(0.0f, std::abs(u - 0.5f) * 2.0f - 0.72f) / 0.28f, 2.0f);
            r *= edgeDim;
            g *= edgeDim;
            b *= edgeDim;
            setPx(img, x, y, r, g, b);
        }
    }
    return img;
}

// --------------------------------------------------------------- exit plate
Img buildSign()
{
    Img img = newImg(256, 128);
    const float bgR = 0.02f, bgG = 0.12f, bgB = 0.05f;
    for (int y = 0; y < 128; ++y)
        for (int x = 0; x < 256; ++x)
            setPx(img, x, y, bgR, bgG, bgB);

    // bright green border
    for (int y = 0; y < 128; ++y)
    {
        for (int x = 0; x < 256; ++x)
        {
            if (x < 5 || x > 250 || y < 5 || y > 122)
                setPx(img, x, y, 0.20f, 0.85f, 0.36f);
        }
    }

    // "EXIT" drawn with the built-in 5x7 font, 3 px per pixel
    const char* text = "EXIT";
    int scale = 6;
    int textW = 4 * (5 * scale + scale); // glyph advance 6 px
    int startX = (256 - textW) / 2 + 2;
    int startY = (128 - 7 * scale) / 2;
    for (int i = 0; text[i]; ++i)
    {
        const GlyphDef* gd = findGlyph(text[i]);
        if (!gd)
            continue;
        for (int row = 0; row < 7; ++row)
        {
            const char* rowStr = gd->rows[row];
            for (int col = 0; col < 5 && rowStr[col]; ++col)
            {
                if (rowStr[col] != '#')
                    continue;
                for (int dy = 0; dy < scale; ++dy)
                {
                    for (int dx = 0; dx < scale; ++dx)
                    {
                        int px = startX + i * 6 * scale + col * scale + dx;
                        int py = startY + row * scale + dy;
                        setPx(img, px, py, 0.45f, 1.0f, 0.55f);
                    }
                }
            }
        }
    }
    return img;
}

Img buildFontAtlas()
{
    Img img = newImg(proc::kFontW, proc::kFontH);
    for (int y = 0; y < img.h; ++y)
        for (int x = 0; x < img.w; ++x)
            setPx(img, x, y, 1.0f, 1.0f, 1.0f, 0.0f);

    for (int k = 0; k < 95; ++k)
    {
        char c = static_cast<char>(32 + k);
        const GlyphDef* gd = findGlyph(c);
        if (!gd)
            continue;
        int cx = (k % proc::kFontCols) * proc::kFontCell;
        int cy = (k / proc::kFontCols) * proc::kFontCell;
        for (int row = 0; row < 7; ++row)
        {
            const char* rowStr = gd->rows[row];
            for (int col = 0; col < 5; ++col)
            {
                if (rowStr[col] == '#')
                    setPx(img, cx + col, cy + row, 1.0f, 1.0f, 1.0f, 1.0f);
            }
        }
    }
    return img;
}
} // namespace

namespace proc
{
GLuint upload(int w, int h, const unsigned char* rgba, bool mipmap)
{
    GLuint tex = 0;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmap ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    if (mipmap)
        glGenerateMipmap(GL_TEXTURE_2D);

    float maxAniso = 0.0f;
    glGetFloatv(0x84FF, &maxAniso); // GL_MAX_TEXTURE_MAX_ANISOTROPY
    if (maxAniso > 1.0f)
        glTexParameterf(GL_TEXTURE_2D, 0x84FE, std::min(8.0f, maxAniso));
    glBindTexture(GL_TEXTURE_2D, 0);
    return tex;
}

GLuint white()
{
    unsigned char px[4] = {255, 255, 255, 255};
    return upload(1, 1, px, false);
}

GLuint wallpaper(int variant)
{
    Img img = buildWallpaper(variant);
    return upload(img.w, img.h, img.data.data(), true);
}

GLuint carpet()
{
    Img img = buildCarpet();
    return upload(img.w, img.h, img.data.data(), true);
}

GLuint ceiling()
{
    Img img = buildCeiling();
    return upload(img.w, img.h, img.data.data(), true);
}

GLuint lampPanel()
{
    Img img = buildLamp();
    return upload(img.w, img.h, img.data.data(), true);
}

GLuint exitSign()
{
    Img img = buildSign();
    return upload(img.w, img.h, img.data.data(), true);
}

GLuint fontAtlas()
{
    Img img = buildFontAtlas();
    return upload(img.w, img.h, img.data.data(), false);
}
} // namespace proc
