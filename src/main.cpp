#include <exception>
#include <algorithm>
#include <memory>
#include <cstring>
#include <dxgi.h>
#pragma comment(lib,"dxgi.lib")

#include "DxLib.h"
#include "Config.h"
#include "Game.h"
#include "Display.h"
#include "EngineProject.h"
#include <shellapi.h>
#pragma comment(lib,"shell32.lib")
#ifdef DXLIB_EDITOR_BUILD
#include "EditorApplication.h"
#endif

namespace
{
    // Đảm bảo DxLib_End luôn được gọi, kể cả khi thoát sớm hoặc có ngoại lệ.
    struct DxLibGuard
    {
        DxLibGuard() = default;
        DxLibGuard(const DxLibGuard&) = delete;
        DxLibGuard& operator=(const DxLibGuard&) = delete;
        ~DxLibGuard() { DxLib_End(); }
    };

    bool hasAssetFile(const wchar_t* dir, const wchar_t* relativePath)
    {
        wchar_t path[MAX_PATH];
        if (swprintf_s(path, L"%s/%s", dir, relativePath) < 0)
        {
            return false;
        }
        const DWORD attr = GetFileAttributesW(path);
        return attr != INVALID_FILE_ATTRIBUTES && (attr & FILE_ATTRIBUTE_DIRECTORY) == 0;
    }

    enum class AssetSet { Game, World, EditorOr2D };

    bool hasAssets(const wchar_t* dir, AssetSet assets)
    {
        if(assets==AssetSet::World)return hasAssetFile(dir,Config::Crow2D::FONT_VI);
        if(assets==AssetSet::EditorOr2D)
            return hasAssetFile(dir,Config::Crow2D::FONT_VI) && hasAssetFile(dir,Config::Crow2D::FONT_JA);
        if (!hasAssetFile(dir, Config::WITCH_MODEL_PATH) || !hasAssetFile(dir, Config::BUTTERFLY_MODEL_PATH))
        {
            return false;
        }
        for (const auto& model : Config::CLOUD_MODELS)
        {
            if (!hasAssetFile(dir, model.path))
            {
                return false;
            }
        }
        for (const wchar_t* texture : Config::MODEL_TEXTURE_PATHS)
        {
            if (!hasAssetFile(dir, texture))
            {
                return false;
            }
        }
        return true;
    }

    bool locateAssetsDirectory(AssetSet assets)
    {
        // Ưu tiên bộ tài nguyên đi cùng exe, kể cả khi shortcut đặt thư mục làm việc ở nơi khác.
        wchar_t dir[MAX_PATH];
        const DWORD len = GetModuleFileNameW(nullptr, dir, MAX_PATH);
        if (len > 0 && len < MAX_PATH)
        {
            for (int level = 0; level <= 3; ++level)
            {
                wchar_t* slash = wcsrchr(dir, L'\\');
                if (slash == nullptr)
                {
                    break;
                }
                *slash = L'\0';
                if (hasAssets(dir,assets) && SetCurrentDirectoryW(dir) != 0)
                {
                    return true;
                }
            }
        }
        return hasAssets(L".",assets);
    }

    const wchar_t* applicationTitle()
    {
#ifdef DXLIB_EDITOR_BUILD
        return Config::Editor::STUDIO_TITLE;
#else
        return Config::WINDOW_TITLE;
#endif
    }

    void showError(const wchar_t* text, const wchar_t* title)
    {
#ifndef DXLIB_EDITOR_BUILD
        StudioText language;
        language.setJapanese(true);
        text=language.get(text);
#endif
        MessageBoxW(nullptr, text, title, MB_OK | MB_ICONERROR);
    }

    // Câu báo lỗi cho người chơi theo đúng bước khởi tạo phần vẽ bị hỏng.
    const wchar_t* initErrorText(Render::InitError e)
    {
        switch (e)
        {
        case Render::InitError::ZBuffer:
            return L"3D深度バッファを初期化できません。グラフィックスドライバーを更新してください。";
        case Render::InitError::Culling:
            return L"3D描画を設定できません。グラフィックスドライバーを更新してください。";
        case Render::InitError::Fog:
            return L"霧を設定できません。グラフィックスドライバーを更新してください。";
        case Render::InitError::Light:
            return L"3D照明を設定できません。グラフィックスドライバーを更新してください。";
        case Render::InitError::Material:
            return L"3Dマテリアルを設定できません。グラフィックスドライバーを更新してください。";
        case Render::InitError::Font:
            return L"日本語フォントを作成できません。assets/fontsフォルダーを確認してください。";
        case Render::InitError::Models:
            return L"モデルまたはテクスチャを読み込めません。assets/modelsを確認してください。";
        case Render::InitError::Sky:
            return L"空のシェーダーを読み込めません。assets/shaders/sky.psoとDirect3D 11への対応を確認してください。";
        case Render::InitError::None:
            break;
        }
        return L"ゲームの描画を初期化できませんでした。";
    }

