#pragma once
#include "Player.h"
#include <array>

class CloudField;

// Dữ liệu môi trường không sửa vật lý, tiến độ hoặc vị trí bệ.
class EnvironmentRegion
{
public:
    struct State
    {
        bool valid=false;
        Vec3 minimum{},maximum{},observer{};
        std::array<Vec3,Config::Ocean::ANCHORS> anchors{};
        float amount=0,darkness=0;
    };
    struct Fish {Vec3 position{};float yaw=0,pitch=0,roll=0;int species=0,phase=0;};
    struct Bubble {Vec3 position{};float radius=0,alpha=0;};
    void resetJourney(int cloudId);
    void advanceJourney(float dt,const Player& player,const CloudField& clouds);
    float journeyAmount() const { return journeyBlend_*journeyBlend_*(3-2*journeyBlend_); }
    static State sample(const CloudField& clouds,Vec3 observer,float seaLevel,float visibility=-1.0f);
    static float weight(const State& state,Vec3 point);
    static Fish fish(const State& state,int index,double time);
    static Vec3 dust(const State& state,int index,double time);
    static Bubble bubble(const State& state,int index,double time);
    static Vec3 moonDirection(float hour);
private:
    float journeyBlend_=0;
};
