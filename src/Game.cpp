#include "Game.h"

#include "Config.h"
#include <algorithm>
#include <windows.h>

bool Game::Init()
{
    gameText_.setJapanese(true);
    scenePhysics_.bind(editor_,clouds_);
    if(hasProject_)
    {
        editor_.setAssetRoot(project_.root());
        if(!editor_.load(project_.sceneFile())) {startupError_=L"選択したプロジェクトのシーンを読み込めませんでした。";return false;}
        developer_.setPreviewHour(project_.hour);
    }
    else editor_.load();
    if(!editor_.ensureGameplayNodes(hasProject_?project_.startStair-1:0)) {startupError_=editor_.feedback();return false;}
    if(!world_.validate(editor_)) {startupError_=world_.error();return false;}
    if(editor_.worldScene())world_.capture(editor_);
    render_.setEditor(&editor_);
    render_.setGameJapanese(true);
    initError_ = render_.init(clouds_, true,editor_.worldScene());
    if (initError_ != ::Render::InitError::None)
    {
        return false;
    }
    if (!editor_.worldScene())
    {
        oceanAudio_.load();
        butterflyAudio_.load();
        gameplayAudio_.load();
    }
    wchar_t skip[2]{};
    if (hasProject_ || (GetEnvironmentVariableW(L"CLOUD_DXLIB_SKIP_INTRO", skip, 2) == 1 && skip[0] == L'1'))
    {
        skipOpening_=true;
        opening_.stage = ::Render::OpeningStage::VeilOut;
    }
    else
    {
        opening_.stage = ::Render::OpeningStage::Title;
        opening_.elapsed = 0.0f;
        opening_.focus = 0;
        opening_.hover = -1;
        input_.releaseMouse();
    }
    return true;
}

void Game::Reset()
{
    oceanAudio_.reset();
    butterflyAudio_.reset();
    gameplayAudio_.reset();
    environment_.resetJourney(-1);
    world_.stop();
    if(editor_.worldScene())
    {
        startupError_=L"";paused_=false;quitRequested_=false;
        world_.restore(editor_);camera_.reset({});camera_.setEditorView(true);
        if(!world_.start(editor_,clouds_,input_)) {startupError_=world_.error();quitRequested_=true;}
        world_.camera(camera_);state_=State::Play;return;
    }
    editor_.configureGameplay(player_,camera_);
    clouds_.reset(hasProject_?static_cast<unsigned>(project_.seed):0);
    editor_.applyCloudOffsets(clouds_);
    player_.reset(clouds_.startHeight());
    clouds_.extend(player_.position().z);
    clouds_.snapInterpolation();
    camera_.reset(player_.position());
    score_ = 0;
    if(editor_.playerStartIndex()>=0 || (hasProject_ && project_.startStair>1))
    {
        const int id=editor_.spawnAnchor(hasProject_?project_.startStair-1:0);clouds_.prepareSpawn(id);
        editor_.placePlayer(player_,clouds_,id);camera_.reset(player_.position());score_=id;
    }
    checkpointId_ = -1;
    environment_.resetJourney(player_.supportingCloud());
    landingMarker_ = LandingMarker{};
    overTicks_ = 0;
    physicsTime_ = 0.0;
    renderAlpha_ = 1.0f;
    paused_ = false;
    confirmQuit_ = false;
    state_ = opening_.stage == ::Render::OpeningStage::Done ? State::Play : State::Ready;
    if(!world_.start(editor_,clouds_,input_)) {startupError_=world_.error();quitRequested_=true;}
}

void Game::enterGameFromOpening()
{
    state_ = State::Play;
    paused_ = false;
    confirmQuit_ = false;
    physicsTime_ = 0.0;
    renderAlpha_ = 1.0f;
    player_.snapInterpolation();
    clouds_.snapInterpolation();
    opening_.stage = ::Render::OpeningStage::VeilIn;
    opening_.elapsed = 0.0f;
    input_.suppressGameplay();
}

