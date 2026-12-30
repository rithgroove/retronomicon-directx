#include "retronomicon/graphics/directx_texture.h"
#include "retronomicon/graphics/renderer/directx_renderer.h"
#include "retronomicon/input/win32_key.h"
#include "retronomicon/input/win32_raw_input.h"

#include <catch2/catch_test_macros.hpp>
#include <windows.h>

#include <array>
#include <set>

using namespace retronomicon;
using namespace retronomicon::directx;
using input::Key;

namespace {
LPARAM keyDetails(unsigned int scanCode, bool up = false) {
    return LPARAM(1 | (scanCode << 16) | (up ? 0xC0000000u : 0u));
}

struct Keyboard {
    DirectXWindow window{"DirectX input test", 200, 120};
    Win32RawInput input{window};
    Keyboard() {
        input.poll();
        window.inputState() = {};
    }
    void key(WPARAM code, unsigned int scanCode, bool up = false) {
        SendMessageW(window.getHandle(), up ? WM_KEYUP : WM_KEYDOWN, code, keyDetails(scanCode, up));
    }
};

std::array<int, 4> pixelAt(const std::vector<std::uint8_t>& frame, int width, int x, int y) {
    const auto* pixel = &frame.at((std::size_t(y) * width + x) * 4);
    return {pixel[0], pixel[1], pixel[2], pixel[3]};
}
} // namespace

TEST_CASE("DirectX scan codes reach every keyboard key once", "[directx][input]") {
    std::set<Key> found;
    for (unsigned int code = 0; code < 0x200; ++code) {
        const Key key = keyFromScanCode(code);
        if (key != Key::Unknown) CHECK(found.insert(key).second);
    }
    for (int i = int(Key::Unknown) + 1; i < int(Key::MouseLeft); ++i) {
        CAPTURE(i);
        CHECK(found.count(Key(i)) == 1);
    }
}

TEST_CASE("DirectX input keeps a tap for one frame", "[directx][input]") {
    Keyboard keyboard;
    keyboard.key('A', 0x1E);
    keyboard.key('A', 0x1E, true);
    keyboard.input.poll();
    CHECK(keyboard.input.isKeyPressed(Key::A));
    keyboard.input.poll();
    CHECK_FALSE(keyboard.input.isKeyPressed(Key::A));
}

TEST_CASE("DirectX input holds keys and tells both sides apart", "[directx][input]") {
    Keyboard keyboard;
    keyboard.key(VK_RETURN, 0x11C);
    keyboard.key(VK_CONTROL, 0x11D);
    keyboard.key(VK_SHIFT, 0x2A);
    keyboard.key(VK_SHIFT, 0x36);
    for (int frame = 0; frame < 2; ++frame) {
        keyboard.input.poll();
        CHECK(keyboard.input.isKeyPressed(Key::NumpadEnter));
        CHECK_FALSE(keyboard.input.isKeyPressed(Key::Enter));
        CHECK(keyboard.input.isKeyPressed(Key::RightControl));
        CHECK_FALSE(keyboard.input.isKeyPressed(Key::LeftControl));
        CHECK(keyboard.input.isKeyPressed(Key::LeftShift));
        CHECK(keyboard.input.isKeyPressed(Key::RightShift));
    }
    // Windows sends one release for two shift keys.
    keyboard.key(VK_SHIFT, 0x36, true);
    keyboard.input.poll();
    CHECK_FALSE(keyboard.input.isKeyPressed(Key::LeftShift));
    CHECK_FALSE(keyboard.input.isKeyPressed(Key::RightShift));

    SendMessageW(keyboard.window.getHandle(), WM_KILLFOCUS, 0, 0);
    keyboard.input.poll();
    CHECK_FALSE(keyboard.input.isKeyPressed(Key::NumpadEnter));
    CHECK_FALSE(keyboard.input.isKeyPressed(Key::Unknown));
    CHECK_FALSE(keyboard.input.isKeyPressed(Key::Count));
}

