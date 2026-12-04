#include "Player.h"

#include <algorithm>
#include <cmath>

#include "Cloud.h"
#include "Config.h"
#include "ScenePhysics.h"
void Player::configureGameplay(Vec3 factors,float doubleJumpFactor,float seaLevel)
{
    auto safe=[](float value) {return std::isfinite(value)?std::clamp(value,Config::Editor::MIN_GAME_FACTOR,Config::Editor::MAX_GAME_FACTOR):1.0f;};
    gameplayFactors_={safe(factors.x),safe(factors.y),safe(factors.z)};
    doubleJumpFactor_=safe(doubleJumpFactor);
    seaLevel_=std::isfinite(seaLevel)?seaLevel:Config::SEA_Y;
}

void Player::placeForDeveloper(const Vec3& position,int cloudId)
{
    placeAt(position,cloudId);
}

void Player::placeAt(const Vec3& position,int cloudId)
{
    const int previousCourse=courseId_;
    reset(position.y);pos_=position;supportId_=cloudId;
    courseId_=cloudId>=0 && cloudId<Config::STAIR_COUNT?cloudId:previousCourse;
    grounded_=cloudId>=0;
    snapInterpolation();
}

namespace
{
    bool solidSupport(const CloudField& clouds,const ScenePhysics* physics,int id,double time)
    {
        return id<-1?physics && physics->enabled(id):clouds.solidAt(id,time);
    }
    Vec3 supportDisplacement(const CloudField& clouds,const ScenePhysics* physics,int id,double from,double to)
    {
        return id<-1 && physics?physics->displacement(id,from,to):clouds.displacement(id,from,to);
    }
    void translate(Vec3& pos, const Vec3& shift)
    {
        pos.x += shift.x;
        pos.y += shift.y;
        pos.z += shift.z;
    }

    Vec3 takeoffVelocity(float yaw, float speed,float jumpFactor)
    {
        return {speed * std::sin(yaw), Config::JUMP_VY*jumpFactor, speed * std::cos(yaw)};
    }

    void stepFlight(float dt, const Vec3& direction, int bounces, float launchSpeed, Vec3& pos, Vec3& vel,float gravityFactor,bool spring,float heading)
    {
        vel.y -= Config::GRAVITY*gravityFactor * dt;
        const float length = std::hypot(direction.x, direction.z);
        if(spring)
        {
            const float k=std::min(1.f,Config::AIR_STEER_RATE*dt);
            const float scale=Config::Course::SPRING_STEER/std::max(1.f,length);
            vel.x+=(launchSpeed*(std::sin(heading)+direction.x*scale)-vel.x)*k;
            vel.z+=(launchSpeed*(std::cos(heading)+direction.z*scale)-vel.z)*k;
        }
        else if (bounces == 0 && length > 0.0f)
        {
            // Phím chỉ chỉnh hướng trên không. Tốc độ ngang bị giới hạn bởi tốc độ bật nhảy.
            const float speed = launchSpeed / length;
            const float k = std::min(1.0f, Config::AIR_STEER_RATE * dt);
            vel.x += (direction.x * speed - vel.x) * k;
            vel.z += (direction.z * speed - vel.z) * k;
        }
        pos.x += vel.x * dt;
        pos.y += vel.y * dt;
        pos.z += vel.z * dt;
    }
}

void Player::reset(float top)
{
    pos_ = {0.0f, top, 0.0f};
    vel_ = {};
    rotX_ = 0.0f;
    rotZ_ = 0.0f;
    yaw_ = 0.0f;
    launchYaw_ = 0.0f;
    launchSpeed_ = 0.0f;
    runupDistance_ = 0.0f;
    runTime_ = 0.0f;
    groundSpeed_ = 0.0f;
    jumpBuffer_ = 0.0f;
    bufferedDirection_ = {};
    bounces_ = 0;
    jumpsUsed_ = 0;
    sprintHeld_ = false;
    supportId_ = 0;courseId_=0;springFlight_=false;ferryHop_=false;
    grounded_ = true;
    atSea_ = false;
    setMotion(Motion::Idle);
    snapInterpolation();
}