void Game::activateOpeningItem(int item)
{
    if (item == 0)
    {
        opening_.stage = ::Render::OpeningStage::Logo;
        opening_.elapsed = 0.0f;
        opening_.hover = -1;
    }
    else if (item == 1) quitRequested_ = true;
    else if (item == 2) opening_.reducedMotion = !opening_.reducedMotion;
}

void Game::updateOpening(float dt)
{
    using Stage = ::Render::OpeningStage;
    input_.update(false);
    if (input_.fullscreenPressed())
    {
        input_.suppressGameplay();
        input_.releaseMouse();
        fullscreenRequested_ = true;
        return;
    }
    if (!input_.windowActive())
    {
        return;
    }

    const float clampedDt = std::clamp(dt, 0.0f, Config::MAX_DT);
    if (!opening_.reducedMotion)
    {
        opening_.clock += clampedDt;
    }
    opening_.elapsed += clampedDt;

    if (opening_.stage == Stage::Title)
    {
        const int px = input_.pointerX();
        const int py = input_.pointerY();
        auto inside = [px, py](int x, int y, int w, int h) {
            return px >= x && px < x + w && py >= y && py < y + h;
        };
        opening_.hover = -1;
        if (inside(Config::Opening::BTN_X, Config::Opening::START_BTN_Y, Config::Opening::BTN_W, Config::Opening::START_BTN_H))
        {
            opening_.hover = 0;
        }
        else if (inside(Config::Opening::BTN_X, Config::Opening::QUIT_BTN_Y, Config::Opening::BTN_W, Config::Opening::QUIT_BTN_H))
        {
            opening_.hover = 1;
        }
        else if (inside(Config::Opening::BTN_X, Config::Opening::MOTION_BTN_Y, Config::Opening::BTN_W, Config::Opening::MOTION_BTN_H))
        {
            opening_.hover = 2;
        }

        const bool next = input_.uiPressed(Input::UiAction::Down) ||
                          (input_.uiPressed(Input::UiAction::NextTab) && !input_.sprintHeld());
        const bool prev = input_.uiPressed(Input::UiAction::Up) ||
                          (input_.uiPressed(Input::UiAction::NextTab) && input_.sprintHeld());
        if (next) opening_.focus = (opening_.focus + 1) % Config::Opening::MENU_ITEMS;
        if (prev) opening_.focus = (opening_.focus + Config::Opening::MENU_ITEMS - 1) % Config::Opening::MENU_ITEMS;

        int activated = -1;
        if (input_.leftPressed() && opening_.hover >= 0)
        {
            opening_.focus = opening_.hover;
            activated = opening_.hover;
        }
        else if (input_.uiPressed(Input::UiAction::Activate) || input_.spacePressed())
        {
            activated = opening_.focus;
        }

        activateOpeningItem(activated);
        return;
    }

    const bool skipRequested = opening_.elapsed > Config::Opening::SKIP_GUARD_SECONDS &&
        (input_.quitPressed() || input_.uiPressed(Input::UiAction::Activate) || input_.actionPressed());
    if (opening_.stage == Stage::Logo || opening_.stage == Stage::GameTitle)
    {
        if (skipRequested)
        {
            opening_.stage = Stage::VeilOut;
            opening_.elapsed = 0.0f;
            return;
        }
    }

    if (opening_.stage == Stage::Logo && opening_.elapsed >= Config::Opening::LOGO_SECONDS)
    {
        opening_.stage = Stage::GameTitle;
        opening_.elapsed = 0.0f;
    }
    else if (opening_.stage == Stage::GameTitle && opening_.elapsed >= Config::Opening::GAME_TITLE_SECONDS)
    {
        opening_.stage = Stage::VeilOut;
        opening_.elapsed = 0.0f;
    }
    else if (opening_.stage == Stage::VeilOut && worldInitialized_ && opening_.elapsed >= Config::Opening::VEIL_OUT_SECONDS)
    {
        enterGameFromOpening();
    }
}

