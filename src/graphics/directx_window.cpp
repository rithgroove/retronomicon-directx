#include "retronomicon/graphics/directx_window.h"
#include "retronomicon/input/win32_key.h"

#include <windows.h>
#include <windowsx.h>

#include <stdexcept>

namespace retronomicon::directx {
using input::Key;

namespace {
constexpr wchar_t className[] = L"RetronomiconDirectXWindow";

std::wstring widen(const std::string& text) {
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), nullptr, 0);
    std::wstring wide(length, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, text.data(), int(text.size()), wide.data(), length);
    return wide;
}

// Sizes are real pixels only for a DPI-aware process. This has no effect if the
// application chose a mode itself. Windows before 10 lacks the function.
void enableDpiAwareness() {
    using Function = BOOL(WINAPI*)(HANDLE);
    const auto function = reinterpret_cast<Function>(reinterpret_cast<void*>(
        GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext")));
    if (function) function(reinterpret_cast<HANDLE>(-4)); // Per monitor, version 2
}
} // namespace

struct DirectXWindow::Native {
    DirectXWindow& owner;
    HWND handle = nullptr;
    bool closeRequested = false;
    bool fullscreen = false;
    WINDOWPLACEMENT placement{};
    InputState input;

    explicit Native(DirectXWindow& window) : owner(window) {}

    void setKey(Key key, bool isDown) {
        if (key == Key::Unknown) return;
        const auto index = static_cast<std::size_t>(key);
        if (isDown && !input.down.test(index)) input.pressed.set(index);
        input.down.set(index, isDown);
    }

    void keyMessage(WPARAM virtualKey, LPARAM details) {
        const bool isDown = !(HIWORD(details) & KF_UP);
        // Windows reports only one release when both shift keys were held.
        if (virtualKey == VK_SHIFT && !isDown) {
            setKey(Key::LeftShift, false);
            setKey(Key::RightShift, false);
            return;
        }
        unsigned int code = HIWORD(details) & (KF_EXTENDED | 0xFF);
        // Some software sends keys without a scan code.
        if ((code & 0xFF) == 0) code = MapVirtualKeyW(UINT(virtualKey), MAPVK_VK_TO_VSC);
        setKey(keyFromScanCode(code), isDown);
    }

    void mouseButton(Key key, bool isDown) {
        setKey(key, isDown);
        // Keep receiving the mouse while a button is held outside the window.
        const auto held = [&](Key button) { return input.down.test(static_cast<std::size_t>(button)); };
        if (isDown) SetCapture(handle);
        else if (!held(Key::MouseLeft) && !held(Key::MouseRight) && !held(Key::MouseMiddle)) ReleaseCapture();
    }

    static LRESULT CALLBACK procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam) {
        if (message == WM_NCCREATE) {
            const auto* creation = reinterpret_cast<const CREATESTRUCTW*>(lParam);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(creation->lpCreateParams));
        }
        auto* native = reinterpret_cast<Native*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (native && native->handle && native->handle != window) native = nullptr;
        if (native) {
            switch (message) {
                case WM_CLOSE: // The application decides when to destroy the window.
                    native->closeRequested = true;
                    return 0;
                case WM_ERASEBKGND:
                    return 1;
                case WM_SIZE:
                    if (wParam != SIZE_MINIMIZED) native->owner.handleResize(LOWORD(lParam), HIWORD(lParam));
                    return 0;
                case WM_DPICHANGED: {
                    const auto* area = reinterpret_cast<const RECT*>(lParam);
                    SetWindowPos(window, nullptr, area->left, area->top, area->right - area->left,
                                 area->bottom - area->top, SWP_NOZORDER | SWP_NOACTIVATE);
                    return 0;
                }
                case WM_KILLFOCUS: // Releases go to another window from here on.
                    native->input.down.reset();
                    return 0;
                case WM_KEYDOWN:
                case WM_KEYUP:
                    native->keyMessage(wParam, lParam);
                    return 0;
                case WM_SYSKEYDOWN:
                case WM_SYSKEYUP: // Passed on, so Alt+F4 still closes the window.
                    native->keyMessage(wParam, lParam);
                    break;
                case WM_SYSCOMMAND: // Alt alone would open the menu and stop the game.
                    if ((wParam & 0xFFF0) == SC_KEYMENU) return 0;
                    break;
                case WM_MOUSEMOVE:
                    native->input.mouseX = GET_X_LPARAM(lParam);
                    native->input.mouseY = GET_Y_LPARAM(lParam);
                    return 0;
                case WM_LBUTTONDOWN:
                case WM_LBUTTONUP:
                    native->mouseButton(Key::MouseLeft, message == WM_LBUTTONDOWN);
                    return 0;
                case WM_RBUTTONDOWN:
                case WM_RBUTTONUP:
                    native->mouseButton(Key::MouseRight, message == WM_RBUTTONDOWN);
                    return 0;
                case WM_MBUTTONDOWN:
                case WM_MBUTTONUP:
                    native->mouseButton(Key::MouseMiddle, message == WM_MBUTTONDOWN);
                    return 0;
            }
        }
        return DefWindowProcW(window, message, wParam, lParam);
    }
};