void Player::capturePreviousState()
{
    prevPos_ = pos_;
    prevRotX_ = rotX_;
    prevRotZ_ = rotZ_;
    prevYaw_ = yaw_;
    prevRunTime_ = runTime_;
    prevMotionTime_ = motionTime_;
    prevMotion_ = motion_;
}

void Player::snapInterpolation()
{
    capturePreviousState();
}

Player Player::interpolated(float alpha) const
{
    const float t = std::clamp(alpha, 0.0f, 1.0f);
    Player out = *this;
    out.pos_ = {
        prevPos_.x + (pos_.x - prevPos_.x) * t,
        prevPos_.y + (pos_.y - prevPos_.y) * t,
        prevPos_.z + (pos_.z - prevPos_.z) * t
    };
    out.rotX_ = prevRotX_ + (rotX_ - prevRotX_) * t;
    out.rotZ_ = prevRotZ_ + (rotZ_ - prevRotZ_) * t;
    out.yaw_ = std::remainder(prevYaw_ + std::remainder(yaw_ - prevYaw_, Config::FULL_TURN) * t, Config::FULL_TURN);
    if (prevRunTime_ > 0.0f && runTime_ > 0.0f)
    {
        out.runTime_ = prevRunTime_ + (runTime_ - prevRunTime_) * t;
    }
    if (motion_ == prevMotion_ && motionTime_ >= prevMotionTime_)
    {
        out.motionTime_ = prevMotionTime_ + (motionTime_ - prevMotionTime_) * t;
    }
    return out;
}

void Player::walk(float dt, const Vec3& direction, float turn, const CloudField& clouds,const ScenePhysics* physics)
{
    if (!grounded_ || motion_ == Motion::Jump)
    {
        return;
    }

    const float length = std::hypot(direction.x, direction.z);
    if (length == 0.0f)
    {
        runTime_ = 0.0f;
        groundSpeed_ = 0.0f;
        yaw_ = std::remainder(yaw_ + turn * Config::GROUND_TURN_SPEED * dt, Config::FULL_TURN);
        return;
    }

    yaw_ = std::atan2(direction.x, direction.z);
    const float maxSpeed = (sprintHeld_ ? Config::SPRINT_MOVE_SPEED : Config::GROUND_MOVE_SPEED)*gameplayFactors_.x;
    groundSpeed_ = std::min(maxSpeed, groundSpeed_ + Config::GROUND_ACCELERATION*gameplayFactors_.x * dt);
    const float distance = groundSpeed_ * dt;
    float fraction = 1.0f;
    // Chia nhỏ bước ở sườn dốc để đi tiếp được, không nhảy cóc độ cao hoặc kẹt tại chỗ.
    for (int attempt=0;attempt<Config::GROUND_FOOTING_SUBSTEPS;++attempt)
    {
        const float step = distance * fraction / length;
        const float x = pos_.x + direction.x * step, z = pos_.z + direction.z * step;
        float y=0;
        const bool supported=supportId_<-1 && physics?physics->supportHeight(supportId_,x,z,clouds.time(),y):clouds.supportAt(supportId_,x,z,y);
        if (supported && std::abs(y-pos_.y)<=Config::GROUND_STEP_HEIGHT)
        {
            const Vec3 target{x,y,z};
            pos_=physics?physics->move(pos_,target,clouds.time(),clouds.time()).position:target;
            runTime_+=distance*fraction/Config::GROUND_MOVE_SPEED;
            runupDistance_=std::min(Config::JUMP_RUNUP_DISTANCE,runupDistance_+distance*fraction);
            return;
        }
        fraction*=.5f;
    }
    runTime_=0.0f;
}

