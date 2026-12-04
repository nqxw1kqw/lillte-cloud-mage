#include "Game.h"

#include "Config.h"
#include <algorithm>
#include <windows.h>

bool Game::Init()
{
    gameText_.setJapanese(true);
    gameText_.load(Config::Ui::LANGUAGE_FILE);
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
    render_.setGameJapanese(gameText_.japanese());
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
    if (skipOpening_ || (GetEnvironmentVariableW(L"CLOUD_DXLIB_SKIP_INTRO", skip, 2) == 1 && skip[0] == L'1'))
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
    render_.restartStudioAnimations();
    oceanAudio_.reset();
    butterflyAudio_.reset();
    gameplayAudio_.reset();
    environment_.resetJourney(-1);
    world_.stop();
    if(editor_.worldScene())
    {
        worldTransitionError_=nullptr;
        const bool returning=static_cast<bool>(activeWorld_);
        activeWorld_.reset();render_.setEditor(&editor_);activeWorldScene_.reset();activeWorldIndex_=0;
        startupError_=L"";paused_=false;quitRequested_=false;
        world_.restore(editor_);camera_.reset({});camera_.setEditorView(true);
        if(editor_.spawnPoint(0)>=0 && !world_.placePlayer(editor_,clouds_,0))
        {startupError_=L"開始地点 0 にプレイヤーを配置できません。";quitRequested_=true;return;}
        if(returning && (!render_.validateSceneModels() || !render_.validateSceneTextures()))
        {startupError_=L"開始シーンの素材を読み込めません。";quitRequested_=true;return;}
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
    tutorialElapsed_=player_.courseCloud()<Config::MOTH_CLOUD_ID?0.f:Config::Tutorial::INTRO_SECONDS;
    tutorialLesson_=player_.courseCloud()<Config::REST_ISLAND_ID?Config::Tutorial::Lesson::Controls:Config::Tutorial::Lesson::None;
    tutorialLessonElapsed_=0;tutorialSeen_=0;tutorialPending_=0;
    dreamWelcomeShown_=player_.courseCloud()>=Config::REST_ISLAND_ID;
    dreamWelcomeElapsed_=Config::Tutorial::WELCOME_SECONDS;
    landingMarker_ = LandingMarker{};
    overTicks_ = 0;
    physicsTime_ = 0.0;
    renderAlpha_ = 1.0f;
    paused_ = false;
    pauseMenuOpen_ = false;
    state_ = opening_.stage == ::Render::OpeningStage::Done ? State::Play : State::Ready;
    if(!world_.start(editor_,clouds_,input_)) {startupError_=world_.error();quitRequested_=true;}
}

void Game::enterGameFromOpening()
{
    state_ = State::Play;
    paused_ = false;
    pauseMenuOpen_ = false;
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
}

bool Game::updateLanguage()
{
    if(editor_.open() || editor_.worldScene() || input_.textActive() || !input_.windowActive() || !input_.leftPressed())return false;
    if(opening_.stage!=::Render::OpeningStage::Title)return false;
    using namespace Config::Ui;
    const int x=input_.pointerX(),y=input_.pointerY();
    if(y<LANGUAGE_Y || y>=LANGUAGE_Y+LANGUAGE_H)return false;
    const int slot=(x-LANGUAGE_X)/(LANGUAGE_W+8);
    if(x<LANGUAGE_X || slot>1 || x>=LANGUAGE_X+slot*(LANGUAGE_W+8)+LANGUAGE_W)return false;
    gameText_.setJapanese(slot==0);
    render_.setGameJapanese(gameText_.japanese());
    if(!gameText_.save(LANGUAGE_FILE))OutputDebugStringW(L"Không lưu được ngôn ngữ của game.\n");
    input_.suppressGameplay();input_.releaseMouse();physicsTime_=0;
    return true;
}

void Game::updateOpening(float dt)
{
    using Stage = ::Render::OpeningStage;
    input_.update(false);
    if(updateLanguage())return;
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

    advanceOpening(dt);
}

void Game::advanceOpening(float dt)
{
    using Stage = ::Render::OpeningStage;
    if(!input_.windowActive())return;

    const float clampedDt = std::clamp(dt, 0.0f, Config::MAX_DT);
    if (!developer_.settings().reducedMotion)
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
            opening_.stage = input_.quitPressed()?Stage::VeilOut:
                opening_.stage==Stage::Logo?Stage::GameTitle:Stage::Story;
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
        opening_.stage = Stage::Story;
        opening_.elapsed = 0.0f;
    }
    else if(opening_.stage==Stage::Story)
    {
        if(input_.quitPressed())opening_.elapsed=Config::Opening::STORY_SECONDS;
        else if(skipRequested)
        {
            const int panel=Config::Opening::storyIndex(opening_.elapsed);
            if(opening_.elapsed-Config::Opening::storyStart(panel)>Config::Opening::SKIP_GUARD_SECONDS)
                opening_.elapsed=Config::Opening::storyStart(panel+1);
        }
        if(opening_.elapsed>=Config::Opening::STORY_SECONDS)
        {opening_.stage=Stage::VeilOut;opening_.elapsed=0;input_.suppressGameplay();}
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
    tutorialElapsed_=Config::Tutorial::INTRO_SECONDS;
    tutorialLesson_=Config::Tutorial::Lesson::None;tutorialPending_=0;
    dreamWelcomeElapsed_=Config::Tutorial::WELCOME_SECONDS;
    landingMarker_ = {};
    physicsTime_ = 0;
    renderAlpha_ = 1.0f;
    overTicks_ = 0;
    paused_ = false;
    pauseMenuOpen_ = false;
    state_ = State::Play;
    input_.suppressGameplay();
    input_.releaseMouse();
}

void Game::Update(float dt)
{
    updateGameplay(dt);
    if(worldInitialized_ && !paused_ && !pauseMenuOpen_ && !quitRequested_ &&
        (editor_.worldScene() || state_==State::Play))
        render_.advanceStudioAnimations(dt);
    const bool soundActive = gameplayAudioActive();
    gameplayAudio_.setActive(soundActive);
    const bool active = soundActive && state_ == State::Play;
    auto region = active ? EnvironmentRegion::sample(clouds_, player_.position(), player_.seaLevel(),environment_.journeyAmount()) : EnvironmentRegion::State{};
    environment_.applyEncounter(region,clouds_,clouds_.time());
    oceanAudio_.update(dt, region, clouds_.time(), camera_.worldDirection(1, 0), active);
    butterflyAudio_.update(dt, 1-environment_.dreamAmount(), Config::MOTH_CLOUD_ID, active);
}

bool Game::gameplayAudioActive() const
{
    return worldInitialized_ && !editor_.worldScene() && input_.windowActive() &&
        !frozen() && !input_.controlHeld() && !quitRequested_ && !editor_.open() && !developer_.open() &&
        (state_ == State::Play || state_ == State::Won) &&
        !(developer_.enabled() && developer_.settings().pause) &&
        (opening_.stage == ::Render::OpeningStage::Done || opening_.stage == ::Render::OpeningStage::VeilIn);
}

void Game::updatePauseMenu()
{
    using namespace Config::PauseMenu;
    if(!input_.windowActive())return;

    if(input_.quitPressed())
    {
        pauseMenuOpen_=!pauseMenuOpen_;
        if(pauseMenuOpen_)
        {
            pauseMenuFocus_=0;
            pauseMenuHover_=-1;
            physicsTime_=0;
            renderAlpha_=1;
            player_.snapInterpolation();
            clouds_.snapInterpolation();
        }
        input_.suppressGameplay();
        input_.releaseMouse();
        return;
    }

    const int x=input_.pointerX(), y=input_.pointerY();
    pauseMenuHover_=-1;
    if(x>=X+BUTTON_INSET && x<X+WIDTH-BUTTON_INSET)
    {
        for(int item=0;item<ITEM_COUNT;++item)
            if(y>=buttonTop(item) && y<buttonTop(item)+BUTTON_HEIGHT)pauseMenuHover_=item;
    }

    using Action=Input::UiAction;
    const bool tab=input_.uiPressed(Action::NextTab);
    if(input_.uiPressed(Action::Up) || (tab && input_.sprintHeld()))
        pauseMenuFocus_=(pauseMenuFocus_+ITEM_COUNT-1)%ITEM_COUNT;
    else if(input_.uiPressed(Action::Down) || tab)
        pauseMenuFocus_=(pauseMenuFocus_+1)%ITEM_COUNT;

    int selection=-1;
    if(input_.leftPressed())selection=pauseMenuHover_;
    else if(input_.uiPressed(Action::Activate) || input_.spacePressed())selection=pauseMenuFocus_;
    if(selection>=0)
    {
        pauseMenuOpen_=false;
        if(selection==1)
        {
            opening_={};
            Reset();
        }
        else if(selection==2)quitRequested_=true;
    }
    input_.suppressGameplay();
}

bool Game::enterWorldScene(SceneWorld::Transition destination)
{
    worldTransitionError_=L"移動先のシーンまたは到着地点を確認してください。";
    if(!hasProject_)return false;
    const auto file=project_.sceneFile(destination.scene);
    if(file.empty())return false;
    auto scene=std::make_unique<SceneEditor>();
    scene->setAssetRoot(project_.root());
    auto world=std::make_unique<SceneWorld>();
    if(!scene->load(file) || !scene->worldScene() || !world->validate(*scene) ||
       !world->placePlayer(*scene,clouds_,destination.spawn))return false;

    // Thử tài nguyên và hành vi trước khi hủy cảnh đang chạy.
    auto* previous=activeWorldScene_?activeWorldScene_.get():&editor_;
    render_.setEditor(scene.get());
    if(!render_.validateSceneModels() || !render_.validateSceneTextures() || !world->start(*scene,clouds_,input_))
    {
        render_.setEditor(previous);
        worldTransitionError_=L"移動先の素材や動作を読み込めません。";
        return false;
    }

    world_.stop();
    activeWorld_=std::move(world);
    activeWorldScene_=std::move(scene);
    activeWorldIndex_=destination.scene;
    worldTransitionError_=nullptr;
    startupError_=L"";
    worldOrbiting_=false;
    camera_.reset({});
    camera_.setEditorView(true);
    activeWorld_->camera(camera_);
    return true;
}

void Game::updateWorld(float dt)
{
    auto& current=activeWorld_?*activeWorld_:world_;
    const bool followed=camera_.thirdPerson();
    if(followed)camera_.orbitThirdPerson(input_.mouseDx(),input_.mouseDy());
    SceneWorld::Transition destination;
    if(!current.update(dt,&destination,&camera_)) {startupError_=current.error();paused_=true;return;}
    if(destination.scene>=0 && enterWorldScene(destination))return;
    if(!current.camera(camera_,dt))
    {
        if(followed){camera_.setEditorView(true);input_.releaseMouse();}
        else if(input_.rightHeld() && worldOrbiting_)camera_.orbit(static_cast<float>(input_.pointerX()-worldPointerX_),static_cast<float>(input_.pointerY()-worldPointerY_));
        auto target=camera_.target();const auto direction=camera_.worldDirection(input_.editorMoveX(),input_.editorMoveZ());
        const float step=Config::Editor::CAMERA_SPEED*std::clamp(dt,0.0f,Config::MAX_DT);
        target.x+=direction.x*step;target.y+=input_.editorMoveY()*step;target.z+=direction.z*step;camera_.update(dt,target);
    }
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
        input_.update(false,camera_.thirdPerson());
        if(input_.quitPressed() || input_.windowCloseRequested()) {quitRequested_=true;return;}
        if(input_.fullscreenPressed()) {fullscreenRequested_=true;return;}
        if(input_.restartPressed())
        {
            auto& current=activeWorld_?*activeWorld_:world_;
            if(current.respawnAtCheckpoint(&camera_))render_.restartStudioAnimations();
            else Reset();
            return;
        }
        if(input_.windowActive() && !paused_)updateWorld(dt);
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

    input_.update(!editor_.open() && !developer_.open() && !pauseMenuOpen_ && state_ != State::Over && state_ != State::Won);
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
    if(pauseMenuOpen_ || (input_.quitPressed() && !editor_.open() && !developer_.open()))
    {
        updatePauseMenu();
        return;
    }
    const bool wasEditorOpen=editor_.open();
    if(input_.windowActive() && !developer_.open() && input_.editorPressed(Input::EditorAction::Toggle))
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

    if (frozen())
    {
        return;
    }
    if(input_.controlHeld())
    {
        input_.suppressGameplay();physicsTime_=0;return;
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
    if(state_==State::Play && player_.courseCloud()<Config::MOTH_CLOUD_ID &&
       tutorialElapsed_<Config::Tutorial::INTRO_SECONDS)
    {
        tutorialElapsed_+=std::clamp(dt,0.f,Config::MAX_DT);
        physicsTime_=0;
        input_.suppressGameplay();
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

    landingMarker_.visible = Config::LANDING_MARKER_ENABLED && state_ != State::Over && state_ != State::Won &&
        player_.predictLanding(camera_.worldDirection(input_.moveX(), input_.moveZ()), clouds_, landingMarker_,&scenePhysics_);
    camera_.update(dt, player_.interpolated(renderAlpha_).position());
}

void Game::developerCommand(DeveloperMode::Command command)
{
    if (command == DeveloperMode::Command::None) return;
    if (command == DeveloperMode::Command::Fullscreen) { fullscreenRequested_ = true; return; }
    if (command == DeveloperMode::Command::Step)
    {
        if (!frozen())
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
    tutorialElapsed_=Config::Tutorial::INTRO_SECONDS;
    tutorialLesson_=Config::Tutorial::Lesson::None;tutorialPending_=0;tutorialLessonElapsed_=0;
    dreamWelcomeShown_=id>=Config::REST_ISLAND_ID;dreamWelcomeElapsed_=Config::Tutorial::WELCOME_SECONDS;
    if(id>=0)environment_.resetJourney(id);
    camera_.reset(position);
    score_ = std::max(0, id);
    state_ = State::Play;
    pauseMenuOpen_ = false;
    physicsTime_ = 0;
    renderAlpha_ = 1.0f;
    overTicks_ = 0;
    if (command == DeveloperMode::Command::Win) step(static_cast<float>(Config::PHYSICS_DT));
}

void Game::updateTutorial(float dt)
{
    using namespace Config::Tutorial;
    dt=std::clamp(dt,0.f,Config::MAX_DT);
    dreamWelcomeElapsed_=std::min(WELCOME_SECONDS,dreamWelcomeElapsed_+dt);
    const int course=player_.courseCloud();
    if(course>=Config::REST_ISLAND_ID)
    {
        if(!dreamWelcomeShown_)
        {
            dreamWelcomeShown_=true;dreamWelcomeElapsed_=0;
        }
        tutorialLesson_=Lesson::None;tutorialPending_=0;
        return;
    }
    if(course<0 || tutorialElapsed_<INTRO_SECONDS)return;
    auto queue=[&](int id)
    {
        if(id<0 || id>=Config::REST_ISLAND_ID)return;
        const auto at=clouds_.cloudPosition(id),p=player_.position();
        if(std::hypot(at.x-p.x,at.z-p.z)>APPROACH_DISTANCE)return;
        const unsigned bit=1u<<static_cast<unsigned>(Config::cloudKind(id));
        if(!(tutorialSeen_&bit))tutorialPending_|=bit;
    };
    queue(course);queue(course+1);
    if(tutorialLesson_!=Lesson::None)
    {
        const float hold=holdSeconds(tutorialLesson_);
        tutorialLessonElapsed_+=dt;
        // Chỉ rút ngắn sau khi đã có thời gian đọc; thẻ sau luôn chờ thẻ trước mờ hết.
        if(tutorialPending_ && tutorialLessonElapsed_>=MIN_READ &&
            (tutorialLesson_!=Lesson::Controls || course>0))
            tutorialLessonElapsed_=std::max(tutorialLessonElapsed_,hold);
        if(tutorialLessonElapsed_<hold+FADE_SECONDS)return;
        tutorialLesson_=Lesson::None;
    }
    for(unsigned kind=0;kind<4;++kind)
    {
        const unsigned bit=1u<<kind;
        if(!(tutorialPending_&bit))continue;
        tutorialPending_&=~bit;tutorialSeen_|=bit;
        tutorialLesson_=static_cast<Lesson>(static_cast<unsigned>(Lesson::Normal)+kind);
        tutorialLessonElapsed_=0;
        return;
    }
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
    Vec3 travel{player_.position().x-previousPlayer.position().x,0,player_.position().z-previousPlayer.position().z};
    if(previousPlayer.followsPlatform())
    {
        const auto carry=clouds_.displacement(previousPlayer.supportingCloud(),clouds_.previousTime(),clouds_.time());
        travel.x-=carry.x;travel.z-=carry.z;
    }
    environment_.advanceJourney(dt,player_,clouds_,travel);
    if(state_==State::Play)updateTutorial(dt);
    gameplayAudio_.observe(previousPlayer, player_, environment_.journeyAmount(), gameplayAudioActive());
    if (state_ == State::Play && player_.grounded() && Config::isCheckpointStair(player_.supportingCloud() + 1))
    {
        checkpointId_ = std::max(checkpointId_, player_.supportingCloud());
    }
    if (state_ == State::Play && (player_.isBelowSea() || environment_.encounter().hit))
    {
        state_ = State::Over;
        overTicks_ = 0;
        player_.stopAtSea(player_.isBelowSea()?player_.seaLevel():player_.position().y);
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
        const auto& current=activeWorld_?*activeWorld_:world_;
        const auto* orbitHint=camera_.thirdPerson()?L" · 右ドラッグ：視点":L"";
        render_.beginFrame(camera_);render_.drawSceneWorld(clouds_,camera_,false);
        if(startupError_[0])render_.drawWorldStatus(startupError());
        else if(worldTransitionError_)render_.drawWorldStatus(worldTransitionError_);
        else if(current.hasTriggers() && (current.pickupCount()>0 || current.checkpointActive()))
        {
            wchar_t status[256]{};
            const auto* restart=current.checkpointActive()?L"R：チェックポイントへ":L"R：最初から";
            if(current.pickupCount()>0)
                swprintf_s(status,L"アイテム %d/%d · %ls · WASD：移動 · Space：ジャンプ%ls · Esc：終了",
                    current.collectedPickups(),current.pickupCount(),restart,orbitHint);
            else swprintf_s(status,L"%ls · WASD：移動 · Space：ジャンプ%ls · Esc：終了",restart,orbitHint);
            render_.drawWorldStatus(status);
        }
        else if(hasProject_ && project_.sceneCount()>1)
        {
            wchar_t status[256]{};
            const auto name=project_.sceneLabel(activeWorldIndex_);
            swprintf_s(status,L"シーン %d/%d · %.*ls · WASD：移動 · Space：ジャンプ%ls · R：最初から · Esc：終了",
                       activeWorldIndex_+1,project_.sceneCount(),static_cast<int>(std::min<size_t>(name.size(),100)),name.data(),orbitHint);
            render_.drawWorldStatus(status);
        }
        else render_.drawWorldStatus(camera_.thirdPerson()?L"WASD：移動 · Space：ジャンプ · 右ドラッグ：視点 · R：再実行 · Esc：終了":
            L"実行中 · R：再実行 · Esc：終了");
        return;
    }
    using Stage = ::Render::OpeningStage;
    if (opening_.stage != Stage::Done && opening_.stage != Stage::VeilIn)
    {
        render_.beginOpeningFrame();
        render_.drawOpening(opening_,developer_.settings().reducedMotion);
        if(opening_.stage==Stage::Title)render_.drawLanguageSelector(true);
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
        !developer_.open() && !editor_.open() && state_ == State::Play,environment_.journeyAmount(),&environment_);
    if(editor_.open()) {render_.drawEditorPanel(editor_);return;}
    render_.drawHud(score_, visualPlayer.position().y, checkpointId_, visualPlayer.courseCloud(),environment_.encounter().direction);
    if (!developer_.open() && !pauseMenuOpen_ && state_ == State::Play)
    {
        render_.drawNavigation(visualPlayer, clouds_);
        if(visualPlayer.courseCloud()<Config::REST_ISLAND_ID)
            render_.drawTutorial(tutorialElapsed_,developer_.settings().reducedMotion,tutorialLesson_,tutorialLessonElapsed_);
        else render_.drawGameplayCard(visualPlayer, clouds_, landingMarker_, checkpointId_);
        render_.drawDreamWelcome(dreamWelcomeElapsed_);
    }
    if (developer_.open())
    {
        render_.drawDeveloperPanel(developer_, visualPlayer, clouds_, static_cast<int>(state_));
    }
    else if (pauseMenuOpen_)
    {
        render_.drawPauseMenu(pauseMenuFocus_,pauseMenuHover_);
    }
    else if (paused_)
    {
        render_.drawPausedMessage();
    }
    else if (state_ == State::Ready)
    {
        render_.drawReadyMessage();
    }
    else if (state_ == State::Over)
    {
        render_.drawOverMessage(score_, canRestart(), checkpointId_,environment_.encounter().hit?
            (environment_.encounter().ocean?L"サメの攻撃に当たった":L"赤い光線に当たった"):nullptr);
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