    enum class GpuMode
    {
        Auto,
        StrictNvidia,
        System
    };

    struct SelectedGpu
    {
        LUID luid{};
        SIZE_T dedicatedVram = 0;
        UINT vendorId = 0;
        bool hasAdapter = false;
    };

    GpuMode parseGpuMode(const char* arguments, bool& preferNvidiaTieBreak)
    {
        preferNvidiaTieBreak = false;
        if (arguments == nullptr)
        {
            return GpuMode::Auto;
        }
        if (std::strstr(arguments, "--force-rtx") != nullptr || std::strstr(arguments, "--gpu=nvidia") != nullptr)
        {
            preferNvidiaTieBreak = true;
            return GpuMode::StrictNvidia;
        }
        if (std::strstr(arguments, "--gpu=system") != nullptr)
        {
            return GpuMode::System;
        }
        if (std::strstr(arguments, "--rtx") != nullptr)
        {
            preferNvidiaTieBreak = true;
        }
        return GpuMode::Auto;
    }

    int scoreAdapterTier(const DXGI_ADAPTER_DESC1& desc, bool preferNvidiaTieBreak)
    {
        const bool discreteVram = desc.DedicatedVideoMemory >= Config::DISCRETE_VRAM_THRESHOLD_BYTES;
        const bool isNvidia = desc.VendorId == 0x10de;
        const bool isAmd = desc.VendorId == 0x1002 || desc.VendorId == 0x1022;
        const bool isIntelArc = desc.VendorId == 0x8086 &&
            desc.DedicatedVideoMemory >= 2ULL * Config::DISCRETE_VRAM_THRESHOLD_BYTES;
        if (discreteVram && (isNvidia || isAmd || isIntelArc))
        {
            return (preferNvidiaTieBreak && isNvidia) ? 4 : 3;
        }
        if (isNvidia || discreteVram)
        {
            return 2;
        }
        return 1;
    }

    SelectedGpu findBestGpu(GpuMode mode, bool preferNvidiaTieBreak)
    {
        SelectedGpu best{};
        IDXGIFactory1* factory = nullptr;
        if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))))
        {
            return best;
        }
        int bestTier = 0;
        SIZE_T bestShared = 0;
        for (UINT index = 0;; ++index)
        {
            IDXGIAdapter1* adapter = nullptr;
            if (factory->EnumAdapters1(index, &adapter) != S_OK)
            {
                break;
            }
            DXGI_ADAPTER_DESC1 desc{};
            const HRESULT hr = adapter->GetDesc1(&desc);
            adapter->Release();
            if (FAILED(hr))
            {
                continue;
            }
            if ((desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) != 0 || desc.VendorId == 0x1414)
            {
                continue;
            }
            if (mode == GpuMode::System)
            {
                best.luid = desc.AdapterLuid;
                best.dedicatedVram = desc.DedicatedVideoMemory;
                best.vendorId = desc.VendorId;
                best.hasAdapter = true;
                break;
            }
            if (mode == GpuMode::StrictNvidia && desc.VendorId != 0x10de)
            {
                continue;
            }
            const int tier = scoreAdapterTier(desc, preferNvidiaTieBreak);
            const bool better = !best.hasAdapter ||
                tier > bestTier ||
                (tier == bestTier && desc.DedicatedVideoMemory > best.dedicatedVram) ||
                (tier == bestTier && desc.DedicatedVideoMemory == best.dedicatedVram && desc.SharedSystemMemory > bestShared);
            if (better)
            {
                bestTier = tier;
                bestShared = desc.SharedSystemMemory;
                best.luid = desc.AdapterLuid;
                best.dedicatedVram = desc.DedicatedVideoMemory;
                best.vendorId = desc.VendorId;
                best.hasAdapter = true;
            }
        }
        factory->Release();
        return best;
    }

    void updateWindowTitleWithActiveGpu(const wchar_t* runtimeTitle)
    {
        IDXGIFactory1* factory = nullptr;
        if (FAILED(CreateDXGIFactory1(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))))
        {
            return;
        }
        const LUID active = GetUseDirect3D11AdapterLUID();
        for (UINT index = 0;; ++index)
        {
            IDXGIAdapter1* adapter = nullptr;
            if (factory->EnumAdapters1(index, &adapter) != S_OK)
            {
                break;
            }
            DXGI_ADAPTER_DESC1 desc{};
            const HRESULT hr = adapter->GetDesc1(&desc);
            adapter->Release();
            if (SUCCEEDED(hr) && desc.AdapterLuid.LowPart == active.LowPart && desc.AdapterLuid.HighPart == active.HighPart)
            {
                wchar_t gpuName[32]{};
                Render::formatGpuName(desc.Description, gpuName, std::size(gpuName));
                const std::wstring title=std::wstring(runtimeTitle)+L" · "+gpuName;
                if (SetMainWindowText(title.c_str()) == -1)
                {
                    ErrorLogAdd(L"Lỗi DxLib: không cập nhật được tên GPU trên tiêu đề cửa sổ.\n");
                }
                break;
            }
        }
        factory->Release();
    }
}

