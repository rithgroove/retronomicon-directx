# retronomicon-directx

Direct3D 11 graphics for Windows: a Win32 window, sprite renderer, textures, fonts,
keyboard, mouse and XInput gamepads. It covers the same features as the SDL and
OpenGL drivers and needs only the Windows SDK or MinGW-w64.

It targets Windows 10 and later, and falls back to Windows' software renderer (WARP)
when there is no Direct3D 10 or 11 GPU.

## Build

From the workspace root, on Windows:

```sh
cmake -S . -B build-directx -DRETRONOMICON_GRAPHICS_BACKEND=DIRECTX
cmake --build build-directx --config Release --target graphics-demo graphics-verification retronomicon-directx-tests
```

On Linux with Docker, `./build-windows.sh` cross-builds with MinGW-w64 and runs every
test suite, the framebuffer checks, the demo and the example games under Wine.
Configuring this driver for another system stops with an error.

## Use

Link the application to `Retronomicon::DirectX`. Everything is in `retronomicon::directx`.
The window must outlive the renderer and the input. This draws a square until the window closes.

```cpp
#include "retronomicon/graphics/directx_texture.h"
#include "retronomicon/graphics/renderer/directx_renderer.h"

int main() {
    using namespace retronomicon;
    directx::DirectXWindow window("Sprites", 640, 360);
    directx::DirectXRenderer renderer(window);
    renderer.init();
    auto texture = std::make_shared<directx::DirectXTexture>(
        1, 1, std::vector<std::uint8_t>{20, 200, 150, 255});
    while (!window.shouldClose()) {
        window.pollEvents();
        renderer.clear();
        renderer.render(texture, {32, 32}, {64, 64});
        renderer.show();
    }
}
```

`examples/common/run_game.h` shows the setup with `DirectXTextureManager`,
`DirectXFontAsset`, `Win32RawInput` and the engine. `Win32RawInput::poll()` pumps the
window's messages, so a game with input does not need `pollEvents()`.

- Window sizes are physical pixels. The first window makes the process DPI-aware
  unless the application already chose a mode.
- Textures keep their pixels in memory and upload on first use. They need no device,
  and the renderer can start again after `shutdown()` or a lost device.
- Whole textures are sampled linearly and atlas crops with nearest sampling.
- `readPixels()` returns the frame before `show()`, for tests and screenshots.
- Keys follow their position on a US keyboard, as in the other drivers.
- XInput does not report the guide button, so `Key::PadMenu` never triggers.
- Include `windows.h` before engine headers. One of them imports `std::byte`, which
  clashes with the `byte` in the Windows headers.