float Player::takeoffSpeed() const
{
    // Giữ đà khi dừng ở mép để chỉnh góc camera trước khi nhảy.
    const float ratio = runupDistance_ / Config::JUMP_RUNUP_DISTANCE;
    const float maxSpeed = sprintHeld_ ? Config::JUMP_SPRINT_SPEED : Config::JUMP_RUN_SPEED;
    return Config::JUMP_STAND_SPEED + (maxSpeed - Config::JUMP_STAND_SPEED) * ratio;
}

float Player::jumpCharge() const
{
    return runupDistance_ / Config::JUMP_RUNUP_DISTANCE;
}

bool Player::canDoubleJump() const
{
    return !grounded_ && jumpsUsed_ < Config::MAX_PLAYER_JUMPS && !atSea_;
}

void Player::jump(const Vec3& direction, bool sprint)
{
    sprintHeld_ = sprint;
    if (atSea_ || (grounded_ && motion_ == Motion::Jump))
    {
        return;
    }
    if (!grounded_)
    {
        if (jumpsUsed_ < Config::MAX_PLAYER_JUMPS)
        {
            ++jumpsUsed_;springFlight_=false;ferryHop_=false;
            bounces_ = 0;
            vel_.y = Config::DOUBLE_JUMP_VY*doubleJumpFactor_;
            launchSpeed_ = std::max(launchSpeed_, Config::JUMP_STAND_SPEED);
            const float length = std::hypot(direction.x, direction.z);
            if (length > 0.0f)
            {
                yaw_ = std::atan2(direction.x, direction.z);
                vel_.x = direction.x * launchSpeed_ / length;
                vel_.z = direction.z * launchSpeed_ / length;
            }
            jumpBuffer_ = 0.0f;
            setMotion(Motion::Fly);
            return;
        }
        // Nhớ một lần bấm sát lúc đáp. Giữ phím không tạo thêm yêu cầu nhảy.
        jumpBuffer_ = Config::JUMP_BUFFER_TIME;
        bufferedDirection_ = direction;
        return;
    }
    jumpBuffer_ = 0.0f;
    if (direction.x != 0.0f || direction.z != 0.0f)
    {
        yaw_ = std::atan2(direction.x, direction.z);
    }
    ferryHop_=Config::Course::isFerry(supportId_) && direction.x==0 && direction.z==0;
    launchYaw_ = yaw_;
    jumpsUsed_ = 1;
    launchSpeed_ = takeoffSpeed();
    runTime_ = 0.0f;
    groundSpeed_ = 0.0f;
    bounces_ = 0;
    setMotion(Motion::Jump);
}

void Player::land(const CloudField& clouds, const Cloud& c, const Vec3& point, float impact, int& score)
{
    landSurface(c.id,point,impact,score);
    if(!Config::Course::spring(c.id+1))return;
    const float gravity=Config::GRAVITY*gameplayFactors_.z, vy=Config::Course::SPRING_RISE_SPEED*gameplayFactors_.y;
    // Dùng cùng bước tích phân với update; nâng cung nhảy không làm tăng tầm phóng.
    const float effectiveVy=vy-gravity*static_cast<float>(Config::PHYSICS_DT)*.5f;
    float flight=2*effectiveVy/gravity;
    Vec3 next{};
    for(int aim=0;aim<Config::Course::SPRING_AIM_ITERATIONS;++aim)
    {
        const double landingTime=clouds.time()+flight;
        next=clouds.cloudPositionAt(c.id+1,landingTime);
        float top=next.y;
        clouds.supportAtTime(c.id+1,next.x,next.z,top,landingTime);
        flight=std::max(Config::Course::SPRING_MIN_FLIGHT,
            (effectiveVy+std::sqrt(std::max(0.f,effectiveVy*effectiveVy-2*gravity*(top-point.y))))/gravity);
    }
    next=clouds.cloudPositionAt(c.id+1,clouds.time()+flight);
    // Mỗi mây tính vận tốc mới từ điểm chạm, không cộng dồn đà của mây hồng trước.
    vel_={(next.x-point.x)/flight,vy,(next.z-point.z)/flight};
    launchSpeed_=std::hypot(vel_.x,vel_.z);
    launchYaw_=yaw_=std::atan2(vel_.x,vel_.z);
    grounded_=false;
    springFlight_=true;
    jumpsUsed_=1;
    bounces_=0;
    jumpBuffer_=0;
    setMotion(Motion::Fly);
}

