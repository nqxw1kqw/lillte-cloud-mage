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
    void setProject(const EngineProject& project,bool skipOpening=true)
    {
        project_=project;
        hasProject_=true;
        skipOpening_=skipOpening;
    }
    bool ready() const { return worldInitialized_; }
    const wchar_t* startupError() const { return gameText_.game(gameText_.get(startupError_)); }

    ::Render::InitError initError() const { return initError_; }
    bool quitRequested() const { return quitRequested_; }
    bool takeFullscreenRequest() { const bool requested=fullscreenRequested_;fullscreenRequested_=false;return requested; }
    void displayChanged(bool fullscreen) { render_.onDisplayChanged();developer_.setFullscreen(fullscreen);input_.releaseMouse();physicsTime_=0;renderAlpha_=1.0f; }

private:
    EngineProject project_;
    bool hasProject_=false;
    const wchar_t* startupError_=L"";
    StudioText gameText_;
    bool updateLanguage();
    void updateOpening(float dt);
    void advanceOpening(float dt);
    void activateOpeningItem(int item);
    void updateGameplay(float dt);
    void updateWorld(float dt);
    bool enterWorldScene(SceneWorld::Transition destination);
    void updatePauseMenu();
    void enterGameFromOpening();
    void respawnAtCheckpoint();
    void updateTutorial(float dt);
    int checkpointId_=-1;
    void action();
    void step(float dt);
    bool gameplayAudioActive() const;
    void developerCommand(DeveloperMode::Command command);
    // Đóng băng lượt chơi nếu mất focus hoặc đang mở menu Esc.
    bool frozen() const { return paused_ || pauseMenuOpen_; }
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
    std::unique_ptr<SceneEditor> activeWorldScene_;
    std::unique_ptr<SceneWorld> activeWorld_;
    int activeWorldIndex_=0;
    const wchar_t* worldTransitionError_=nullptr;
    int worldPointerX_=0,worldPointerY_=0;
    bool worldOrbiting_=false;
    State state_ = State::Ready;
    ::Render::InitError initError_ = ::Render::InitError::None;
    int score_ = 0;
    LandingMarker landingMarker_{};
    int overTicks_ = 0;
    double physicsTime_ = 0.0;
    float renderAlpha_ = 1.0f;
    float tutorialElapsed_ = Config::Tutorial::INTRO_SECONDS;
    Config::Tutorial::Lesson tutorialLesson_=Config::Tutorial::Lesson::None;
    float tutorialLessonElapsed_=0;
    unsigned tutorialSeen_=0,tutorialPending_=0;
    bool dreamWelcomeShown_=false;
    float dreamWelcomeElapsed_=Config::Tutorial::WELCOME_SECONDS;
    ::Render::OpeningView opening_{};
    bool paused_ = false;
    bool pauseMenuOpen_ = false;
    int pauseMenuFocus_=0, pauseMenuHover_=-1;
    bool quitRequested_ = false;
    bool fullscreenRequested_=false;
    bool worldInitialized_=false, skipOpening_=false;
};
