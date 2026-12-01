#pragma once

#include <glad/glad.h>

namespace proc
{
// Uploads an RGBA8 buffer as a repeating, mipped texture.
GLuint upload(int w, int h, const unsigned char* rgba, bool mipmap = true);
GLuint white();
GLuint wallpaper(int variant);   // 0 = plain wallpaper, 1 = wall of doors
GLuint carpet();
GLuint ceiling();
GLuint lampPanel();
GLuint exitSign();
GLuint fontAtlas();

constexpr int kFontCell = 8;
constexpr int kFontCols = 16;
constexpr int kFontRows = 6;
constexpr int kFontW = kFontCell * kFontCols;
constexpr int kFontH = kFontCell * kFontRows;
}