namespace
{
    template<class Application>
    int runApplication(Application& game, Display& display, HANDLE stop, HANDLE ready, const wchar_t* title)
    {
        if(!game.Init())
        {
            showError(game.startupError()[0]?game.startupError():initErrorText(game.initError()),title);
            return -1;
        }

        bool flipErrorLogged=false, readySignalled=false;
        LONGLONG last=GetNowHiPerformanceCount();
        while(ProcessMessage()==0)
        {
            if(stop && WaitForSingleObject(stop,0)==WAIT_OBJECT_0)break;
            const LONGLONG now=GetNowHiPerformanceCount();
            const float dt=std::min(static_cast<float>(now-last)/1000000.f,Config::MAX_DT);
            last=now;

            game.Update(dt);
            if(game.initError()!=Render::InitError::None)
            {
                showError(initErrorText(game.initError()),title);
                return -1;
            }
            if(ready && !readySignalled && game.ready())
            {
                if(!SetEvent(ready)) {showError(L"シーンの読み込み状態を通知できませんでした。",title);return -1;}
                readySignalled=true;
            }
            if(game.takeFullscreenRequest())
            {
                if(!display.toggle())showError(L"表示モードを切り替えられません。F11でもう一度お試しください。",title);
                game.displayChanged(display.fullscreen());
                last=GetNowHiPerformanceCount();
            }
            if(game.quitRequested())break;
            game.Render();
            if(ScreenFlip()==-1 && !flipErrorLogged)
            {
                static_cast<void>(ErrorLogAdd(L"Lỗi DxLib: ScreenFlip thất bại.\n"));
                flipErrorLogged=true;
            }
        }
        return 0;
    }
}

int WINAPI WinMain(_In_ HINSTANCE, _In_opt_ HINSTANCE, _In_ LPSTR arguments, _In_ int)
{
    if (HMODULE user32 = GetModuleHandleW(L"user32.dll"))
    {
        using SetDpiCtxFn = BOOL(WINAPI*)(DPI_AWARENESS_CONTEXT);
        if (auto fn = reinterpret_cast<SetDpiCtxFn>(GetProcAddress(user32, "SetProcessDpiAwarenessContext")))
        {
            fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        }
    }
    std::wstring runtimeTitle=applicationTitle();
    const auto reportError=[&runtimeTitle](const wchar_t* message){showError(message,runtimeTitle.c_str());};
    std::filesystem::path projectPath;
    std::wstring stopName,readyName;
    int argumentCount=0;wchar_t** wideArguments=CommandLineToArgvW(GetCommandLineW(),&argumentCount);
    if(!wideArguments) {reportError(L"起動引数を読み取れませんでした。");return -1;}
    for(int i=1;i<argumentCount;++i)
    {
        const std::wstring key=wideArguments[i];
        if(key==L"--project" || key==L"--editor-stop" || key==L"--editor-ready")
        {
            if(i+1>=argumentCount) {LocalFree(wideArguments);reportError(L"起動引数の値が指定されていません。");return -1;}
            const std::wstring value=wideArguments[++i];
            if(key==L"--project")projectPath=std::filesystem::absolute(value);
            else if(key==L"--editor-stop")stopName=value;
            else readyName=value;
        }
    }
    LocalFree(wideArguments);
    struct EventHandles {HANDLE stop=nullptr,ready=nullptr;~EventHandles(){if(stop)CloseHandle(stop);if(ready)CloseHandle(ready);}} events;
    if(!stopName.empty())events.stop=OpenEventW(SYNCHRONIZE,FALSE,stopName.c_str());
    if(!readyName.empty())events.ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,readyName.c_str());
    if((!stopName.empty() && !events.stop) || (!readyName.empty() && !events.ready))
        {reportError(L"エディターのテスト実行に接続できませんでした。");return -1;}