void Game::action()
{
    if (state_ == State::Over || state_ == State::Won)
    {
        if (!canRestart()) return;
        if (state_ == State::Over && checkpointId_ >= 0) respawnAtCheckpoint();
        else Reset();
        return;
    }
    if (state_ == State::Ready)
    {
        state_ = State::Play;
    }
    const Player previousPlayer = player_;
    player_.jump(camera_.worldDirection(input_.moveX(), input_.moveZ()), input_.sprintHeld());
    gameplayAudio_.observe(previousPlayer, player_, environment_.journeyAmount(), gameplayAudioActive());
}

void Game::respawnAtCheckpoint()
{
    gameplayAudio_.reset();
    clouds_.restoreHazards();
    Vec3 position = clouds_.cloudPosition(checkpointId_);
    float height = 0;
    if (!clouds_.supportAt(checkpointId_, position.x, position.z, height)) { Reset(); return; }
    position.y = height;
    player_.placeAt(position, checkpointId_);
    environment_.resetJourney(checkpointId_);
    clouds_.snapInterpolation();
    camera_.reset(position);
    landingMarker_ = {};
    physicsTime_ = 0;
    renderAlpha_ = 1.0f;
    overTicks_ = 0;
    paused_ = false;
    confirmQuit_ = false;
    state_ = State::Play;
    input_.suppressGameplay();
    input_.releaseMouse();
}

void Game::Update(float dt)
{
    updateGameplay(dt);
    const bool soundActive = gameplayAudioActive();
    gameplayAudio_.setActive(soundActive);
    const bool active = soundActive && state_ == State::Play;
    const auto region = active ? EnvironmentRegion::sample(clouds_, player_.position(), player_.seaLevel(),environment_.journeyAmount()) : EnvironmentRegion::State{};
    oceanAudio_.update(dt, region, active);
    butterflyAudio_.update(dt, environment_.journeyAmount(), player_.supportingCloud(), active);
}

bool Game::gameplayAudioActive() const
{
    return worldInitialized_ && !editor_.worldScene() && input_.windowActive() &&
        !frozen() && !quitRequested_ && !editor_.open() && !developer_.open() &&
        (state_ == State::Play || state_ == State::Won) &&
        !(developer_.enabled() && developer_.settings().pause) &&
        (opening_.stage == ::Render::OpeningStage::Done || opening_.stage == ::Render::OpeningStage::VeilIn);
}