void Player::landSurface(int id,const Vec3& point,float impact,int& score)
{
    pos_ = point;
    if(id>=0 && id<Config::STAIR_COUNT){courseId_=id;score=std::max(score,id);}
    springFlight_=false;ferryHop_=false;
    supportId_ = id;
    if (impact > Config::BOUNCE_IMPACT_MIN && bounces_ < Config::MAX_BOUNCES)
    {
        // Giữ đúng X/Z của điểm chạm để rơi lại trên cùng mặt mây.
        vel_ = {0.0f, impact * Config::BOUNCE_FACTOR, 0.0f};
        ++bounces_;
        setMotion(Motion::Bounce);
    }
    else
    {
        grounded_ = true;
        jumpsUsed_ = 0;
        runupDistance_ = 0.0f;
        groundSpeed_ = 0.0f;
        vel_ = {};
        bounces_ = 0;
        setMotion(Motion::Land);
    }
}

void Player::setMotion(Motion motion)
{
    motion_ = motion;
    motionTime_ = 0.0f;
}

void Player::updateMotion(float dt)
{
    motionTime_ += dt;
    if ((motion_ == Motion::Jump && motionTime_ < Config::WITCH_JUMP_TIME) ||
        (motion_ == Motion::Bounce && motionTime_ < Config::WITCH_BOUNCE_TIME) ||
        (motion_ == Motion::Land && motionTime_ < Config::WITCH_LAND_TIME))
    {
        return;
    }
    const Motion next = grounded_ ? Motion::Idle : (vel_.y >= 0.0f ? Motion::Fly : Motion::Fall);
    if (motion_ != next)
    {
        setMotion(next);
    }
}

