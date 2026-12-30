#pragma once

#include "retronomicon/graphics/texture/texture.h"

#include <cstdint>
#include <memory>
#include <vector>

struct ID3D11Device;
struct ID3D11ShaderResourceView;

namespace retronomicon::directx {

/// RGBA8 pixels, top row first. They are uploaded on the first draw and stay in memory,
/// so textures need no device and survive a renderer restart or a lost device.
class DirectXTexture final : public graphics::Texture {
public:
    /// Expects tightly packed pixels. Throws std::invalid_argument on a size mismatch.
    DirectXTexture(int width, int height, std::vector<std::uint8_t> rgba);
    ~DirectXTexture() override;

    int getWidth() const override { return m_width; }
    int getHeight() const override { return m_height; }
    void bind() const override {} // DirectXRenderer binds textures itself.
    void unbind() const override {}

private:
    friend class DirectXRenderer;
    struct Gpu;
    /// Null if the device was lost.
    ID3D11ShaderResourceView* view(ID3D11Device* device) const;

    int m_width, m_height;
    std::vector<std::uint8_t> m_pixels;
    mutable std::unique_ptr<Gpu> m_gpu;
};

} // namespace retronomicon::directx
