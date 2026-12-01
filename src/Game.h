#pragma once

#include "Camera.h"
#include "Cloud.h"
#include "Input.h"
#include "Player.h"
#include "Render.h"
#include "DeveloperMode.h"
#include "SceneEditor.h"
#include "EngineProject.h"
#include "ScenePhysics.h"
#include "SceneWorld.h"
#include "OceanAudio.h"
#include "ButterflyAudio.h"
#include "GameplayAudio.h"
#include "StudioText.h"

// Trạng thái và vòng đời của một ván chơi.
class Game
{
public:
    enum class State
    {
        Ready,
        Play,
        Over,
        Won
    };

    // Gọi sau DxLib_Init. Trả về false nếu không thiết lập được phần vẽ;
    // initError() cho biết bước nào hỏng để main báo lỗi đúng nguyên nhân.
    bool Init();
    void Update(float dt);
    void Render();
    void Reset();
    void setProject(const EngineProject& project) { project_=project;hasProject_=true; }
    bool ready() const { return worldInitialized_; }
    const wchar_t* startupError() const { return gameText_.get(startupError_); }

    ::Render::InitError initError() const { return initError_; }
    bool quitRequested() const { return quitRequested_; }
    bool takeFullscreenRequest() { const bool requested=fullscreenRequested_;fullscreenRequested_=false;return requested; }
    void displayChanged(bool fullscreen) { render_.onDisplayChanged();developer_.setFullscreen(fullscreen);input_.releaseMouse();physicsTime_=0;renderAlpha_=1.0f; }

private:
    EngineProject project_;
    bool hasProject_=false;
    const wchar_t* startupError_=L"";
    StudioText gameText_;
    void updateOpening(float dt);
    void activateOpeningItem(int item);
    void updateGameplay(float dt);
    void enterGameFromOpening();
    void respawnAtCheckpoint();
    int checkpointId_=-1;
    void action();
    void step(float dt);
    bool gameplayAudioActive() const;
    void developerCommand(DeveloperMode::Command command);
    // Đang tạm dừng (mất focus) hoặc đang hỏi thoát: đóng băng thời gian ván chơi.
    bool frozen() const { return paused_ || confirmQuit_; }
    bool canRestart() const { return overTicks_ >= Config::RESTART_DELAY_TICKS; }

    Input input_;
    DeveloperMode developer_;
    SceneEditor editor_;
    Camera editorCamera_;
    Player player_;
    CloudField clouds_;
    ScenePhysics scenePhysics_;
    Camera camera_;
    ::Render render_;
    OceanAudio oceanAudio_;
    ButterflyAudio butterflyAudio_;
    GameplayAudio gameplayAudio_;
    EnvironmentRegion environment_;
    SceneWorld world_;
    int worldPointerX_=0,worldPointerY_=0;
    bool worldOrbiting_=false;
    State state_ = State::Ready;
    ::Render::InitError initError_ = ::Render::InitError::None;
    int score_ = 0;
    LandingMarker landingMarker_{};
    int overTicks_ = 0;
    double physicsTime_ = 0.0;
    float renderAlpha_ = 1.0f;
    ::Render::OpeningView opening_{};
    bool paused_ = false;
    bool confirmQuit_ = false;
    bool quitRequested_ = false;
    bool fullscreenRequested_=false;
    bool worldInitialized_=false, skipOpening_=false;
};
