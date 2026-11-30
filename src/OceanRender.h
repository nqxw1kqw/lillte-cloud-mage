#pragma once
#include "EnvironmentRegion.h"
#include <array>
#include <limits>

class Camera;

// Thành phần đồ họa của Render; toàn bộ tài nguyên nạp trước vòng chơi.
class OceanRender
{
public:
    OceanRender();
    ~OceanRender();
    OceanRender(const OceanRender&)=delete;
    OceanRender& operator=(const OceanRender&)=delete;
    bool load();
    bool background(const EnvironmentRegion::State& state,const Camera& camera,double time,float night,float hour,int width,int height);
    bool life(const EnvironmentRegion::State& state,const Camera& camera,double time,float night);
    bool veil(const EnvironmentRegion::State& state,const Camera& camera,double time,float night,float hour,int width,int height);
    bool ready() const {return ready_;}
    int fishDraws() const {return fishDraws_;}
    int poseUpdates() const {return poseUpdates_;}
    int bubbleDraws() const {return bubbleDraws_;}
    int sharkDraws() const {return sharkDraws_;}
private:
    struct Pose {int model=-1,clip=-1;long long tick=std::numeric_limits<long long>::min();};
    struct Species {int source=-1;float scale=1,duration=0;Vec3 center{};std::array<Pose,Config::Ocean::POSE_PHASES> poses;};
    bool screen(int shader,const EnvironmentRegion::State& state,const Camera& camera,double time,float night,float hour,int width,int height);
    bool createBubbleTexture();
    void shutdown();
    std::array<Species,Config::Ocean::MODELS.size()> species_;
    int shader_=-1,veilShader_=-1,constants_=-1,bubbleTexture_=-1;
    bool ready_=false;
    int fishDraws_=0,poseUpdates_=0,bubbleDraws_=0,sharkDraws_=0;
};
