#include "retronomicon/graphics/renderer/directx_renderer.h"
#include "retronomicon/graphics/directx_texture.h"
#include "retronomicon/graphics/renderer/quad_parameters.h"
#include "../directx_error.h"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <dxgi1_2.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <iostream>

namespace retronomicon::directx {
using Microsoft::WRL::ComPtr;
using graphics::renderer::QuadParameters;
using graphics::renderer::Viewport;

namespace {
struct Vertex {
    float x, y, u, v, r, g, b, a;
};

constexpr char shaderSource[] = R"(
Texture2D sprite : register(t0);
SamplerState sampling : register(s0);

struct Corner {
    float4 position : SV_Position;
    float2 uv : TEXCOORD;
    nointerpolation float4 tint : COLOR;
};

Corner vertexMain(float2 position : POSITION, float2 uv : TEXCOORD, float4 tint : COLOR) {
    Corner corner;
    corner.position = float4(position, 0, 1);
    corner.uv = uv;
    corner.tint = tint;
    return corner;
}

float4 pixelMain(Corner corner) : SV_Target {
    return sprite.Sample(sampling, corner.uv) * corner.tint;
}
)";

ComPtr<ID3DBlob> compile(const char* entry, const char* profile) {
    ComPtr<ID3DBlob> code, errors;
    const HRESULT result = D3DCompile(shaderSource, sizeof(shaderSource) - 1, nullptr, nullptr, nullptr,
        entry, profile, D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &errors);
    if (FAILED(result) && errors) {
        throw std::runtime_error("Shader compile error: " + std::string(
            static_cast<const char*>(errors->GetBufferPointer()), errors->GetBufferSize()));
    }
    checkResult(result, "Compiling a shader");
    return code;
}
} // namespace

struct DirectXRenderer::State {
    ComPtr<ID3D11Device> device;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<IDXGISwapChain1> chain;
    ComPtr<ID3D11RenderTargetView> target;
    ComPtr<ID3D11VertexShader> vertexShader;
    ComPtr<ID3D11PixelShader> pixelShader;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11SamplerState> samplers[2]; // whole textures, crops
    ComPtr<ID3D11BlendState> blend;
    ComPtr<ID3D11RasterizerState> rasterizer;
    ComPtr<ID3D11Buffer> buffer;
    std::size_t bufferSize = 0, bufferNext = 0; // in vertices

    std::vector<Vertex> vertices;
    Viewport viewport;
    math::Vec2 units;
    std::optional<Viewport> clip;

    ~State() {
        // A window accepts a new swap chain only after the old one is really gone.
        target.Reset();
        chain.Reset();
        if (context) {
            context->ClearState();
            context->Flush();
        }
    }

