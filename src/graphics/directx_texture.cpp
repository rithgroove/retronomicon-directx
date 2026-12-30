#include "retronomicon/graphics/directx_texture.h"
#include "directx_error.h"

#include <d3d11.h>
#include <wrl/client.h>

namespace retronomicon::directx {
using Microsoft::WRL::ComPtr;

struct DirectXTexture::Gpu {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11ShaderResourceView> view;
};

DirectXTexture::DirectXTexture(int width, int height, std::vector<std::uint8_t> rgba)
    : m_width(width), m_height(height), m_pixels(std::move(rgba)) {
    if (width <= 0 || height <= 0 || std::uint64_t(width) * height * 4 != m_pixels.size())
        throw std::invalid_argument("Expected tightly packed RGBA8 pixels");
}

DirectXTexture::~DirectXTexture() = default;

ID3D11ShaderResourceView* DirectXTexture::view(ID3D11Device* device) const {
    // Holding the device means that a new one can never reuse its address.
    if (m_gpu && m_gpu->device.Get() == device) return m_gpu->view.Get();
    m_gpu.reset();

    D3D11_TEXTURE2D_DESC description{};
    description.Width = m_width;
    description.Height = m_height;
    description.MipLevels = description.ArraySize = 1;
    description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    description.SampleDesc.Count = 1;
    description.Usage = D3D11_USAGE_IMMUTABLE;
    description.BindFlags = D3D11_BIND_SHADER_RESOURCE;
    D3D11_SUBRESOURCE_DATA data{};
    data.pSysMem = m_pixels.data();
    data.SysMemPitch = static_cast<UINT>(m_width) * 4;

    auto gpu = std::make_unique<Gpu>();
    gpu->device = device;
    ComPtr<ID3D11Texture2D> texture;
    HRESULT result = device->CreateTexture2D(&description, &data, &texture);
    if (SUCCEEDED(result)) result = device->CreateShaderResourceView(texture.Get(), nullptr, &gpu->view);
    if (isDeviceLost(result)) return nullptr;
    checkResult(result, "Creating a texture");
    m_gpu = std::move(gpu);
    return m_gpu->view.Get();
}

} // namespace retronomicon::directx