TEST_CASE("DirectX input reads the mouse, events and close requests", "[directx][input]") {
    Keyboard keyboard;
    const HWND window = keyboard.window.getHandle();
    SendMessageW(window, WM_MOUSEMOVE, 0, MAKELPARAM(-5, 40));
    SendMessageW(window, WM_LBUTTONDOWN, 0, MAKELPARAM(-5, 40));
    SendMessageW(window, WM_MBUTTONDOWN, 0, MAKELPARAM(-5, 40));
    keyboard.key(VK_ESCAPE, 0x01);
    CHECK(keyboard.window.inputState().mouseX == -5);
    CHECK(keyboard.window.inputState().mouseY == 40);
    keyboard.input.poll();
    CHECK(keyboard.input.getMouseButtons() == 5);
    CHECK(keyboard.input.getEvents() == std::vector<std::string>{"ESCAPE_PRESSED"});
    SendMessageW(window, WM_LBUTTONUP, 0, 0);
    SendMessageW(window, WM_MBUTTONUP, 0, 0);
    CHECK_FALSE(keyboard.input.isQuitRequested());
    SendMessageW(window, WM_CLOSE, 0, 0);
    keyboard.input.poll();
    CHECK(keyboard.input.getMouseButtons() == 0);
    CHECK(keyboard.input.isQuitRequested());
}

TEST_CASE("DirectX textures check their size", "[directx][render]") {
    CHECK_THROWS(DirectXTexture(2, 2, std::vector<std::uint8_t>(15)));
    CHECK_THROWS(DirectXTexture(0, 1, {}));
}

TEST_CASE("DirectX textures survive restarts and work in two renderers", "[directx][render]") {
    DirectXWindow window("DirectX restart test", 200, 120);
    DirectXWindow otherWindow("DirectX second window", 200, 120);
    DirectXRenderer renderer(window), other(otherWindow);
    const auto green = std::make_shared<DirectXTexture>(1, 1, std::vector<std::uint8_t>{0, 255, 0, 255});
    renderer.clear(); // Harmless before init()
    CHECK(renderer.readPixels().empty());
    other.init();
    for (int i = 0; i < 3; ++i) {
        renderer.init();
        renderer.init();
        for (auto* target : {&renderer, &other}) {
            target->clear();
            target->render(green, {0, 0}, {10, 10});
            const auto frame = target->readPixels();
            CHECK(pixelAt(frame, target->getWidth(), 5, 5) == std::array<int, 4>{0, 255, 0, 255});
            CHECK(pixelAt(frame, target->getWidth(), 10, 10) == std::array<int, 4>{25, 25, 50, 255});
            target->show();
        }
        renderer.shutdown();
        renderer.shutdown();
    }
}

TEST_CASE("DirectX draws batches larger than its vertex buffer", "[directx][render]") {
    DirectXWindow window("DirectX batch test", 200, 120);
    DirectXRenderer renderer(window);
    renderer.init();
    const auto white = std::make_shared<DirectXTexture>(1, 1, std::vector<std::uint8_t>(4, 255));
    std::vector<graphics::renderer::DrawCommand> commands(5000);
    for (std::size_t i = 0; i < commands.size(); ++i) {
        commands[i].texture = white;
        commands[i].source = {0, 0, 1, 1};
        commands[i].destination = {float(i % 100), float(i / 100), 1, 1};
    }
    for (int frame = 0; frame < 3; ++frame) {
        renderer.clear();
        renderer.renderBatch(commands.data(), commands.size());
        renderer.renderQuad(white, {150, 0, 10, 10}, {0, 0, 1, 1}, 0, 1, graphics::Color(1, 0, 0, 1));
        const auto pixels = renderer.readPixels();
        const int width = renderer.getWidth();
        int missing = 0;
        for (int y = 0; y < 50; ++y)
            for (int x = 0; x < 100; ++x) missing += pixelAt(pixels, width, x, y) != std::array<int, 4>{255, 255, 255, 255};
        CHECK(missing == 0);
        CHECK(pixelAt(pixels, width, 100, 0) == std::array<int, 4>{25, 25, 50, 255});
        CHECK(pixelAt(pixels, width, 155, 5) == std::array<int, 4>{255, 0, 0, 255});
        renderer.show();
    }
}

TEST_CASE("DirectX fullscreen covers the monitor and returns", "[directx][window]") {
    DirectXWindow window("DirectX fullscreen test", 200, 120);
    DirectXRenderer renderer(window);
    renderer.init();
    const int width = renderer.getWidth(), height = renderer.getHeight();
    window.toggleFullscreen();
    window.pollEvents();
    renderer.clear();
    CHECK(window.isFullscreen());
    CHECK(renderer.getWidth() == GetSystemMetrics(SM_CXSCREEN));
    CHECK(renderer.getHeight() == GetSystemMetrics(SM_CYSCREEN));
    renderer.show();
    window.toggleFullscreen();
    window.pollEvents();
    renderer.clear();
    CHECK_FALSE(window.isFullscreen());
    CHECK(renderer.getWidth() == width);
    CHECK(renderer.getHeight() == height);
    CHECK(window.getWidth() == width);
}
