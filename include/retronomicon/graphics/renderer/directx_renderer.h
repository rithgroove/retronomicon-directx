#pragma once

#include "retronomicon/graphics/directx_window.h"
#include "retronomicon/graphics/renderer/i_renderer.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace retronomicon::directx {

/// Direct3D 11 sprite renderer. The window must outlive it.
class DirectXRenderer : public graphics::renderer::IRenderer {
public:
    explicit DirectXRenderer(DirectXWindow& window);
    ~DirectXRenderer() override;

    void init() override;
    void clear() override;
    void show() override;
    void shutdown() override;

    void setViewport(const graphics::renderer::Viewport& viewport, const math::Vec2& units) override;
    void setClip(const std::optional<graphics::renderer::Viewport>& area) override;

    void render(std::shared_ptr<graphics::Texture> texture, const math::Vec2& position,
                const math::Vec2& scale, float rotation = 0.0f, float alpha = 1.0f) override;
    void renderQuad(std::shared_ptr<graphics::Texture> texture, const math::Rect& target,
                    const math::Rect& source, float rotation = 0.0f, float alpha = 1.0f,
                    const graphics::Color& color = graphics::Color::White()) override;
    void renderBatch(const graphics::renderer::DrawCommand* commands, std::size_t count) override;

    int getWidth() const override { return m_width; }
    int getHeight() const override { return m_height; }

    /// Whether show() waits for the display. On by default.
    void setVSync(bool enabled) { m_vsync = enabled; }
    bool shouldClose() const { return m_window.shouldClose(); }

    /// The frame drawn so far as RGBA8, top row first. Slow, for tests and screenshots.
    /// Call it before show(), which discards the frame.
    std::vector<std::uint8_t> readPixels();

private:
    struct State;
    void appendQuad(const graphics::Texture& texture, const math::Rect& target, const math::Rect& source,
                    float rotation, float alpha, const graphics::Color& color, bool flipX);
    void drawVertices(const graphics::Texture& texture, bool crop);
    void restart();

    DirectXWindow& m_window;
    std::unique_ptr<State> m_state;
    int m_width, m_height;
    bool m_vsync = true;
};

} // namespace retronomicon::directx