void Player::update(float dt, const Vec3& direction, const CloudField& clouds, bool collide, int& score, float turn, bool sprint,const ScenePhysics* physics)
{
    sprintHeld_ = sprint;
    if (atSea_)
    {
        return;
    }
    const double fromTime = clouds.previousTime();
    const double toTime = clouds.time();
    if(!solidSupport(clouds,physics,supportId_,toTime))
    {
        bounces_=0;
        if(grounded_)
        {
            launchSpeed_=takeoffSpeed();grounded_=false;vel_={};
            jumpsUsed_=std::max(jumpsUsed_,1);jumpBuffer_=0;setMotion(Motion::Fall);
        }
    }
    if (grounded_)
    {
        const Vec3 from=pos_;Vec3 carried=pos_;
        translate(carried,supportDisplacement(clouds,physics,supportId_,fromTime,toTime));
        if(physics)
        {
            const auto motion=physics->move(from,carried,fromTime,toTime);pos_=motion.position;
            if(motion.floor<-1)landSurface(motion.floor,pos_,0,score);
            else if(motion.hit && supportId_>=0)
            {
                float height=0;
                if(!clouds.supportAt(supportId_,pos_.x,pos_.z,height))
                {
                    supportId_=-1;grounded_=false;vel_={};setMotion(Motion::Fall);return;
                }
                pos_.y=height;
            }
        }
        else pos_=carried;
        if(supportId_<-1 && physics)
        {
            float height=0;
            if(!physics->supportHeight(supportId_,pos_.x,pos_.z,toTime,height) || std::abs(height-pos_.y)>Config::GROUND_STEP_HEIGHT)
            {
                releaseSceneSupport();return;
            }
            pos_.y=height;
        }
        if (jumpBuffer_ > 0.0f)
        {
            jump(bufferedDirection_, sprintHeld_);
        }
        walk(dt, direction, turn, clouds,physics);
        updateMotion(dt);
        if (motion_ == Motion::Jump && motionTime_ >= Config::JUMP_WINDUP)
        {
            grounded_ = false;
            vel_ = takeoffVelocity(launchYaw_, launchSpeed_,gameplayFactors_.y);
            if(ferryHop_ && dt>0){const Vec3 shift=clouds.displacement(supportId_,fromTime,toTime);vel_.x=shift.x/dt;vel_.z=shift.z/dt;}
        }
        rotX_ = 0.0f;
        rotZ_ = 0.0f;
        return;
    }

    updateMotion(dt);
    const Vec3 from = pos_;
    const float previousVy = vel_.y;
    stepFlight(dt, direction, bounces_, launchSpeed_, pos_, vel_,gameplayFactors_.z,springFlight_,launchYaw_);
    // Cú nảy đi theo bệ đang trôi, nên luôn quay lại cùng điểm trên bề mặt.
    const Vec3 carry = bounces_ > 0 ? supportDisplacement(clouds,physics,supportId_,fromTime,toTime) : Vec3{};
    translate(pos_, carry);
    if (bounces_ == 0 && (vel_.x != 0.0f || vel_.z != 0.0f))
    {
        yaw_ = std::atan2(vel_.x, vel_.z);
    }

    if (collide)
    {
        CloudContact contact;
        const Cloud* c=clouds.findLanding(from,pos_,fromTime,toTime,contact);
        ScenePhysics::Contact sceneContact;
        const bool sceneHit=physics && physics->sweep(from,pos_,fromTime,toTime,sceneContact);
        if(c && (!sceneHit || contact.fraction<=sceneContact.fraction))
        {
            const float impact = -previousVy + Config::GRAVITY*gameplayFactors_.z * dt * contact.fraction +
                (contact.platformShift.y - carry.y) / dt;
            land(clouds,*c, contact.pos, impact, score);
        }
        else if(sceneHit)
        {
            const auto motion=physics->move(from,pos_,fromTime,toTime);pos_=motion.position;
            if(motion.floor<-1 && previousVy<=0)
            {
                const float impact=std::max(0.0f,-previousVy+Config::GRAVITY*gameplayFactors_.z*dt);
                landSurface(motion.floor,pos_,impact,score);
            }
            else
            {
                const float inverseDt=dt>Config::ScenePhysics::EPSILON?1/dt:0;
                const float relative=(vel_.x-motion.shift.x*inverseDt)*motion.normal.x+(vel_.y-motion.shift.y*inverseDt)*motion.normal.y+(vel_.z-motion.shift.z*inverseDt)*motion.normal.z;
                if(relative<0) {vel_.x-=relative*motion.normal.x;vel_.y-=relative*motion.normal.y;vel_.z-=relative*motion.normal.z;}
                CloudContact clipped;
                if(const auto* cloud=clouds.findLanding(from,pos_,fromTime,toTime,clipped))land(clouds,*cloud,clipped.pos,std::max(0.0f,-previousVy),score);
            }
        }
    }

    jumpBuffer_ = std::max(0.0f, jumpBuffer_ - dt);

    rotX_ = grounded_ ? 0.0f : std::clamp(-vel_.y * Config::TILT_FACTOR, -Config::TILT_MAX, Config::TILT_MAX);
    const float bank = direction.x * std::cos(yaw_) - direction.z * std::sin(yaw_);
    rotZ_ = grounded_ || bounces_ > 0 ? 0.0f : std::clamp(-0.3f * bank, -Config::TILT_MAX, Config::TILT_MAX);
}