    void createDevice() {
        const D3D_FEATURE_LEVEL levels[] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_1, D3D_FEATURE_LEVEL_10_0};
        HRESULT result = E_FAIL;
        // WARP is the software renderer that comes with Windows.
        for (const auto driver : {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP}) {
            result = D3D11CreateDevice(nullptr, driver, nullptr, 0, levels, ARRAYSIZE(levels),
                                       D3D11_SDK_VERSION, &device, nullptr, &context);
            if (SUCCEEDED(result)) break;
        }
        checkResult(result, "Creating a Direct3D 11 device");
    }

    void createChain(HWND window) {
        ComPtr<IDXGIDevice> dxgiDevice;
        ComPtr<IDXGIAdapter> adapter;
        ComPtr<IDXGIFactory2> factory;
        checkResult(device.As(&dxgiDevice), "Finding the DXGI device");
        checkResult(dxgiDevice->GetAdapter(&adapter), "Finding the graphics adapter");
        checkResult(adapter->GetParent(IID_PPV_ARGS(&factory)), "Finding the DXGI factory");
        DXGI_SWAP_CHAIN_DESC1 description{};
        description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        description.SampleDesc.Count = 1;
        description.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        description.BufferCount = 2;
        description.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        HRESULT result = factory->CreateSwapChainForHwnd(device.Get(), window, &description, nullptr, nullptr, &chain);
        if (FAILED(result)) { // Before Windows 10
            description.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
            result = factory->CreateSwapChainForHwnd(device.Get(), window, &description, nullptr, nullptr, &chain);
        }
        checkResult(result, "Creating the swap chain");
        // The window handles fullscreen itself.
        factory->MakeWindowAssociation(window, DXGI_MWA_NO_ALT_ENTER | DXGI_MWA_NO_WINDOW_CHANGES);
    }

    void createTarget() {
        ComPtr<ID3D11Texture2D> image;
        checkResult(chain->GetBuffer(0, IID_PPV_ARGS(&image)), "Reading the back buffer");
        checkResult(device->CreateRenderTargetView(image.Get(), nullptr, &target), "Creating the render target");
    }

    void createPipeline() {
        const auto vertexCode = compile("vertexMain", "vs_4_0");
        const auto pixelCode = compile("pixelMain", "ps_4_0");
        checkResult(device->CreateVertexShader(vertexCode->GetBufferPointer(), vertexCode->GetBufferSize(),
                                               nullptr, &vertexShader), "Creating the vertex shader");
        checkResult(device->CreatePixelShader(pixelCode->GetBufferPointer(), pixelCode->GetBufferSize(),
                                              nullptr, &pixelShader), "Creating the pixel shader");
        const D3D11_INPUT_ELEMENT_DESC elements[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, x), D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, offsetof(Vertex, u), D3D11_INPUT_PER_VERTEX_DATA, 0},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, offsetof(Vertex, r), D3D11_INPUT_PER_VERTEX_DATA, 0},
        };
        checkResult(device->CreateInputLayout(elements, ARRAYSIZE(elements), vertexCode->GetBufferPointer(),
                                              vertexCode->GetBufferSize(), &layout), "Creating the vertex layout");

        // Atlas regions must never interpolate across a neighbouring texel.
        D3D11_SAMPLER_DESC sampler{};
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
        sampler.MaxLOD = D3D11_FLOAT32_MAX;
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        checkResult(device->CreateSamplerState(&sampler, &samplers[0]), "Creating a sampler");
        sampler.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
        checkResult(device->CreateSamplerState(&sampler, &samplers[1]), "Creating a sampler");

        D3D11_BLEND_DESC blending{};
        auto& color = blending.RenderTarget[0];
        color.BlendEnable = TRUE;
        color.SrcBlend = D3D11_BLEND_SRC_ALPHA;
        color.DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
        color.SrcBlendAlpha = D3D11_BLEND_ONE;
        color.DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
        color.BlendOp = color.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        color.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        checkResult(device->CreateBlendState(&blending, &blend), "Creating the blend state");

        D3D11_RASTERIZER_DESC raster{};
        raster.FillMode = D3D11_FILL_SOLID;
        raster.CullMode = D3D11_CULL_NONE;
        raster.DepthClipEnable = TRUE;
        raster.ScissorEnable = TRUE;
        checkResult(device->CreateRasterizerState(&raster, &rasterizer), "Creating the rasterizer state");
    }

    // Presenting unbinds the target, so every frame starts by binding everything.
    void bind() {
        const UINT stride = sizeof(Vertex), offset = 0;
        context->OMSetRenderTargets(1, target.GetAddressOf(), nullptr);
        context->OMSetBlendState(blend.Get(), nullptr, 0xFFFFFFFF);
        context->RSSetState(rasterizer.Get());
        context->IASetInputLayout(layout.Get());
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->IASetVertexBuffers(0, 1, buffer.GetAddressOf(), &stride, &offset);
        context->VSSetShader(vertexShader.Get(), nullptr, 0);
        context->PSSetShader(pixelShader.Get(), nullptr, 0);
    }

    void reserve(std::size_t count) {
        if (count <= bufferSize) return;
        const std::size_t size = std::max({count, bufferSize * 2, std::size_t(6 * 4096)});
        D3D11_BUFFER_DESC description{};
        description.ByteWidth = static_cast<UINT>(size * sizeof(Vertex));
        description.Usage = D3D11_USAGE_DYNAMIC;
        description.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        description.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        ComPtr<ID3D11Buffer> next;
        const HRESULT result = device->CreateBuffer(&description, nullptr, &next);
        if (isDeviceLost(result)) return;
        checkResult(result, "Creating the vertex buffer");
        buffer = next;
        bufferSize = size;
        bufferNext = 0;
        const UINT stride = sizeof(Vertex), offset = 0;
        context->IASetVertexBuffers(0, 1, buffer.GetAddressOf(), &stride, &offset);
    }
};

DirectXRenderer::DirectXRenderer(DirectXWindow& window)
    : m_window(window), m_width(window.getWidth()), m_height(window.getHeight()) {}

DirectXRenderer::~DirectXRenderer() = default;

void DirectXRenderer::init() {
    if (m_state) return;
    auto state = std::make_unique<State>();
    state->createDevice();
    state->createChain(m_window.getHandle());
    state->createTarget();
    state->createPipeline();
    DXGI_SWAP_CHAIN_DESC1 description{};
    checkResult(state->chain->GetDesc1(&description), "Reading the output size");
    m_width = static_cast<int>(description.Width);
    m_height = static_cast<int>(description.Height);
    m_state = std::move(state);
    clear();
}

