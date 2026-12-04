#include "Input.h"

#include "DxLib.h"
#include "Config.h"
#include <algorithm>
#include <cwchar>

bool Input::beginTextInput(const wchar_t* initial)
{
    endTextInput();if(!initial || std::wcslen(initial)>=textValue_.size() || ClearInputCharBuf()==-1)return false;
    textHandle_=MakeKeyInput(textValue_.size()-1,TRUE,FALSE,FALSE,FALSE,FALSE);if(textHandle_<0)return false;
    const int length=static_cast<int>(std::wcslen(initial));
    if(SetKeyInputString(initial,textHandle_)==-1 || SetActiveKeyInput(textHandle_)==-1 || SetKeyInputCursorPosition(length,textHandle_)==-1 || SetKeyInputSelectArea(0,length,textHandle_)==-1){endTextInput();return false;}
    wcscpy_s(textValue_.data(),textValue_.size(),initial);textState_=0;return true;
}

void Input::endTextInput()
{
    if(textHandle_<0)return;
    if(GetActiveKeyInput()==textHandle_ && SetActiveKeyInput(-1)==-1)textState_=-1;
    if(DeleteKeyInput(textHandle_)==-1)textState_=-1;
    textHandle_=-1;
}

bool Input::refreshTextInput()
{
    if(textHandle_<0)return false;
    textState_=CheckKeyInput(textHandle_);
    if(textState_<0 || GetKeyInputString(textValue_.data(),textHandle_)==-1){textState_=-1;return false;}
    return true;
}

bool Input::restartTextInput()
{
    if(textHandle_<0 || ReStartKeyInput(textHandle_)==-1 || SetActiveKeyInput(textHandle_)==-1)return false;
    textState_=0;return true;
}

bool Input::textComposing() const
{
    const auto* ime=GetIMEInputData();return textActive() && ime && ime->InputString && ime->InputString[0];
}

void Input::releaseMouse()
{
    mouseCentered_ = false;
    mouseDx_ = 0.0f;
    mouseDy_ = 0.0f;
    if (cursorHidden_ && SetMouseDispFlag(TRUE) != -1)
    {
        cursorHidden_ = false;
    }
}

void Input::suppressGameplay()
{
    actionPressed_=false;spacePressed_=false;sprintHeld_=false;restartPressed_=false;
    moveX_=0;moveZ_=0;turn_=0;mouseDx_=0;mouseDy_=0;
}