DirectXWindow::DirectXWindow(const std::string& title, int width, int height)
    : IWindow(title, width, height), m_native(std::make_unique<Native>(*this)) {
    enableDpiAwareness();
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSEXW type{};
    type.cbSize = sizeof(type);
    type.lpfnWndProc = Native::procedure;
    type.hInstance = instance;
    type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    type.lpszClassName = className;
    if (!RegisterClassExW(&type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        throw std::runtime_error("Could not register the window class");

    RECT area{0, 0, width, height};
    AdjustWindowRectEx(&area, WS_OVERLAPPEDWINDOW, FALSE, 0);
    m_native->handle = CreateWindowExW(0, className, widen(title).c_str(), WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT, area.right - area.left, area.bottom - area.top,
        nullptr, nullptr, instance, m_native.get());
    if (!m_native->handle) throw std::runtime_error("Could not create the window");
    ShowWindow(m_native->handle, SW_SHOW);
}

DirectXWindow::~DirectXWindow() {
    SetWindowLongPtrW(m_native->handle, GWLP_USERDATA, 0);
    DestroyWindow(m_native->handle);
}

void DirectXWindow::setTitle(const std::string& title) {
    IWindow::setTitle(title);
    SetWindowTextW(m_native->handle, widen(title).c_str());
}

bool DirectXWindow::isFullscreen() const { return m_native->fullscreen; }

void DirectXWindow::toggleFullscreen() {
    auto& native = *m_native;
    if (!native.fullscreen) {
        native.placement.length = sizeof(native.placement);
        MONITORINFO monitor{};
        monitor.cbSize = sizeof(monitor);
        if (!GetWindowPlacement(native.handle, &native.placement) ||
            !GetMonitorInfoW(MonitorFromWindow(native.handle, MONITOR_DEFAULTTONEAREST), &monitor)) return;
        const RECT& area = monitor.rcMonitor;
        SetWindowLongPtrW(native.handle, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(native.handle, HWND_TOP, area.left, area.top, area.right - area.left,
                     area.bottom - area.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    } else {
        SetWindowLongPtrW(native.handle, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPlacement(native.handle, &native.placement);
        SetWindowPos(native.handle, nullptr, 0, 0, 0, 0,
                     SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
    }
    native.fullscreen = !native.fullscreen;
}

void DirectXWindow::pollEvents() {
    MSG message;
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) m_native->closeRequested = true;
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}

bool DirectXWindow::shouldClose() const { return m_native->closeRequested; }
HWND__* DirectXWindow::getHandle() const { return m_native->handle; }
DirectXWindow::InputState& DirectXWindow::inputState() { return m_native->input; }

} // namespace retronomicon::directx