void DirectXRenderer::shutdown() { m_state.reset(); }

void DirectXRenderer::restart() {
    std::cerr << "[DirectXRenderer] The graphics device was lost. Starting again.\n";
    shutdown();
    init();
}

void DirectXRenderer::clear() {
    if (!m_state) return;
    auto& state = *m_state;
    RECT area{};
    GetClientRect(m_window.getHandle(), &area);
    // Keep the last usable size while the window is minimized.
    if (area.right > 0 && area.bottom > 0 && (area.right != m_width || area.bottom != m_height)) {
        state.context->OMSetRenderTargets(0, nullptr, nullptr);
        state.target.Reset(); // The buffers cannot change while something refers to them.
        const HRESULT result = state.chain->ResizeBuffers(0, area.right, area.bottom, DXGI_FORMAT_UNKNOWN, 0);
        if (isDeviceLost(result)) return restart();
        checkResult(result, "Resizing the output");
        m_width = area.right;
        m_height = area.bottom;
        state.createTarget();
    }
    state.bind();
    setViewport({0, 0, m_width, m_height}, math::Vec2(m_width, m_height));
    setClip(std::nullopt);
    const auto& color = graphics::renderer::defaultClearColor;
    const float background[] = {color.r(), color.g(), color.b(), 1.0f};
    state.context->ClearRenderTargetView(state.target.Get(), background);
}

void DirectXRenderer::setViewport(const Viewport& viewport, const math::Vec2& units) {
    if (!m_state || viewport.width <= 0 || viewport.height <= 0 || units.x <= 0 || units.y <= 0) return;
    m_state->viewport = viewport;
    m_state->units = units;
    const D3D11_VIEWPORT area{float(viewport.x), float(viewport.y),
                              float(viewport.width), float(viewport.height), 0, 1};
    m_state->context->RSSetViewports(1, &area);
}

void DirectXRenderer::setClip(const std::optional<Viewport>& area) {
    if (m_state) m_state->clip = area;
}

void DirectXRenderer::show() {
    if (!m_state) return;
    const HRESULT result = m_state->chain->Present(m_vsync ? 1 : 0, 0);
    if (isDeviceLost(result)) return restart();
    checkResult(result, "Presenting the frame");
    // Nothing waits for the display while the window is hidden.
    if (result == DXGI_STATUS_OCCLUDED && m_vsync) Sleep(10);
}

void DirectXRenderer::render(std::shared_ptr<graphics::Texture> texture, const math::Vec2& position,
                             const math::Vec2& scale, float rotation, float alpha) {
    if (!texture) return;
    const float width = float(texture->getWidth()), height = float(texture->getHeight());
    renderQuad(texture, {position.x, position.y, width * scale.x, height * scale.y},
               {0, 0, width, height}, rotation, alpha);
}

void DirectXRenderer::renderQuad(std::shared_ptr<graphics::Texture> texture, const math::Rect& target,
                                 const math::Rect& source, float rotation, float alpha,
                                 const graphics::Color& color) {
    if (!m_state || !texture) return;
    appendQuad(*texture, target, source, rotation, alpha, color, false);
    drawVertices(*texture, QuadParameters(target, source, alpha, color).isCrop(*texture));
}

void DirectXRenderer::renderBatch(const graphics::renderer::DrawCommand* commands, std::size_t count) {
    if (!m_state || count == 0 || !commands[0].texture) return;
    const auto& first = commands[0];
    for (std::size_t i = 0; i < count; ++i) {
        const auto& command = commands[i];
        appendQuad(*first.texture, command.destination, command.source, command.rotation, 1.0f,
                   command.tint, command.flipX);
    }
    drawVertices(*first.texture,
                 QuadParameters(first.destination, first.source, 1, first.tint).isCrop(*first.texture));
}