bool Player::isBelowSea() const
{
    return pos_.y <= seaLevel_;
}

bool Player::predictLanding(const Vec3& direction, const CloudField& clouds, LandingMarker& marker,const ScenePhysics* physics) const
{
    if (atSea_)
    {
        return false;
    }
    // Khi còn đứng, dự đoán theo hướng mặt hiện tại để người chơi căn trước khi nhảy.
    float heading = motion_ == Motion::Jump ? launchYaw_ : yaw_;
    if (grounded_ && motion_ != Motion::Jump && (direction.x != 0.0f || direction.z != 0.0f))
    {
        heading = std::atan2(direction.x, direction.z);
    }
    Vec3 pos = pos_;
    const float speed = grounded_ && motion_ != Motion::Jump ? takeoffSpeed() : launchSpeed_;
    Vec3 vel = grounded_ ? takeoffVelocity(heading, speed,gameplayFactors_.y) : vel_;
    const double now = clouds.time();
    double time = now;
    constexpr float dt = static_cast<float>(Config::PHYSICS_DT);
    if (grounded_)
    {
        float elapsed = motion_ == Motion::Jump ? motionTime_ : 0.0f;
        while (elapsed < Config::JUMP_WINDUP)
        {
            time += dt;
            elapsed += dt;
            if(!solidSupport(clouds,physics,supportId_,time)) return false;
        }
        translate(pos, supportDisplacement(clouds,physics,supportId_,now,time));
        if(Config::Course::isFerry(supportId_) && (motion_==Motion::Jump?ferryHop_:direction.x==0 && direction.z==0))
        {const Vec3 shift=clouds.displacement(supportId_,time-dt,time);vel.x=shift.x/dt;vel.z=shift.z/dt;}
    }

    for (int step = 0; step < Config::LANDING_PREDICT_MAX_STEPS; ++step)
    {
        const Vec3 from = pos;
        const double nextTime = time + dt;
        stepFlight(dt, direction, bounces_, speed, pos, vel,gameplayFactors_.z,springFlight_,launchYaw_);
        if (bounces_ > 0)
        {
            translate(pos, supportDisplacement(clouds,physics,supportId_,time,nextTime));
        }

        CloudContact contact;
        const Cloud* cloud=clouds.findLanding(from,pos,time,nextTime,contact);
        ScenePhysics::Contact sceneContact;
        const bool sceneHit=physics && physics->sweep(from,pos,time,nextTime,sceneContact);
        if(sceneHit && (!cloud || sceneContact.fraction<contact.fraction))
        {
            if(sceneContact.normal.y<Config::ScenePhysics::MIN_FLOOR_Y)return false;
            marker.pos=sceneContact.position;translate(marker.pos,physics->displacement(sceneContact.id,nextTime,now));
            marker.slopeX=-sceneContact.normal.x/sceneContact.normal.y;marker.slopeZ=-sceneContact.normal.z/sceneContact.normal.y;
            marker.cloudId=sceneContact.id;return true;
        }
        if (cloud)
        {
            // Dự đoán điểm chạm tương lai, nhưng vẽ trên mặt mây ở vị trí hiện tại.
            marker.pos = contact.pos;
            translate(marker.pos, clouds.displacement(cloud->id, nextTime, now));
            marker.slopeX = contact.slopeX;
            marker.slopeZ = contact.slopeZ;
            marker.cloudId = cloud->id;
            return true;
        }
        if (pos.y <= seaLevel_)
        {
            return false;
        }
        time = nextTime;
    }
    return false;
}

void Player::stopAtSea(float surfaceY)
{
    pos_.y = surfaceY;
    vel_ = {};
    atSea_ = true;
    jumpBuffer_ = 0.0f;
}

void Player::releaseSceneSupport()
{
    if(supportId_>=-1)return;
    supportId_=-1;grounded_=false;vel_={};bounces_=0;setMotion(Motion::Fall);
}
