#pragma once

#include "retronomicon/manager/texture_manager.h"

namespace retronomicon::directx {

/// Creates textures from images and from a loaded DirectXFontAsset. Needs no device.
/// Returns null for a missing image or a font of another driver.
class DirectXTextureManager : public manager::TextureManager {
public:
    graphics::TexturePtr createTexture(std::shared_ptr<asset::ImageAsset> image) override;
    graphics::TexturePtr createTexture(std::shared_ptr<asset::FontAsset> font) override;
};

} // namespace retronomicon::directx
