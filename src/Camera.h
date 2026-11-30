#pragma once

#include "Player.h"
#include "Config.h"

// Camera góc nhìn thứ ba: bám vị trí nhân vật, quay riêng theo chuột.
class Camera
{
public:
    void reset(const Vec3& playerPos);
    void orbit(float mouseDx, float mouseDy);
    void update(float dt, const Vec3& playerPos);
    Vec3 worldDirection(float right, float forward) const;
    void setEditorView(bool enabled);
    void frameEditor(const Vec3& center,float radius);
    void setView(const Vec3& position,const Vec3& target);
    void zoomEditor(float steps);
    Vec3 editorPan(float dx,float dy) const;
    float editorDistance() const { return distance_; }
    void configureGameplay(Vec3 factors,float followFactor,float seaLevel);

    const Vec3& position() const { return pos_; }
    const Vec3& target() const { return target_; }

private:
    void layout();

    Vec3 focus_{};
    Vec3 pos_{};
    Vec3 target_{};
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    bool editorView_=false;
    float distance_=Config::CAMERA_DISTANCE;
    Vec3 gameplayFactors_{1,1,1};
    float followFactor_=1,seaLevel_=Config::SEA_Y;
};