void DirectXRenderer::appendQuad(const graphics::Texture& texture, const math::Rect& target,
                                 const math::Rect& source, float rotation, float alpha,
                                 const graphics::Color& color, bool flipX) {
    const QuadParameters quad(target, source, alpha, color);
    if (!quad.fits(texture)) return;
    const float radians = rotation * 0.01745329252f;
    const float cosine = std::cos(radians), sine = std::sin(radians);
    const auto& units = m_state->units;
    // Stay just inside a crop. An edge on the centre of a pixel would otherwise
    // show the next picture of an atlas.
    const float inset = quad.isCrop(texture) ? 0.01f : 0.0f;
    const auto corner = [&](float x, float y) {
        // Rotate around the anchor, which sits at the target position.
        const float localX = x * target.getWidth() - quad.pivot.x;
        const float localY = y * target.getHeight() - quad.pivot.y;
        const float drawingX = target.getX() + localX * cosine - localY * sine;
        const float drawingY = target.getY() + localX * sine + localY * cosine;
        return Vertex{2 * drawingX / units.x - 1, 1 - 2 * drawingY / units.y,
            (quad.source.getX() + inset + (flipX ? 1 - x : x) * (quad.source.getWidth() - 2 * inset)) / texture.getWidth(),
            (quad.source.getY() + inset + y * (quad.source.getHeight() - 2 * inset)) / texture.getHeight(),
            quad.tint.r(), quad.tint.g(), quad.tint.b(), quad.tint.a()};
    };
    const Vertex topLeft = corner(0, 0), topRight = corner(1, 0);
    const Vertex bottomLeft = corner(0, 1), bottomRight = corner(1, 1);
    m_state->vertices.insert(m_state->vertices.end(),
                             {bottomLeft, topRight, topLeft, bottomLeft, bottomRight, topRight});
}

void DirectXRenderer::drawVertices(const graphics::Texture& texture, bool crop) {
    auto& state = *m_state;
    struct Finish { // The queued vertices belong to this draw, whatever happens to it.
        std::vector<Vertex>& vertices;
        ~Finish() { vertices.clear(); }
    } finish{state.vertices};
    const std::size_t count = state.vertices.size();
    if (count == 0) return;
    const auto* sprite = dynamic_cast<const DirectXTexture*>(&texture);
    if (!sprite) {
        std::cerr << "[DirectXRenderer] The texture belongs to another driver\n";
        return;
    }

    const auto& view = state.viewport;
    const Viewport limit = state.clip.value_or(view);
    const D3D11_RECT scissor{
        std::max({0, view.x, limit.x}), std::max({0, view.y, limit.y}),
        std::min({m_width, view.x + view.width, limit.x + limit.width}),
        std::min({m_height, view.y + view.height, limit.y + limit.height})};
    if (scissor.left >= scissor.right || scissor.top >= scissor.bottom) return;

    // After a lost device these calls fail until show() starts a new one.
    auto* resource = sprite->view(state.device.Get());
    state.reserve(count);
    if (!resource || count > state.bufferSize) return;

    // Append without waiting for earlier draws. A full buffer is replaced as a whole,
    // which leaves the old one to the draws still in flight.
    const bool fits = state.bufferNext > 0 && state.bufferNext + count <= state.bufferSize;
    if (!fits) state.bufferNext = 0;
    D3D11_MAPPED_SUBRESOURCE memory{};
    if (FAILED(state.context->Map(state.buffer.Get(), 0,
            fits ? D3D11_MAP_WRITE_NO_OVERWRITE : D3D11_MAP_WRITE_DISCARD, 0, &memory))) return;
    std::memcpy(static_cast<Vertex*>(memory.pData) + state.bufferNext, state.vertices.data(), count * sizeof(Vertex));
    state.context->Unmap(state.buffer.Get(), 0);

    state.context->RSSetScissorRects(1, &scissor);
    state.context->PSSetShaderResources(0, 1, &resource);
    state.context->PSSetSamplers(0, 1, state.samplers[crop].GetAddressOf());
    state.context->Draw(static_cast<UINT>(count), static_cast<UINT>(state.bufferNext));
    state.bufferNext += count;
}

std::vector<std::uint8_t> DirectXRenderer::readPixels() {
    if (!m_state) return {};
    auto& state = *m_state;
    ComPtr<ID3D11Texture2D> image, copy;
    checkResult(state.chain->GetBuffer(0, IID_PPV_ARGS(&image)), "Reading the back buffer");
    D3D11_TEXTURE2D_DESC description{};
    image->GetDesc(&description);
    description.Usage = D3D11_USAGE_STAGING;
    description.BindFlags = description.MiscFlags = 0;
    description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    checkResult(state.device->CreateTexture2D(&description, nullptr, &copy), "Creating the readback texture");
    state.context->CopyResource(copy.Get(), image.Get());
    D3D11_MAPPED_SUBRESOURCE memory{};
    checkResult(state.context->Map(copy.Get(), 0, D3D11_MAP_READ, 0, &memory), "Reading the frame");
    const std::size_t row = std::size_t(description.Width) * 4;
    std::vector<std::uint8_t> pixels(row * description.Height);
    for (UINT y = 0; y < description.Height; ++y)
        std::memcpy(&pixels[y * row], static_cast<const std::uint8_t*>(memory.pData) + std::size_t(y) * memory.RowPitch, row);
    state.context->Unmap(copy.Get(), 0);
    return pixels;
}

} // namespace retronomicon::directx
