#pragma once

#include "retronomicon/asset/font_asset.h"

#include <cstdint>
#include <string>
#include <vector>

namespace retronomicon::directx {

/// Printable ASCII glyphs in one RGBA atlas: white, with the coverage in alpha.
class DirectXFontAsset : public asset::FontAsset {
public:
    using FontAsset::FontAsset;

    bool load() override;
    void unload() override;
    bool isLoaded() const noexcept override { return !m_pixels.empty(); }

    const std::vector<std::uint8_t>& getAtlasPixels() const noexcept { return m_pixels; }
    int getAtlasWidth() const noexcept { return m_atlasWidth; }
    int getAtlasHeight() const noexcept { return m_atlasHeight; }

private:
    std::vector<std::uint8_t> m_pixels;
    int m_atlasWidth = 0;
    int m_atlasHeight = 0;
};

} // namespace retronomicon::directx
