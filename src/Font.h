#pragma once

// A 5x7 bitmap font written directly in code, so the HUD and the EXIT plate
// need no external font or image files.
struct GlyphDef
{
    char ch;
    const char* rows[7];
};

const GlyphDef* findGlyph(char c);
int glyphCellCount();   // number of glyph slots in the atlas
