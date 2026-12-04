#pragma once

#include "Player.h"
#include "Config.h"
#include <cstdint>

class ScenePhysics;

// Camera góc nhìn thứ ba: bám vị trí nhân vật, quay riêng theo chuột.
class Camera
{
public:
    struct FollowSettings
    {
        bool enabled=false;
        float distance=Config::Studio::FOLLOW_DISTANCE,height=Config::Studio::FOLLOW_HEIGHT,rate=Config::Studio::FOLLOW_RATE;
        bool operator==(const FollowSettings& other) const
        {
            return enabled==other.enabled && distance==other.distance && height==other.height && rate==other.rate;
        }
        bool valid() const;
    };
    struct FollowTarget
    {
        Vec3 origin;
        std::uint64_t cameraId,targetId;
        int cameraIndex,targetIndex;
        float yaw,pitch;
    };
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
    void orbitThirdPerson(float mouseDx,float mouseDy);
    void followThirdPerson(const FollowSettings& settings,const FollowTarget& target,
        const ScenePhysics& physics,double time,float dt,bool snap=false);
    bool thirdPerson() const {return thirdPerson_;}
    bool followsThirdPerson(std::uint64_t id) const {return thirdPerson_ && targetId_==id;}
    void clearThirdPerson() {thirdPerson_=false;}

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
    bool thirdPerson_=false;
    std::uint64_t cameraId_=0,targetId_=0;
    Vec3 lastFollowTarget_{};
    float armLength_=0;
};
