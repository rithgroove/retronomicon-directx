#pragma once

#include "retronomicon/graphics/directx_window.h"
#include "retronomicon/input/raw_input.h"

#include <memory>
#include <string>
#include <vector>

namespace retronomicon::directx {

/// Keyboard and mouse from the window's messages, and gamepads from XInput.
/// The window must outlive it. XInput does not report the guide button (Key::PadMenu).
class Win32RawInput : public input::RawInput {
public:
    explicit Win32RawInput(DirectXWindow& window);
    ~Win32RawInput() override;

    void poll() override;
    void clear() override { m_events.clear(); }

    const std::vector<std::string>& getEvents() const override { return m_events; }
    bool isQuitRequested() const override { return m_window.shouldClose(); }
    bool isKeyPressed(input::Key key) const override;

    int getMouseX() const override { return m_mouseX; }
    int getMouseY() const override { return m_mouseY; }
    unsigned int getMouseButtons() const override;

private:
    class Gamepads;
    DirectXWindow& m_window;
    std::unique_ptr<Gamepads> m_gamepads;
    std::vector<std::string> m_events;
    DirectXWindow::InputState::Keys m_pressed; ///< As of the last poll.
    int m_mouseX = 0, m_mouseY = 0;
};

} // namespace retronomicon::directx