void Input::update(bool captureMouse,bool captureOnRight)
{
    const bool active = GetWindowActiveFlag() == TRUE;
    const bool focusRegained = active && !windowActive_;
    windowActive_ = active;

    actionPressed_ = false;
    spacePressed_ = false;
    quitPressed_ = false;
    controlHeld_ = false;
    sprintHeld_ = false;
    restartPressed_ = false;
    moveX_ = 0.0f;
    moveZ_ = 0.0f;
    turn_ = 0.0f;
    mouseDx_ = 0.0f;
    mouseDy_ = 0.0f;
    developerPressed_=false;developerStepPressed_=false;leftPressed_=false;leftHeld_=false;
    fullscreenPressed_=false;
    cloudShaderPressed_=false;
    characterStylePressed_=false;
    rightHeld_=false;middleHeld_=false;leftDoublePressed_=false;editorMoveY_=0;
    // Luôn xả bộ đếm, tránh cuộn từ cửa sổ khác dồn lại khi lấy lại focus.
    const float rotation=GetMouseWheelRotVolF(TRUE);
    wheel_=active && !focusRegained?rotation:0.0f;
    windowCloseRequested_=GetWindowUserCloseFlag(TRUE)==TRUE;
    editorMoveX_=0;editorMoveZ_=0;
    for(auto& pressed:editorPressed_) pressed=false;
    for(auto& pressed:uiPressed_) pressed=false;
    if(editorPointerEvents_ && (!active || focusRegained))
    {
        pointerEventHeld_=false;pointerReleasePending_=false;previousClick_={};
        int button=0,x=0,y=0,type=0;
        for(int i=0;i<Config::Studio::POINTER_EVENT_BUDGET && GetMouseInputLog2(&button,&x,&y,&type,TRUE)==0;++i) {}
    }
    if (!active)
    {
        releaseMouse();
        return;
    }

    const bool space = CheckHitKey(KEY_INPUT_SPACE) == 1;
    const bool esc = CheckHitKey(KEY_INPUT_ESCAPE) == 1;
    const bool restart = CheckHitKey(KEY_INPUT_R) == 1;
    const bool developer=CheckHitKey(KEY_INPUT_F1)==1, developerStep=CheckHitKey(KEY_INPUT_F6)==1;
    developerPressed_=!focusRegained && developer && !prevDeveloper_;
    developerStepPressed_=!focusRegained && developerStep && !prevDeveloperStep_;
    prevDeveloper_=developer;prevDeveloperStep_=developerStep;
    const bool fullscreen=CheckHitKey(KEY_INPUT_F11)==1;
    fullscreenPressed_=!focusRegained && fullscreen && !prevFullscreen_;
    prevFullscreen_=fullscreen;
    const bool cloudShader=CheckHitKey(KEY_INPUT_F2)==1;
    cloudShaderPressed_=!focusRegained && cloudShader && !prevCloudShader_;
    prevCloudShader_=cloudShader;
    const bool characterStyle=CheckHitKey(KEY_INPUT_F3)==1;
    characterStylePressed_=!focusRegained && characterStyle && !prevCharacterStyle_;
    prevCharacterStyle_=characterStyle;
    const int uiKeys[]={KEY_INPUT_UP,KEY_INPUT_DOWN,KEY_INPUT_LEFT,KEY_INPUT_RIGHT,KEY_INPUT_RETURN,KEY_INPUT_TAB};
    for(int i=0;i<6;++i)
    {
        const bool held=CheckHitKey(uiKeys[i])==1;
        uiPressed_[i]=!focusRegained && held && !prevUi_[i];prevUi_[i]=held;
    }
    const int buttons = GetMouseInput();
    const bool control=CheckHitKey(KEY_INPUT_LCONTROL)==1 || CheckHitKey(KEY_INPUT_RCONTROL)==1;
    controlHeld_=control;
    const bool editorKeys[]={CheckHitKey(KEY_INPUT_F4)==1,CheckHitKey(KEY_INPUT_F5)==1,
        CheckHitKey(KEY_INPUT_F7)==1,control&&CheckHitKey(KEY_INPUT_Z)==1,
        control&&CheckHitKey(KEY_INPUT_Y)==1,CheckHitKey(KEY_INPUT_DELETE)==1,CheckHitKey(KEY_INPUT_F)==1&&!control,
        CheckHitKey(KEY_INPUT_F8)==1,control&&CheckHitKey(KEY_INPUT_S)==1,control&&CheckHitKey(KEY_INPUT_O)==1,
        control&&CheckHitKey(KEY_INPUT_N)==1,control&&CheckHitKey(KEY_INPUT_I)==1,control&&CheckHitKey(KEY_INPUT_D)==1,
        CheckHitKey(KEY_INPUT_PGUP)==1,CheckHitKey(KEY_INPUT_PGDN)==1,CheckHitKey(KEY_INPUT_F2)==1,control&&CheckHitKey(KEY_INPUT_F)==1,
        control&&CheckHitKey(KEY_INPUT_C)==1,control&&CheckHitKey(KEY_INPUT_V)==1,control&&CheckHitKey(KEY_INPUT_X)==1,
        !control&&restart,!control&&CheckHitKey(KEY_INPUT_H)==1,!control&&CheckHitKey(KEY_INPUT_V)==1};
    static_assert(sizeof(editorKeys)/sizeof(*editorKeys)==static_cast<int>(EditorAction::Count));
    for(int i=0;i<static_cast<int>(EditorAction::Count);++i)
    {
        editorPressed_[i]=!focusRegained && editorKeys[i] && !prevEditor_[i];
        prevEditor_[i]=editorKeys[i];
    }
    bool left = buttons!=-1 && (buttons & MOUSE_INPUT_LEFT) != 0;
    int mx = 0;
    int my = 0;
    bool hasMousePosition = GetMousePoint(&mx, &my) == 0;
    bool queuedPress=false;
    const bool replayRelease=editorPointerEvents_ && pointerReleasePending_;
    if(editorPointerEvents_)
    {
        if(replayRelease)
        {
            // Cho lần nhả một khung riêng trước khi nhận lần nhấn tiếp theo.
            pointerReleasePending_=false;pointerEventHeld_=false;left=false;
        }
        else
        {
            int button=0,clickX=0,clickY=0,type=0;bool found=false;
            for(int event=0;event<Config::Studio::POINTER_EVENT_BUDGET;++event)
            {
                // -1 ở đây là hết sự kiện, không phải lỗi thiết bị.
                if(GetMouseInputLog2(&button,&clickX,&clickY,&type,TRUE)!=0)break;
                if(button&MOUSE_INPUT_LEFT) {found=true;break;}
            }
            if(found)
            {
                mx=clickX;my=clickY;hasMousePosition=true;
                if(type==MOUSE_INPUT_LOG_DOWN) {pointerEventHeld_=true;queuedPress=true;left=true;}
                else {left=pointerEventHeld_;pointerReleasePending_=true;}
            }
            else {pointerEventHeld_=pointerEventHeld_ && left;left=pointerEventHeld_;}
        }
    }
    int drawWidth=0,drawHeight=0;
    if(GetDrawScreenSize(&drawWidth,&drawHeight)==-1 || drawWidth<=0 || drawHeight<=0) {releaseMouse();return;}
    const float scale=std::min(static_cast<float>(drawWidth)/Config::WINDOW_W,static_cast<float>(drawHeight)/Config::WINDOW_H);
    const float offsetX=(drawWidth-Config::WINDOW_W*scale)*.5f,offsetY=(drawHeight-Config::WINDOW_H*scale)*.5f;
    const bool inClient = hasMousePosition && mx >= 0 && mx < drawWidth &&
        my >= 0 && my < drawHeight;
    rightHeld_=(inClient || (captureOnRight && mouseCentered_)) && buttons!=-1 && (buttons&MOUSE_INPUT_RIGHT)!=0;
    middleHeld_=inClient && buttons!=-1 && (buttons&MOUSE_INPUT_MIDDLE)!=0;
    // Khung nhả dùng lại vị trí sự kiện để cú rê chuột tiếp theo không đổi nơi thả.
    if(!replayRelease)
    {
        pointerX_=static_cast<int>((mx-offsetX)/scale);
        pointerY_=static_cast<int>((my-offsetY)/scale);
    }
    leftHeld_=left&&inClient;
    leftPressed_=!focusRegained&&leftHeld_&&(queuedPress||!prevLeft_);
    if(leftPressed_)
    {
        const auto now=std::chrono::steady_clock::now();
        leftDoublePressed_=std::chrono::duration<float>(now-previousClick_).count()<=Config::Studio::DOUBLE_CLICK_SECONDS &&
            std::abs(pointerX_-previousClickX_)<=Config::Studio::DOUBLE_CLICK_PIXELS &&
            std::abs(pointerY_-previousClickY_)<=Config::Studio::DOUBLE_CLICK_PIXELS;
        previousClick_=leftDoublePressed_?std::chrono::steady_clock::time_point{}:now;
        previousClickX_=pointerX_;previousClickY_=pointerY_;
    }
    spacePressed_ = !focusRegained && space && !prevSpace_;
    actionPressed_ = spacePressed_ || leftPressed_;
    quitPressed_ = !focusRegained && esc && !prevEsc_;
    restartPressed_ = !focusRegained && restart && !prevRestart_;
    prevSpace_ = space;
    prevLeft_ = left;
    prevEsc_ = esc;
    prevRestart_ = restart;

    auto held = [](int key, int arrow) {
        return CheckHitKey(key) == 1 || CheckHitKey(arrow) == 1;
    };
    editorMoveX_=static_cast<float>(CheckHitKey(KEY_INPUT_D)==1)-static_cast<float>(CheckHitKey(KEY_INPUT_A)==1);
    editorMoveZ_=static_cast<float>(CheckHitKey(KEY_INPUT_W)==1)-static_cast<float>(CheckHitKey(KEY_INPUT_S)==1);
    editorMoveY_=static_cast<float>(CheckHitKey(KEY_INPUT_E)==1)-static_cast<float>(CheckHitKey(KEY_INPUT_Q)==1);
    if(control) {editorMoveX_=0;editorMoveY_=0;editorMoveZ_=0;}
    moveX_ = static_cast<float>(held(KEY_INPUT_D, KEY_INPUT_RIGHT)) -
        static_cast<float>(held(KEY_INPUT_A, KEY_INPUT_LEFT));
    moveZ_ = static_cast<float>(held(KEY_INPUT_W, KEY_INPUT_UP)) -
        static_cast<float>(held(KEY_INPUT_S, KEY_INPUT_DOWN));
    sprintHeld_ = CheckHitKey(KEY_INPUT_LSHIFT) == 1 || CheckHitKey(KEY_INPUT_RSHIFT) == 1;
    turn_ = static_cast<float>(CheckHitKey(KEY_INPUT_E) == 1) -
        static_cast<float>(CheckHitKey(KEY_INPUT_Q) == 1);

    if (!(captureMouse || (captureOnRight && rightHeld_)) || control || !hasMousePosition)
    {
        releaseMouse();
        return;
    }

    // Mỗi khung trả chuột về tâm để người chơi quay tròn mà không vướng biên màn hình.
    // Bỏ mẫu đầu sau khi lấy lại focus để camera không giật theo vị trí con trỏ cũ.
    const int centerX = drawWidth / 2;
    const int centerY = drawHeight / 2;
    if ((mx != centerX || my != centerY) && SetMousePoint(centerX, centerY) == -1)
    {
        releaseMouse();
        return;
    }
    if (mouseCentered_ && !focusRegained)
    {
        const float mouseScale=captureOnRight?1.f:scale;
        mouseDx_ = static_cast<float>(mx - centerX)/mouseScale;
        mouseDy_ = static_cast<float>(my - centerY)/mouseScale;
    }
    mouseCentered_ = true;
    if (!cursorHidden_ && SetMouseDispFlag(FALSE) != -1)
    {
        cursorHidden_ = true;
    }
}
