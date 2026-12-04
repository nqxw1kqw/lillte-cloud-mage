#include "Display.h"
#include "DxLib.h"
#include "Config.h"
#include <algorithm>
#include <cmath>
#include <windows.h>

bool Display::configure(bool lowVram, bool editor)
{
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
    {
        using SetDpiCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        if (auto fn = reinterpret_cast<SetDpiCtxFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")))
        {
            fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        }
    }

    DEVMODEW mode{};
    mode.dmSize = sizeof(mode);
    if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &mode)) return false;
    width_ = static_cast<int>(mode.dmPelsWidth);
    height_ = static_cast<int>(mode.dmPelsHeight);
    if (width_ <= 0 || height_ <= 0) return false;

    float dpiScale = 1.0f;
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
    {
        using GetDpiFn = UINT(WINAPI*)();
        if (auto fn = reinterpret_cast<GetDpiFn>(GetProcAddress(user32, "GetDpiForSystem")))
        {
            const UINT dpi = fn();
            if (dpi >= 96) dpiScale = static_cast<float>(dpi) / 96.0f;
        }
    }
    windowWidth_ = std::min(static_cast<int>(std::lround(Config::WINDOW_W * dpiScale)), width_ * 9 / 10);
    windowHeight_ = std::min(static_cast<int>(std::lround(Config::WINDOW_H * dpiScale)), height_ * 85 / 100);

    if (editor)
    {
        RECT work{}, frame{};
        if (!SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0) ||
            !AdjustWindowRectEx(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0)) return false;
        const int availableW = work.right - work.left - (frame.right - frame.left);
        const int availableH = work.bottom - work.top - (frame.bottom - frame.top);
        const int units = std::min({Config::Studio::WINDOW_WIDTH / 16, Config::Studio::WINDOW_HEIGHT / 9,
                                    availableW / 16, availableH / 9});
        if (units <= 0) return false;
        windowWidth_ = units * 16;
        windowHeight_ = units * 9;
    }

    // Card tích hợp VRAM thấp dùng MSAA 2x để giữ FPS cao; card rời dùng MSAA 4x và tự hạ nếu driver không hỗ trợ.
    const int targetSamples = lowVram ? Config::MSAA_SAMPLES_LOW_VRAM : Config::MSAA_SAMPLES;
    if (SetFullSceneAntiAliasingMode(targetSamples, Config::MSAA_QUALITY) == -1 && targetSamples > 2)
    {
        static_cast<void>(SetFullSceneAntiAliasingMode(2, 0));
    }
    return SetChangeScreenModeGraphicsSystemResetFlag(FALSE) != -1 &&
        SetFullScreenResolutionMode(DX_FSRESOLUTIONMODE_BORDERLESS_WINDOW) != -1 &&
        SetFullScreenScalingMode(DX_FSSCALINGMODE_BILINEAR, FALSE) != -1;
}

bool Display::fullscreen() const { return GetWindowModeFlag() == FALSE; }

bool Display::toggle()
{
    const int windowed = GetWindowModeFlag();
    if (windowed != TRUE && windowed != FALSE) return false;
    if (windowed)
    {
        // Chuyển sang toàn màn hình: nâng bộ đệm 3D đúng 1:1 độ phân giải màn hình thật.
        if (SetGraphMode(width_, height_, Config::COLOR_BIT_DEPTH) != DX_CHANGESCREEN_OK) return false;
        if (ChangeWindowMode(FALSE) != DX_CHANGESCREEN_OK) return false;
    }
    else
    {
        // Chuyển về cửa sổ: đặt bộ đệm khớp 1:1 kích thước cửa sổ để chữ và cạnh không bị co giãn mờ.
        if (ChangeWindowMode(TRUE) != DX_CHANGESCREEN_OK) return false;
        if (SetGraphMode(windowWidth_, windowHeight_, Config::COLOR_BIT_DEPTH) != DX_CHANGESCREEN_OK) return false;
        if (SetWindowSize(windowWidth_, windowHeight_) == -1) return false;
    }
    return SetDrawScreen(DX_SCREEN_BACK) != -1 && SetMouseDispFlag(TRUE) != -1;
}
