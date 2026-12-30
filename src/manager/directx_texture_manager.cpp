#include "retronomicon/manager/directx_texture_manager.h"
#include "retronomicon/asset/directx_font_asset.h"
#include "retronomicon/graphics/directx_texture.h"

namespace retronomicon::directx {

graphics::TexturePtr DirectXTextureManager::createTexture(std::shared_ptr<asset::ImageAsset> image) {
    if (!image) return nullptr;
    return std::make_shared<DirectXTexture>(image->getWidth(), image->getHeight(), image->getPixels());
}

graphics::TexturePtr DirectXTextureManager::createTexture(std::shared_ptr<asset::FontAsset> font) {
    const auto atlas = std::dynamic_pointer_cast<DirectXFontAsset>(font);
    if (!atlas || !atlas->isLoaded()) return nullptr;
    return std::make_shared<DirectXTexture>(atlas->getAtlasWidth(), atlas->getAtlasHeight(),
                                            atlas->getAtlasPixels());
}

} // namespace retronomicon::directx
