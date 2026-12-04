#pragma once

#include "Config.h"

class CloudField;
class ScenePhysics;
struct Cloud;

// Vector 3 chiều tối giản để logic không cần kiểu VECTOR của DxLib.
struct Vec3
{
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

// Điểm phù thủy sẽ đáp xuống nếu giữ chuột đứng yên; Render vẽ dấu tại đây.
struct LandingMarker
{
    bool visible = false;
    Vec3 pos{};
    float slopeX = 0.0f;
    float slopeZ = 0.0f;
    int cloudId = -1;
};

// Phù thủy: nhảy, bay, rơi và đáp lên mây. Không gọi DxLib.
class Player
{
public:
    enum class Motion { Idle, Fly, Jump, Fall, Land, Bounce, Count };
    // Đặt phù thủy đứng yên trên mặt mây có độ cao top.
    void reset(float top);
    void placeAt(const Vec3& position,int cloudId);
    void placeForDeveloper(const Vec3& position, int cloudId);

    // Giữ hướng đã chọn trên mây khi lấy đà.
    void jump(const Vec3& direction, bool sprint = false);

    // collide = false khi đã thua, để phù thủy rơi xuyên qua mây như bản gốc.
    void update(float dt, const Vec3& direction, const CloudField& clouds, bool collide, int& score, float turn = 0.0f, bool sprint = false,const ScenePhysics* physics=nullptr);

    bool isBelowSea() const;

    // Mô phỏng đường bay với hướng điều khiển giữ nguyên, cùng luật như update().
    // Trả về true và điểm trên mặt mây đầu tiên sẽ đáp; false nếu sẽ rơi biển.
    bool predictLanding(const Vec3& direction, const CloudField& clouds, LandingMarker& marker,const ScenePhysics* physics=nullptr) const;
    void releaseSceneSupport();
    void configureGameplay(Vec3 factors,float doubleJumpFactor,float seaLevel);
    float seaLevel() const { return seaLevel_; }

    // Sau khi thua: chạm mặt biển thì dừng hẳn, để camera không bám theo xuống dưới biển.
    void stopAtSea(float surfaceY);
    void capturePreviousState();
    void snapInterpolation();
    Player interpolated(float alpha) const;

    const Vec3& position() const { return pos_; }
    float rotX() const { return rotX_; }
    float rotZ() const { return rotZ_; }
    float yaw() const { return yaw_; }
    float runTime() const { return runTime_; }
    float jumpCharge() const;
    bool canDoubleJump() const;
    bool grounded() const { return grounded_; }
    int supportingCloud() const { return supportId_; }
    int courseCloud() const { return courseId_; }
    bool springFlight() const { return springFlight_; }
    bool followsPlatform() const { return grounded_ || bounces_>0 || ferryHop_; }
    Motion motion() const { return motion_; }
    float motionTime() const { return motionTime_; }

private:
    void walk(float dt, const Vec3& direction, float turn, const CloudField& clouds,const ScenePhysics* physics);
    void land(const CloudField& clouds, const Cloud& c, const Vec3& point, float impact, int& score);
    void landSurface(int id,const Vec3& point,float impact,int& score);
    void setMotion(Motion motion);
    void updateMotion(float dt);
    float takeoffSpeed() const;

    Vec3 pos_{};
    Vec3 gameplayFactors_{1,1,1};
    float doubleJumpFactor_=1,seaLevel_=Config::SEA_Y;
    Vec3 vel_{};
    float rotX_ = 0.0f;
    float rotZ_ = 0.0f;
    float yaw_ = 0.0f;
    float launchYaw_ = 0.0f;
    float runTime_ = 0.0f;
    float runupDistance_ = 0.0f;
    float launchSpeed_ = 0.0f;
    float groundSpeed_ = 0.0f;
    float jumpBuffer_ = 0.0f;
    Vec3 bufferedDirection_{};
    int bounces_ = 0;
    int jumpsUsed_ = 0;
    bool sprintHeld_ = false;
    int supportId_ = 0, courseId_ = 0;
    bool springFlight_ = false, ferryHop_ = false;
    bool grounded_ = true;
    bool atSea_ = false;
    Motion motion_ = Motion::Idle;
    float motionTime_ = 0.0f;
    Vec3 prevPos_{};
    float prevRotX_ = 0.0f;
    float prevRotZ_ = 0.0f;
    float prevYaw_ = 0.0f;
    float prevRunTime_ = 0.0f;
    float prevMotionTime_ = 0.0f;
    Motion prevMotion_ = Motion::Idle;
};
