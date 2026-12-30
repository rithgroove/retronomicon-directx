#include "retronomicon/input/win32_raw_input.h"

#include <windows.h>
#include <xinput.h>

namespace retronomicon::directx {
using input::Key;

// Loaded at run time, because the DLL's name depends on the Windows version.
class Win32RawInput::Gamepads {
public:
    Gamepads() {
        for (const wchar_t* name : {L"xinput1_4.dll", L"xinput1_3.dll", L"xinput9_1_0.dll"}) {
            m_library = LoadLibraryW(name);
            if (m_library) break;
        }
        if (m_library) m_getState = reinterpret_cast<GetState>(
            reinterpret_cast<void*>(GetProcAddress(m_library, "XInputGetState")));
    }
    ~Gamepads() {
        if (m_library) FreeLibrary(m_library);
    }
    Gamepads(const Gamepads&) = delete;
    Gamepads& operator=(const Gamepads&) = delete;

    void read(DirectXWindow::InputState::Keys& keys) {
        if (!m_getState) return;
        // Asking for a missing gamepad is slow, so look for new ones once per second.
        const ULONGLONG now = GetTickCount64();
        const bool search = now >= m_nextSearch;
        if (search) m_nextSearch = now + 1000;
        for (DWORD i = 0; i < XUSER_MAX_COUNT; ++i) {
            if (!m_connected[i] && !search) continue;
            XINPUT_STATE state{};
            m_connected[i] = m_getState(i, &state) == ERROR_SUCCESS;
            if (!m_connected[i]) continue;
            constexpr struct { WORD mask; Key key; } buttons[] = {
                {XINPUT_GAMEPAD_A, Key::PadA}, {XINPUT_GAMEPAD_B, Key::PadB},
                {XINPUT_GAMEPAD_X, Key::PadX}, {XINPUT_GAMEPAD_Y, Key::PadY},
                {XINPUT_GAMEPAD_DPAD_UP, Key::PadUp}, {XINPUT_GAMEPAD_DPAD_DOWN, Key::PadDown},
                {XINPUT_GAMEPAD_DPAD_LEFT, Key::PadLeft}, {XINPUT_GAMEPAD_DPAD_RIGHT, Key::PadRight},
                {XINPUT_GAMEPAD_LEFT_SHOULDER, Key::PadL1}, {XINPUT_GAMEPAD_RIGHT_SHOULDER, Key::PadR1},
                {XINPUT_GAMEPAD_BACK, Key::PadSelect}, {XINPUT_GAMEPAD_START, Key::PadStart},
            };
            for (const auto& button : buttons) {
                if (state.Gamepad.wButtons & button.mask) keys.set(static_cast<std::size_t>(button.key));
            }
            if (state.Gamepad.bLeftTrigger > 127) keys.set(static_cast<std::size_t>(Key::PadL2));
            if (state.Gamepad.bRightTrigger > 127) keys.set(static_cast<std::size_t>(Key::PadR2));
        }
    }

private:
    using GetState = DWORD(WINAPI*)(DWORD, XINPUT_STATE*);
    HMODULE m_library = nullptr;
    GetState m_getState = nullptr;
    bool m_connected[XUSER_MAX_COUNT]{};
    ULONGLONG m_nextSearch = 0;
};

Win32RawInput::Win32RawInput(DirectXWindow& window)
    : m_window(window), m_gamepads(std::make_unique<Gamepads>()) {}
Win32RawInput::~Win32RawInput() = default;

void Win32RawInput::poll() {
    m_events.clear();
    const bool wasClosing = m_window.shouldClose();
    m_window.pollEvents();
    auto& state = m_window.inputState();
    const bool escape = state.pressed.test(static_cast<std::size_t>(Key::Escape));
    m_pressed = state.down | state.pressed;
    state.pressed.reset();
    m_mouseX = state.mouseX;
    m_mouseY = state.mouseY;
    m_gamepads->read(m_pressed);
    if (escape) m_events.push_back("ESCAPE_PRESSED");
    if (!wasClosing && m_window.shouldClose()) m_events.push_back("QUIT");
}

bool Win32RawInput::isKeyPressed(Key key) const {
    const auto index = static_cast<std::size_t>(key);
    return index < m_pressed.size() && m_pressed.test(index);
}

unsigned int Win32RawInput::getMouseButtons() const {
    return (isKeyPressed(Key::MouseLeft) ? 1u : 0u) | (isKeyPressed(Key::MouseRight) ? 2u : 0u) |
           (isKeyPressed(Key::MouseMiddle) ? 4u : 0u);
}

} // namespace retronomicon::directx
