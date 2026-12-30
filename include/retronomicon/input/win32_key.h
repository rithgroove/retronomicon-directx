#pragma once

#include "retronomicon/input/key.h"

namespace retronomicon::directx {

/// The key at a position on the keyboard, named after the US layout as in the other drivers.
/// Takes a set 1 scan code, plus 0x100 for extended keys.
inline input::Key keyFromScanCode(unsigned int code) {
    using input::Key;
    switch (code) {
        case 0x01: return Key::Escape;
        case 0x02: return Key::Num1;
        case 0x03: return Key::Num2;
        case 0x04: return Key::Num3;
        case 0x05: return Key::Num4;
        case 0x06: return Key::Num5;
        case 0x07: return Key::Num6;
        case 0x08: return Key::Num7;
        case 0x09: return Key::Num8;
        case 0x0A: return Key::Num9;
        case 0x0B: return Key::Num0;
        case 0x0C: return Key::Minus;
        case 0x0D: return Key::Plus;
        case 0x0E: return Key::Backspace;
        case 0x0F: return Key::Tab;
        case 0x10: return Key::Q;
        case 0x11: return Key::W;
        case 0x12: return Key::E;
        case 0x13: return Key::R;
        case 0x14: return Key::T;
        case 0x15: return Key::Y;
        case 0x16: return Key::U;
        case 0x17: return Key::I;
        case 0x18: return Key::O;
        case 0x19: return Key::P;
        case 0x1A: return Key::LeftBracket;
        case 0x1B: return Key::RightBracket;
        case 0x1C: return Key::Enter;
        case 0x1D: return Key::LeftControl;
        case 0x1E: return Key::A;
        case 0x1F: return Key::S;
        case 0x20: return Key::D;
        case 0x21: return Key::F;
        case 0x22: return Key::G;
        case 0x23: return Key::H;
        case 0x24: return Key::J;
        case 0x25: return Key::K;
        case 0x26: return Key::L;
        case 0x27: return Key::Semicolon;
        case 0x28: return Key::Apostrophe;
        case 0x29: return Key::Grave;
        case 0x2A: return Key::LeftShift;
        case 0x2B: return Key::Backslash;
        case 0x2C: return Key::Z;
        case 0x2D: return Key::X;
        case 0x2E: return Key::C;
        case 0x2F: return Key::V;
        case 0x30: return Key::B;
        case 0x31: return Key::N;
        case 0x32: return Key::M;
        case 0x33: return Key::Comma;
        case 0x34: return Key::Period;
        case 0x35: return Key::Slash;
        case 0x36: return Key::RightShift;
        case 0x37: return Key::NumpadMultiply;
        case 0x38: return Key::LeftAlt;
        case 0x39: return Key::Space;
        case 0x3B: return Key::F1;
        case 0x3C: return Key::F2;
        case 0x3D: return Key::F3;
        case 0x3E: return Key::F4;
        case 0x3F: return Key::F5;
        case 0x40: return Key::F6;
        case 0x41: return Key::F7;
        case 0x42: return Key::F8;
        case 0x43: return Key::F9;
        case 0x44: return Key::F10;
        case 0x47: return Key::Numpad7;
        case 0x48: return Key::Numpad8;
        case 0x49: return Key::Numpad9;
        case 0x4A: return Key::NumpadSubtract;
        case 0x4B: return Key::Numpad4;
        case 0x4C: return Key::Numpad5;
        case 0x4D: return Key::Numpad6;
        case 0x4E: return Key::NumpadAdd;
        case 0x4F: return Key::Numpad1;
        case 0x50: return Key::Numpad2;
        case 0x51: return Key::Numpad3;
        case 0x52: return Key::Numpad0;
        case 0x53: return Key::NumpadDecimal;
        case 0x57: return Key::F11;
        case 0x58: return Key::F12;
        case 0x11C: return Key::NumpadEnter;
        case 0x11D: return Key::RightControl;
        case 0x135: return Key::NumpadDivide;
        case 0x138: return Key::RightAlt;
        case 0x147: return Key::Home;
        case 0x148: return Key::Up;
        case 0x149: return Key::PageUp;
        case 0x14B: return Key::Left;
        case 0x14D: return Key::Right;
        case 0x14F: return Key::End;
        case 0x150: return Key::Down;
        case 0x151: return Key::PageDown;
        case 0x152: return Key::Insert;
        case 0x153: return Key::DeleteKey;
        case 0x15B: return Key::LeftSuper;
        case 0x15C: return Key::RightSuper;
        default: return Key::Unknown;
    }
}

} // namespace retronomicon::directx