#ifdef DXLIB_EDITOR_BUILD
    const AssetSet assets=AssetSet::EditorOr2D;
#else
    auto assets=AssetSet::Game;
    const bool projectFromArguments=!projectPath.empty();
    std::filesystem::path packageRoot;
    std::wstring executable(32768,L'\0');
    const DWORD length=GetModuleFileNameW(nullptr,executable.data(),static_cast<DWORD>(executable.size()));
    if(length>0 && length<executable.size())
    {
        executable.resize(length);
        const auto directory=std::filesystem::path(executable).parent_path();
        const auto descriptor=directory/EngineProject::EXPORTED_PROJECT;
        std::error_code error;
        if(std::filesystem::exists(descriptor,error))
        {
            packageRoot=directory;
            if(projectPath.empty())projectPath=descriptor;
        }
    }
    EngineProject project;
    if(!projectPath.empty())
    {
        runtimeTitle=Config::Editor::STUDIO_TITLE;
        if(!project.load(projectPath)) {reportError(project.error());return -1;}
        runtimeTitle=project.name;
        if(project.kind()==EngineProject::Kind::TwoD)
        {
            reportError(L"このビルドは3Dゲーム専用です。");
            return -1;
        }
        else
        {
            auto selectedScene=std::make_unique<SceneEditor>();
            selectedScene->setAssetRoot(project.root());
            if(!selectedScene->load(project.sceneFile()))
            {
                reportError(L"選択したプロジェクトのシーンを読み込めませんでした。");
                return -1;
            }
            if(selectedScene->worldScene())assets=AssetSet::World;
        }
    }
#endif
    bool assetsReady=false;
#ifndef DXLIB_EDITOR_BUILD
    if(!packageRoot.empty())
        assetsReady=hasAssets(packageRoot.c_str(),assets) && SetCurrentDirectoryW(packageRoot.c_str())!=0;
    else
#endif
        assetsReady=locateAssetsDirectory(assets);
    if(!assetsReady)
    {
        reportError(initErrorText(assets==AssetSet::EditorOr2D?Render::InitError::Font:Render::InitError::Models));
        return -1;
    }

    // Các cài đặt này phải gọi trước DxLib_Init. Nếu hỏng thì chưa khởi tạo DxLib,
    // nên chỉ báo lỗi rồi thoát, không cần DxLib_End.
    // Tắt Log.txt ở bản Release trước mọi lời gọi DxLib khác, nếu không DxLib vẫn ghi vài dòng.
#ifndef _DEBUG
    if (SetOutApplicationLogValidFlag(FALSE) == -1)
    {
        reportError(L"DxLibのログ出力を無効にできませんでした。");
        return -1;
    }