void Game::updateGameplay(float dt)
{
    using Stage = ::Render::OpeningStage;
    if (!worldInitialized_)
    {
        initError_=render_.advanceLoading(clouds_);
        if (initError_!=::Render::InitError::None) return;
        if (render_.ready())
        {
            worldInitialized_=true;
            Reset();
            if(!render_.validateSceneModels()) {initError_=::Render::InitError::Models;return;}
            if(!render_.validateSceneTextures()) {startupError_=render_.textureError();initError_=::Render::InitError::Material;return;}
            if (skipOpening_) enterGameFromOpening();
        }
    }
    if(!worldInitialized_ && editor_.worldScene())return;
    if(editor_.worldScene())
    {
        input_.update(false);
        if(input_.quitPressed() || input_.windowCloseRequested()) {quitRequested_=true;return;}
        if(input_.fullscreenPressed()) {fullscreenRequested_=true;return;}
        if(input_.restartPressed()) {Reset();return;}
        if(input_.windowActive() && !paused_)
        {
            if(!world_.update(dt)) {startupError_=world_.error();paused_=true;}
            if(!world_.camera(camera_))
            {
                if(input_.rightHeld() && worldOrbiting_)camera_.orbit(static_cast<float>(input_.pointerX()-worldPointerX_),static_cast<float>(input_.pointerY()-worldPointerY_));
                auto target=camera_.target();const auto direction=camera_.worldDirection(input_.editorMoveX(),input_.editorMoveZ());
                const float step=Config::Editor::CAMERA_SPEED*std::clamp(dt,0.0f,Config::MAX_DT);
                target.x+=direction.x*step;target.y+=input_.editorMoveY()*step;target.z+=direction.z*step;camera_.update(dt,target);
            }
        }
        worldOrbiting_=input_.rightHeld();worldPointerX_=input_.pointerX();worldPointerY_=input_.pointerY();
        return;
    }
    if (opening_.stage != Stage::Done && opening_.stage != Stage::VeilIn)
    {
        updateOpening(dt);
        return;
    }

    if (opening_.stage == Stage::VeilIn)
    {
        opening_.elapsed += std::clamp(dt, 0.0f, Config::MAX_DT);
        if (opening_.elapsed >= Config::Opening::VEIL_IN_SECONDS)
        {
            opening_.stage = Stage::Done;
            opening_.elapsed = 0.0f;
        }
    }

    input_.update(!editor_.open() && !developer_.open() && !confirmQuit_ && state_ != State::Over && state_ != State::Won);
    paused_ = state_ != State::Over && state_ != State::Won && !input_.windowActive();
    if (input_.cloudShaderPressed()) render_.toggleCloudShader();
    if (input_.characterStylePressed()) render_.toggleCharacterStyle();
    if (input_.fullscreenPressed())
    {
        input_.suppressGameplay();
        input_.releaseMouse();
        fullscreenRequested_ = true;
        return;
    }
    const bool wasEditorOpen=editor_.open();
    if(input_.windowActive() && !developer_.open() && !confirmQuit_ && input_.editorPressed(Input::EditorAction::Toggle))
        editor_.toggle(player_.interpolated(renderAlpha_).position(),editorCamera_);
    if(editor_.open())
    {
        if(input_.quitPressed())editor_.toggle(player_.position(),editorCamera_);
        else
        {
            SceneEditor::Ray ray;
            render_.editorRay(input_.pointerX(),input_.pointerY(),editorCamera_,ray.origin,ray.direction);ray.valid=true;
            editor_.update(input_,dt,clouds_,ray,editorCamera_,player_.supportingCloud());
            editor_.applyCloudOffsets(clouds_);
            if(editor_.selected()>=0 && editor_.at(editor_.selected()).type==SceneEditor::Type::PlayerStart)
            {
                clouds_.prepareSpawn(editor_.spawnAnchor(0));editor_.placePlayer(player_,clouds_,0);
            }
        }
    }
    if(wasEditorOpen || editor_.open())
    {
        if(wasEditorOpen && !editor_.open())player_.releaseSceneSupport();
        landingMarker_.visible=false;physicsTime_=0;
        input_.suppressGameplay();input_.releaseMouse();return;
    }
    const bool wasDeveloperOpen = developer_.open();
    const auto command = developer_.update(input_, dt);
    if (wasDeveloperOpen || developer_.open() || command != DeveloperMode::Command::None)
    {
        landingMarker_.visible = false;
        input_.suppressGameplay();
        input_.releaseMouse();
        if (input_.windowActive()) developerCommand(command);
        return;
    }

    if (input_.quitPressed())
    {
        if (state_ == State::Play && !confirmQuit_)
        {
            confirmQuit_ = true;
            input_.releaseMouse();
        }
        else
        {
            quitRequested_ = true;
            input_.releaseMouse();
            return;
        }
    }
    else if (confirmQuit_ && input_.actionPressed())
    {
        // Cú bấm để chơi tiếp chỉ đóng hộp hỏi, không tính là nhảy.
        confirmQuit_ = false;
        return;
    }

    if (frozen())
    {
        return;
    }
    if (input_.restartPressed())
    {
        Reset();
        input_.releaseMouse();
        return;
    }
    if (developer_.enabled() && developer_.settings().pause)
    {
        input_.releaseMouse();
        return;
    }
    camera_.orbit(input_.mouseDx(), input_.mouseDy());
    camera_.update(0.0f, player_.interpolated(renderAlpha_).position());
    if (input_.actionPressed())
    {
        action();
        if (state_ == State::Ready)
        {
            return;
        }
    }

    physicsTime_ += static_cast<double>(dt) * (developer_.enabled() ? developer_.settings().timeScale : 1.0f);
    while (physicsTime_ >= Config::PHYSICS_DT)
    {
        step(static_cast<float>(Config::PHYSICS_DT));
        physicsTime_ -= Config::PHYSICS_DT;
    }
    renderAlpha_ = std::clamp(static_cast<float>(physicsTime_ / Config::PHYSICS_DT), 0.0f, 1.0f);

    landingMarker_.visible = state_ != State::Over && state_ != State::Won &&
        player_.predictLanding(camera_.worldDirection(input_.moveX(), input_.moveZ()), clouds_, landingMarker_,&scenePhysics_);
    camera_.update(dt, player_.interpolated(renderAlpha_).position());
}

