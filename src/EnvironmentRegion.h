#pragma once
#include "Player.h"
#include <array>

class CloudField;

// Dữ liệu môi trường không sửa vật lý, tiến độ hoặc vị trí bệ.
class EnvironmentRegion
{
public:
    enum class Attack { Waiting, Mark, Roar, Strike, Return };
    struct Encounter
    {
        Attack phase=Attack::Waiting;
        int target=-1, direction=1;
        bool ocean=false, hit=false;
        float elapsed=0;
    };
    const Encounter& encounter() const { return encounter_; }
    float dreamAmount() const { return dreamBlend_*dreamBlend_*(3-2*dreamBlend_)*(1-journeyAmount()); }
    struct State
    {
        bool valid=false;
        Vec3 minimum{},maximum{},observer{};
        std::array<Vec3,Config::Ocean::ANCHORS> anchors{};
        float amount=0,darkness=0, dive=0;
        Vec3 bitePoint{};
        bool encounterAudio=false, growl=false;
    };
    struct Fish {Vec3 position{};float yaw=0,pitch=0,roll=0;int species=0,phase=0;};
    struct Bubble {Vec3 position{};float radius=0,alpha=0;};
    struct DreamSitePose {Vec3 center{},forward{};};
    void applyEncounter(State& state,const CloudField& clouds,double time) const;
    void resetJourney(int cloudId);
    void advanceJourney(float dt,const Player& player,const CloudField& clouds,Vec3 travel={});
    float journeyAmount() const { return journeyBlend_*journeyBlend_*(3-2*journeyBlend_); }
    static State sample(const CloudField& clouds,Vec3 observer,float seaLevel,float visibility=-1.0f);
    static float weight(const State& state,Vec3 point);
    static Fish fish(const State& state,int index,double time);
    static Vec3 dust(const State& state,int index,double time);
    static Bubble bubble(const State& state,int index,double time);
    static Vec3 moonDirection(float hour);
    static bool dreamSitePose(const Config::Dream::Site& site,const CloudField& clouds,DreamSitePose& pose);
private:
    void advanceEncounter(float dt,const Player& player,const CloudField& clouds,Vec3 travel);
    float journeyBlend_=0,dreamBlend_=0;
    Encounter encounter_{};
    int region_=0, aimOrigin_=-1, aimDirection_=1, aimOffset_=0;
};
