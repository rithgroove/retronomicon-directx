#pragma once

#include <windows.h>
#include <dxgi.h>

#include <cstdio>
#include <stdexcept>
#include <string>

namespace retronomicon::directx {

inline bool isDeviceLost(HRESULT result) {
    return result == DXGI_ERROR_DEVICE_REMOVED || result == DXGI_ERROR_DEVICE_RESET;
}

inline void checkResult(HRESULT result, const char* operation) {
    if (SUCCEEDED(result)) return;
    char code[16];
    std::snprintf(code, sizeof(code), "0x%08lX", static_cast<unsigned long>(result));
    throw std::runtime_error(std::string(operation) + " failed (" + code + ")");
}

} // namespace retronomicon::directx