void Game::developerCommand(DeveloperMode::Command command)
{
    if (command == DeveloperMode::Command::None) return;
    if (command == DeveloperMode::Command::Fullscreen) { fullscreenRequested_ = true; return; }
    if (command == DeveloperMode::Command::Step)
    {
        if (!paused_ && !confirmQuit_)
        {
            step(static_cast<float>(Config::PHYSICS_DT));
            renderAlpha_ = 1.0f;
            camera_.update(0, player_.position());
        }
        return;
    }
    if (command == DeveloperMode::Command::Regenerate)
    {
        Reset();
        clouds_.reset(static_cast<unsigned>(developer_.settings().seed));
        editor_.applyCloudOffsets(clouds_);
        editor_.configureGameplay(player_,camera_);
        clouds_.snapInterpolation();
        player_.reset(clouds_.startHeight());
        if(editor_.playerStartIndex()>=0) {clouds_.prepareSpawn(editor_.spawnAnchor(0));editor_.placePlayer(player_,clouds_,0);score_=editor_.spawnAnchor(0);}
        camera_.reset(player_.position());
        environment_.resetJourney(player_.supportingCloud());
        return;
    }
    int id = developer_.settings().stair - 1;
    if (command == DeveloperMode::Command::ButterflyPreset) id = developer_.settings().firstStair - 1;
    if (command == DeveloperMode::Command::Win) id = Config::STAIR_COUNT - 1;
    clouds_.prepareSpawn(id);
    clouds_.snapInterpolation();
    Vec3 position = clouds_.cloudPosition(id);
    float height = 0;
    if (!clouds_.supportAt(id, position.x, position.z, height)) return;
    position.y = height;
    if (command == DeveloperMode::Command::Fall) { position.x += Config::CLOUD_HALF_W * 3; position.y = player_.seaLevel() + 3; id = -1; }
    gameplayAudio_.reset();
    player_.placeForDeveloper(position, id);
    if(id>=0)environment_.resetJourney(id);
    camera_.reset(position);
    score_ = std::max(0, id);
    state_ = State::Play;
    confirmQuit_ = false;
    physicsTime_ = 0;
    renderAlpha_ = 1.0f;
    overTicks_ = 0;
    if (command == DeveloperMode::Command::Win) step(static_cast<float>(Config::PHYSICS_DT));
}