#endif
    if (SetUseDirect3DVersion(DX_DIRECT3D_11)==-1)
    {
        reportError(initErrorText(Render::InitError::Sky));
        return -1;
    }
    // DXGI chỉ dò LUID và dung lượng VRAM để ưu tiên card rời; toàn bộ phần vẽ vẫn qua DxLib.
    bool preferNvidiaTieBreak = false;
    const GpuMode gpuMode = parseGpuMode(arguments, preferNvidiaTieBreak);
    SelectedGpu selectedGpu = findBestGpu(gpuMode, preferNvidiaTieBreak);
    if (gpuMode == GpuMode::StrictNvidia)
    {
        if (!selectedGpu.hasAdapter || SetUseDirect3D11AdapterLUID(&selectedGpu.luid) == -1)
        {
            reportError(L"--force-rtxでNVIDIA GPUを選択できません。通常起動してGPUを自動選択してください。");
            return -1;
        }
    }
    else if (gpuMode == GpuMode::Auto && selectedGpu.hasAdapter)
    {
        // Tự chọn card rời mạnh nhất hiện có, hoặc rơi êm về card tích hợp mà không báo lỗi chặn game.
        static_cast<void>(SetUseDirect3D11AdapterLUID(&selectedGpu.luid));
    }

    const bool lowVram = selectedGpu.hasAdapter &&
        selectedGpu.dedicatedVram < Config::DISCRETE_VRAM_THRESHOLD_BYTES;
    Display display;
#ifdef DXLIB_EDITOR_BUILD
    constexpr bool editorDisplay = true;
#else
    constexpr bool editorDisplay = false;
#endif
    if (!display.configure(lowVram, editorDisplay))
    {
        reportError(L"全画面表示を設定できませんでした。");
        return -1;
    }
    if (ChangeWindowMode(TRUE) != DX_CHANGESCREEN_OK)
    {
        reportError(L"ウィンドウ表示に切り替えられませんでした。");
        return -1;
    }
    if (SetGraphMode(display.windowWidth(), display.windowHeight(), Config::COLOR_BIT_DEPTH) != DX_CHANGESCREEN_OK)
    {
        reportError(L"画面サイズを設定できません。グラフィックス設定を確認してください。");
        return -1;
    }
    if (SetMainWindowText(runtimeTitle.c_str()) == -1)
    {
        reportError(L"ウィンドウのタイトルを設定できませんでした。");
        return -1;
    }
    // Vẫn chạy vòng lặp khi mất focus để ProcessMessage/ScreenFlip đều đặn và dt
    // không dồn lại; Game tự tạm dừng ván chơi khi cửa sổ không được chọn.
    if (SetAlwaysRunFlag(TRUE) == -1)
    {
        reportError(L"バックグラウンド実行を設定できませんでした。");
        return -1;
    }

#ifdef DXLIB_EDITOR_BUILD
    if(SetWindowUserCloseEnableFlag(FALSE)==-1) {reportError(L"未保存シーンの保護を設定できませんでした。");return -1;}
#endif
    // Phiên F5 đã có event và job riêng; không dùng khóa một tiến trình của DxLib.
    // Khóa đó chặn cả phiên thử hợp lệ khi một game khác cùng EXE đang mở.
    if(events.stop && events.ready && SetDoubleStartValidFlag(TRUE)==-1)
    {
        reportError(L"独立したテスト実行を設定できませんでした。");return -1;
    }
    if (DxLib_Init() == -1)
    {
        DxLib_End();
        reportError(L"DxLibを初期化できません。グラフィックス環境とDirectXを確認してください。");
        return -1;
    }
    DxLibGuard guard;
    if (gpuMode == GpuMode::StrictNvidia)
    {
        const auto actual = GetUseDirect3D11AdapterLUID();
        if (actual.LowPart != selectedGpu.luid.LowPart || actual.HighPart != selectedGpu.luid.HighPart)
        {
            reportError(L"選択したNVIDIA GPUを使用できていません。");
            return -1;
        }
    }
    updateWindowTitleWithActiveGpu(runtimeTitle.c_str());

    try
    {
        if (SetWindowSize(display.windowWidth(),display.windowHeight())==-1 || SetDrawScreen(DX_SCREEN_BACK) == -1)
        {
            reportError(L"描画先を設定できませんでした。");
            return -1;
        }

        // Game chứa mảng mây và sao cố định nên đặt trên heap, cấp phát một lần.
#ifdef DXLIB_EDITOR_BUILD
        auto game = std::make_unique<EditorApplication>();
        if(!projectPath.empty())game->setProjectPath(projectPath);
        return runApplication(*game,display,events.stop,events.ready,runtimeTitle.c_str());
#else
        auto game=std::make_unique<Game>();
        if(!projectPath.empty())game->setProject(project,projectFromArguments);
        return runApplication(*game,display,events.stop,events.ready,runtimeTitle.c_str());
#endif
    }
    catch (const std::exception&)
    {
        reportError(L"予期しないエラーが発生したため、終了します。");
        return -1;
    }
}
