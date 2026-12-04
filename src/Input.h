#pragma once

#include <chrono>
#include <array>
#include "Config.h"

// Chỉ lớp này đọc phím và chuột từ DxLib.
class Input
{
public:
    Input()=default;
    Input(const Input&)=delete;
    Input& operator=(const Input&)=delete;
    enum class UiAction { Up, Down, Left, Right, Activate, NextTab };
    bool uiPressed(UiAction action) const { return uiPressed_[static_cast<int>(action)]; }
    bool takeUiAction(UiAction action) {const int index=static_cast<int>(action);const bool pressed=uiPressed_[index];uiPressed_[index]=false;return pressed;}
    ~Input() { endTextInput();releaseMouse(); }

    bool beginTextInput(const wchar_t* initial);
    void endTextInput();
    bool refreshTextInput();
    bool restartTextInput();
    bool textComposing() const;
    bool textActive() const {return textHandle_>=0;}
    int textHandle() const {return textHandle_;}
    int textState() const {return textState_;}
    const wchar_t* textValue() const {return textValue_.data();}
    void update(bool captureMouse,bool captureOnRight=false);
    void useEditorPointerEvents() { editorPointerEvents_=true; }
    void releaseMouse();
    void suppressGameplay();
    bool developerPressed() const { return developerPressed_; }
    bool developerStepPressed() const { return developerStepPressed_; }
    bool fullscreenPressed() const { return fullscreenPressed_; }
    bool cloudShaderPressed() const { return cloudShaderPressed_; }
    bool characterStylePressed() const { return characterStylePressed_; }
    enum class EditorAction { Toggle, Save, Load, Undo, Redo, Delete, Focus, Stop, ProjectSave, ProjectOpen, ProjectNew,
                              Import, Duplicate, AssetPrevious, AssetNext, Rename, Search, Copy, Paste, Cut,
                              TileRotate, TileFlipHorizontal, TileFlipVertical, Count };
    bool editorPressed(EditorAction action) const { return editorPressed_[static_cast<int>(action)]; }
    bool takeEditorAction(EditorAction action) {const int index=static_cast<int>(action);const bool pressed=editorPressed_[index];editorPressed_[index]=false;return pressed;}
    bool rightHeld() const { return rightHeld_; }
    bool middleHeld() const { return middleHeld_; }
    bool leftDoublePressed() const { return leftDoublePressed_; }
    float wheel() const { return wheel_; }
    float editorMoveY() const { return editorMoveY_; }
    bool windowCloseRequested() const { return windowCloseRequested_; }
    float editorMoveX() const { return editorMoveX_; }
    float editorMoveZ() const { return editorMoveZ_; }
    bool leftPressed() const { return leftPressed_; }
    bool leftHeld() const { return leftHeld_; }
    int pointerX() const { return pointerX_; }
    int pointerY() const { return pointerY_; }

    bool actionPressed() const { return actionPressed_; }
    bool spacePressed() const { return spacePressed_; }
    bool quitPressed() const { return quitPressed_; }
    bool controlHeld() const { return controlHeld_; }
    bool sprintHeld() const { return sprintHeld_; }
    bool restartPressed() const { return restartPressed_; }
    bool windowActive() const { return windowActive_; }
    float mouseDx() const { return mouseDx_; }
    float mouseDy() const { return mouseDy_; }
    float moveX() const { return moveX_; }
    float moveZ() const { return moveZ_; }
    float turn() const { return turn_; }

private:
    int textHandle_=-1,textState_=0;
    std::array<wchar_t,Config::Editor::NAME_LENGTH*2+1> textValue_{};
    bool prevEditor_[static_cast<int>(EditorAction::Count)]{},editorPressed_[static_cast<int>(EditorAction::Count)]{};
    bool rightHeld_=false;
    bool middleHeld_=false,leftDoublePressed_=false;
    bool editorPointerEvents_=false,pointerEventHeld_=false,pointerReleasePending_=false;
    float wheel_=0,editorMoveY_=0;
    std::chrono::steady_clock::time_point previousClick_{};
    int previousClickX_=0,previousClickY_=0;
    bool windowCloseRequested_=false;
    float editorMoveX_=0,editorMoveZ_=0;
    bool prevCloudShader_=false,cloudShaderPressed_=false;
    bool prevCharacterStyle_=false,characterStylePressed_=false;
    bool prevUi_[6]{},uiPressed_[6]{};
    bool prevDeveloper_=false,prevDeveloperStep_=false;
    bool prevFullscreen_=false,fullscreenPressed_=false;
    bool developerPressed_=false,developerStepPressed_=false,leftPressed_=false,leftHeld_=false;
    int pointerX_=0,pointerY_=0;
    bool prevSpace_ = false;
    bool prevLeft_ = false;
    bool prevEsc_ = false;
    bool prevRestart_ = false;
    bool actionPressed_ = false;
    bool spacePressed_ = false;
    bool quitPressed_ = false;
    bool controlHeld_ = false;
    bool sprintHeld_ = false;
    bool restartPressed_ = false;
    bool windowActive_ = true;
    bool mouseCentered_ = false;
    bool cursorHidden_ = false;
    float mouseDx_ = 0.0f;
    float mouseDy_ = 0.0f;
    float moveX_ = 0.0f;
    float moveZ_ = 0.0f;
    float turn_ = 0.0f;
};