void Game::step(float dt)
{
    if(!world_.update(dt) && world_.error()[0]) {startupError_=world_.error();paused_=true;return;}
    if (state_ == State::Over || state_ == State::Won)
    {
        if (!canRestart())
        {
            ++overTicks_;
        }
        return;
    }
    player_.capturePreviousState();
    clouds_.advance(dt, player_.grounded() ? player_.supportingCloud() : -1,
        player_.grounded() || player_.motion() == Player::Motion::Bounce ? player_.supportingCloud() : -1);

    const Vec3 direction = camera_.worldDirection(input_.moveX(), input_.moveZ());
    const Player previousPlayer = player_;
    player_.update(dt, direction, clouds_, state_ == State::Play, score_, input_.turn(), input_.sprintHeld(),&scenePhysics_);
    environment_.advanceJourney(dt,player_,clouds_);
    gameplayAudio_.observe(previousPlayer, player_, environment_.journeyAmount(), gameplayAudioActive());
    if (state_ == State::Play && player_.grounded() && Config::isCheckpointStair(player_.supportingCloud() + 1))
    {
        checkpointId_ = std::max(checkpointId_, player_.supportingCloud());
    }
    if (state_ == State::Play && player_.isBelowSea())
    {
        state_ = State::Over;
        overTicks_ = 0;
        player_.stopAtSea(player_.seaLevel());
        player_.snapInterpolation();
        input_.releaseMouse();
    }
    if (state_ == State::Play && player_.grounded() &&
        player_.supportingCloud() == Config::STAIR_COUNT - 1)
    {
        state_ = State::Won;
        overTicks_ = 0;
        input_.releaseMouse();
    }
    clouds_.extend(player_.position().z);
}

void Game::Render()
{
    if(editor_.worldScene() && worldInitialized_)
    {
        render_.beginFrame(camera_);render_.drawSceneWorld(clouds_,camera_,false);
        render_.drawWorldStatus(startupError_[0]?startupError():L"実行中 · R：再実行 · Esc：終了");return;
    }
    using Stage = ::Render::OpeningStage;
    if (opening_.stage != Stage::Done && opening_.stage != Stage::VeilIn)
    {
        render_.beginOpeningFrame();
        render_.drawOpening(opening_);
        return;
    }

    const bool pausedSim = frozen() || state_ != State::Play || (developer_.enabled() && developer_.settings().pause);
    const float alpha = pausedSim ? 1.0f : renderAlpha_;
    clouds_.setRenderAlpha(alpha);
    const Player visualPlayer = player_.interpolated(alpha);

    const Camera& view=editor_.open()?editorCamera_:camera_;
    render_.beginFrame(view);
    render_.setDeveloper(&developer_);
    render_.drawWorld(visualPlayer, clouds_, view, landingMarker_, score_,
        !developer_.open() && !editor_.open() && state_ == State::Play,environment_.journeyAmount());
    if(editor_.open()) {render_.drawEditorPanel(editor_);return;}
    render_.drawHud(score_, visualPlayer.position().y, checkpointId_, visualPlayer.supportingCloud());
    if (!developer_.open() && state_ == State::Play)
    {
        render_.drawNavigation(visualPlayer, clouds_);
        render_.drawGameplayCard(visualPlayer, clouds_, landingMarker_, checkpointId_);
    }
    if (developer_.open())
    {
        render_.drawDeveloperPanel(developer_, visualPlayer, clouds_, static_cast<int>(state_));
    }
    else if (paused_)
    {
        render_.drawPausedMessage();
    }
    else if (confirmQuit_)
    {
        render_.drawQuitConfirmMessage();
    }
    else if (state_ == State::Ready)
    {
        render_.drawReadyMessage();
    }
    else if (state_ == State::Over)
    {
        render_.drawOverMessage(score_, canRestart(), checkpointId_);
    }
    else if (state_ == State::Won)
    {
        render_.drawWonMessage(canRestart());
    }

    if (opening_.stage == Stage::VeilIn)
    {
        const float t = std::clamp(opening_.elapsed / Config::Opening::VEIL_IN_SECONDS, 0.0f, 1.0f);
        const float smooth = t * t * (3.0f - 2.0f * t);
        render_.drawOpeningVeil(1.0f - smooth);
    }
}
