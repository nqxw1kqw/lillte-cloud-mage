#include "Camera.h"

#include <algorithm>
#include <cmath>

#include "Config.h"

void Camera::configureGameplay(Vec3 factors,float followFactor,float seaLevel)
{
    auto safe=[](float value) {return std::isfinite(value)?std::clamp(value,Config::Editor::MIN_GAME_FACTOR,Config::Editor::MAX_GAME_FACTOR):1.0f;};
    gameplayFactors_={safe(factors.x),safe(factors.y),safe(factors.z)};followFactor_=safe(followFactor);
    seaLevel_=std::isfinite(seaLevel)?seaLevel:Config::SEA_Y;
    layout();
}

void Camera::reset(const Vec3& playerPos)
{
    focus_ = playerPos;
    editorView_=false;distance_=Config::CAMERA_DISTANCE;
    yaw_ = 0.0f;
    pitch_ = Config::CAMERA_START_PITCH;
    layout();
}

void Camera::orbit(float mouseDx, float mouseDy)
{
    yaw_ = std::remainder(yaw_ + mouseDx * Config::CAMERA_MOUSE_SENSITIVITY*(editorView_?1.0f:gameplayFactors_.z), Config::FULL_TURN);
    pitch_ = std::clamp(pitch_ + mouseDy * Config::CAMERA_MOUSE_SENSITIVITY*(editorView_?1.0f:gameplayFactors_.z),
                       editorView_?Config::Studio::MIN_PITCH:Config::CAMERA_MIN_PITCH,
                       editorView_?Config::Studio::MAX_PITCH:Config::CAMERA_MAX_PITCH);
}

void Camera::setEditorView(bool enabled)
{
    editorView_=enabled;distance_=Config::CAMERA_DISTANCE;layout();
}

void Camera::frameEditor(const Vec3& center,float radius)
{
    editorView_=true;focus_=center;
    distance_=std::clamp(radius*Config::Studio::FRAME_RADIUS,Config::Studio::MIN_DISTANCE,Config::Studio::MAX_DISTANCE);
    layout();
}

void Camera::setView(const Vec3& position,const Vec3& target)
{
    pos_=position;target_=target;focus_=target;
}

void Camera::zoomEditor(float steps)
{
    if(!editorView_ || !std::isfinite(steps))return;
    distance_=std::clamp(distance_*std::exp(-std::clamp(steps,-20.0f,20.0f)*Config::Studio::ZOOM_RATE),
        Config::Studio::MIN_DISTANCE,Config::Studio::MAX_DISTANCE);
    layout();
}

Vec3 Camera::editorPan(float dx,float dy) const
{
    const auto right=worldDirection(1,0),forward=worldDirection(0,1);
    const float scale=2*distance_*std::tan(Config::CAMERA_FOV_DEG*Config::FULL_TURN/720)/Config::WINDOW_H;
    const float s=std::sin(pitch_),c=std::cos(pitch_);
    return {(-right.x*dx+forward.x*s*dy)*scale,c*dy*scale,(-right.z*dx+forward.z*s*dy)*scale};
}

Vec3 Camera::worldDirection(float right, float forward) const
{
    const float s = std::sin(yaw_);
    const float c = std::cos(yaw_);
    return {right * c + forward * s, 0.0f, forward * c - right * s};
}

void Camera::layout()
{
    const Vec3 forward = worldDirection(0.0f, 1.0f);
    if(editorView_)
    {
        const float distance=distance_*std::cos(pitch_);
        pos_={focus_.x-forward.x*distance,focus_.y+distance_*std::sin(pitch_),focus_.z-forward.z*distance};
        target_=focus_;return;
    }
    // Khi ngước lên, giữ camera ngang vai thay vì chui xuống dưới bệ mây.
    const float orbitPitch = std::max(0.0f, pitch_);
    const float distance = Config::CAMERA_DISTANCE*gameplayFactors_.x * std::cos(orbitPitch);
    const float focusY = focus_.y + Config::CAMERA_LOOK_Y*gameplayFactors_.y;
    pos_ = {focus_.x - forward.x * distance,
            std::max(focusY + Config::CAMERA_DISTANCE*gameplayFactors_.x * std::sin(orbitPitch),
                     seaLevel_ + Config::CAMERA_MIN_ABOVE_SEA),
            focus_.z - forward.z * distance};
    const float lookY = focusY + std::tan(std::max(0.0f, -pitch_)) * (distance + Config::CAMERA_LOOK_AHEAD);
    target_ = {focus_.x + forward.x * Config::CAMERA_LOOK_AHEAD, lookY,
               focus_.z + forward.z * Config::CAMERA_LOOK_AHEAD};
}

void Camera::update(float dt, const Vec3& playerPos)
{
    // Chỉ làm mượt điểm bám để camera luôn xoay đúng quanh phù thủy.
    const float k = 1.0f - std::exp(-Config::CAMERA_FOLLOW_RATE*(editorView_?1.0f:followFactor_) * dt);
    const float verticalK = 1.0f - std::exp(-Config::CAMERA_VERTICAL_FOLLOW_RATE*(editorView_?1.0f:followFactor_) * dt);
    focus_.x += (playerPos.x - focus_.x) * k;
    focus_.y += (playerPos.y - focus_.y) * verticalK;
    focus_.z += (playerPos.z - focus_.z) * k;
    layout();
}
