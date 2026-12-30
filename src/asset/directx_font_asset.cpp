#include "retronomicon/asset/directx_font_asset.h"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <iterator>

// Private to this file, so other drivers and games can carry their own copy.
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

namespace retronomicon::directx {
namespace {
constexpr char firstGlyph = 32, lastGlyph = 126;
constexpr int padding = 2;
}

bool DirectXFontAsset::load() {
    if (isLoaded()) return true;

    std::ifstream file(m_path, std::ios::binary);
    const std::vector<unsigned char> data{std::istreambuf_iterator<char>(file), {}};
    stbtt_fontinfo font;
    if (data.empty() || !stbtt_InitFont(&font, data.data(), 0)) {
        std::cerr << "[DirectXFontAsset] Could not read font: " << m_path << '\n';
        return false;
    }
    const float scale = stbtt_ScaleForPixelHeight(&font, static_cast<float>(m_pointSize));

    // Measure and place every glyph in rows, then draw into an atlas of the final size.
    int atlasWidth = 512, x = padding, y = padding, rowHeight = 0;
    for (char c = firstGlyph; c <= lastGlyph; ++c) {
        int left, top, right, bottom, advance, bearing;
        stbtt_GetCodepointBitmapBox(&font, c, scale, scale, &left, &top, &right, &bottom);
        stbtt_GetCodepointHMetrics(&font, c, &advance, &bearing);
        GlyphMetrics glyph;
        glyph.width = right - left;
        glyph.height = bottom - top;
        glyph.advanceX = static_cast<int>(advance * scale);
        glyph.bearingX = left;
        glyph.bearingY = -top; // Y points down in the engine.
        atlasWidth = std::max(atlasWidth, glyph.width + 2 * padding);
        m_glyphs[c] = glyph;
    }
    for (char c = firstGlyph; c <= lastGlyph; ++c) {
        auto& glyph = m_glyphs[c];
        if (x + glyph.width + padding > atlasWidth) {
            x = padding;
            y += rowHeight + padding;
            rowHeight = 0;
        }
        glyph.atlasX = x;
        glyph.atlasY = y;
        x += glyph.width + padding;
        rowHeight = std::max(rowHeight, glyph.height);
    }
    m_atlasWidth = atlasWidth;
    m_atlasHeight = y + rowHeight + padding;

    std::vector<unsigned char> coverage(std::size_t(m_atlasWidth) * m_atlasHeight);
    for (auto& [c, glyph] : m_glyphs) {
        if (glyph.width > 0 && glyph.height > 0) {
            stbtt_MakeCodepointBitmap(&font, &coverage[std::size_t(glyph.atlasY) * m_atlasWidth + glyph.atlasX],
                                      glyph.width, glyph.height, m_atlasWidth, scale, scale, c);
        }
        glyph.u0 = float(glyph.atlasX) / m_atlasWidth;
        glyph.v0 = float(glyph.atlasY) / m_atlasHeight;
        glyph.u1 = float(glyph.atlasX + glyph.width) / m_atlasWidth;
        glyph.v1 = float(glyph.atlasY + glyph.height) / m_atlasHeight;
    }
    m_pixels.assign(coverage.size() * 4, 255);
    for (std::size_t i = 0; i < coverage.size(); ++i) m_pixels[i * 4 + 3] = coverage[i];
    markMetricsDirty();
    return true;
}

void DirectXFontAsset::unload() {
    m_pixels = {};
    m_atlasWidth = m_atlasHeight = 0;
    m_glyphs.clear();
    markMetricsDirty();
}

} // namespace retronomicon::directx
