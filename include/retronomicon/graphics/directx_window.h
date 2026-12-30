#pragma once

#include "retronomicon/graphics/i_window.h"
#include "retronomicon/input/key.h"

#include <bitset>
#include <cstddef>
#include <memory>
#include <string>

struct HWND__; // HWND is a pointer to this. Keeps windows.h out of public headers.

namespace retronomicon::directx {

/// A resizable Win32 window. Sizes are physical pixels of the client area.
/// Create it before the renderer and input that use it, and destroy it after them.
class DirectXWindow : public graphics::IWindow {
public:
    /// Collected from window messages, whoever pumps them. Read by Win32RawInput.
    struct InputState {
        using Keys = std::bitset<static_cast<std::size_t>(input::Key::Count)>;
        Keys down;
        Keys pressed; ///< Went down since the last read, even if already up again.
        int mouseX = 0;
        int mouseY = 0;
    };

    DirectXWindow(const std::string& title, int width, int height);
    ~DirectXWindow() override;
    DirectXWindow(const DirectXWindow&) = delete;
    DirectXWindow& operator=(const DirectXWindow&) = delete;

    void setTitle(const std::string& title) override;
    bool isFullscreen() const override;
    /// Switch between a borderless window over the whole monitor and the previous placement.
    void toggleFullscreen() override;

    /// Process waiting messages. Win32RawInput::poll() calls this too.
    void pollEvents();
    /// True once the user or the system asked to close the window.
    bool shouldClose() const;

    HWND__* getHandle() const;
    InputState& inputState();

private:
    struct Native;
    std::unique_ptr<Native> m_native;
};

} // namespace retronomicon::directx
