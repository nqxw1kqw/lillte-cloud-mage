#include "EnvironmentRegion.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <cstdint>

namespace
{
    float smooth(float a,float b,float value){const float t=std::clamp((value-a)/(b-a),0.f,1.f);return t*t*(3-2*t);}
    float edge(float value,float a,float b,float blend){return smooth(a,a+blend,value)*(1-smooth(b-blend,b,value));}
    float fraction(float value){return value-std::floor(value);}
    std::uint32_t sharkHash(std::uint32_t value)
    {
        value^=value>>16;value*=0x7feb352du;value^=value>>15;value*=0x846ca68bu;return value^(value>>16);
    }
}

void EnvironmentRegion::resetJourney(int cloudId)
{
    journeyBlend_=cloudId>=Config::Ocean::FIRST_STAIR-1 && cloudId<Config::Ocean::LAST_STAIR?1.0f:0.0f;
}

void EnvironmentRegion::advanceJourney(float dt,const Player& player,const CloudField& clouds)
{
    const int id=player.supportingCloud();
    float target=id<0?journeyBlend_:(id>=Config::Ocean::FIRST_STAIR-1 && id<Config::Ocean::LAST_STAIR?1.0f:0.0f);
    if(!player.grounded() && (id==Config::Ocean::FIRST_STAIR-2 || id==Config::Ocean::LAST_STAIR-1))
    {
        const auto from=clouds.cloudPosition(id),to=clouds.cloudPosition(id+1),p=player.position();
        const float x=to.x-from.x,z=to.z-from.z;
        const float progress=((p.x-from.x)*x+(p.z-from.z)*z)/std::max(.001f,x*x+z*z);
        const float crossing=smooth(Config::Ocean::ENTRY_JUMP_START,Config::Ocean::ENTRY_JUMP_END,progress);
        target=id==Config::Ocean::FIRST_STAIR-2?crossing:1-crossing;
    }
    // Tiến độ thuộc lượt chơi: đứng ở bậc 19 không thể nhìn lộ miền nước bằng camera.
    const float delta=std::clamp(dt,0.0f,Config::MAX_DT)/Config::Ocean::TRANSITION_SECONDS;
    journeyBlend_+=std::clamp(target-journeyBlend_,-delta,delta);
}

EnvironmentRegion::State EnvironmentRegion::sample(const CloudField& clouds,Vec3 observer,float seaLevel,float visibility)
{
    State result;if(!Config::Ocean::ENABLED || clouds.count()<=Config::Ocean::LAST_STAIR)return result;
    result.observer=observer;
    float lowX=std::numeric_limits<float>::max(),highX=-lowX,highY=-lowX;
    for(int i=0;i<Config::Ocean::ANCHORS;++i)
    {
        // Pha gốc cùng seed giữ khối nước ổn định khi mây đang trượt.
        const auto p=clouds.cloudPositionAt(Config::Ocean::FIRST_STAIR-1+i,0);result.anchors[i]=p;
        lowX=std::min(lowX,p.x);highX=std::max(highX,p.x);highY=std::max(highY,p.y);
    }
    const auto before=clouds.cloudPositionAt(Config::Ocean::FIRST_STAIR-2,0),after=clouds.cloudPositionAt(Config::Ocean::LAST_STAIR,0);
    result.minimum={lowX-Config::Ocean::SIDE_MARGIN,seaLevel-Config::Ocean::BOTTOM_MARGIN,std::min(before.z,result.anchors.front().z-Config::Ocean::EDGE_BLEND)};
    result.maximum={highX+Config::Ocean::SIDE_MARGIN,highY+Config::Ocean::TOP_MARGIN,std::max(after.z,result.anchors.back().z+Config::Ocean::EDGE_BLEND)};
    result.valid=result.maximum.z-result.minimum.z>2*Config::Ocean::EDGE_BLEND && result.maximum.y>result.minimum.y;
    // Trong hành trình, cả world đổi theo mốc bậc; đứng ở mép bậc 20 vẫn hoàn tất chuyển.
    result.amount=visibility<0?weight(result,observer):std::clamp(visibility,0.0f,1.0f)*edge(observer.y,result.minimum.y,result.maximum.y,Config::Ocean::VERTICAL_BLEND);
    float distance=std::numeric_limits<float>::max(),floor=observer.y;
    for(const auto p:result.anchors){const float square=(p.x-observer.x)*(p.x-observer.x)+(p.z-observer.z)*(p.z-observer.z);if(square<distance){distance=square;floor=p.y;}}
    result.darkness=smooth(Config::Ocean::VOID_START,Config::Ocean::VOID_END,floor-observer.y)*result.amount;
    return result;
}

float EnvironmentRegion::weight(const State& state,Vec3 point)
{
    if(!state.valid)return 0;
    return edge(point.x,state.minimum.x,state.maximum.x,Config::Ocean::EDGE_BLEND)*edge(point.z,state.minimum.z,state.maximum.z,Config::Ocean::EDGE_BLEND)*edge(point.y,state.minimum.y,state.maximum.y,Config::Ocean::VERTICAL_BLEND);
}

EnvironmentRegion::Fish EnvironmentRegion::fish(const State& state,int index,double time)
{
    Fish result;if(!state.valid || index<0 || index>=Config::Ocean::FISH_COUNT)return result;
    if(index>=Config::Ocean::SCHOOLS*Config::Ocean::SCHOOL_SIZE+Config::Ocean::RAYS)
    {
        const auto origin=state.anchors.front();
        const auto seed=Config::Ocean::SHARK_RANDOM_SEED^static_cast<std::uint32_t>(std::lround(std::abs(origin.x)*1000))^
            (static_cast<std::uint32_t>(std::lround(std::abs(origin.z)*1000))<<1);
        const double phase=time/Config::Ocean::SHARK_WAYPOINT_SECONDS,segment=std::floor(phase);
        const float t=static_cast<float>(phase-segment);
        auto waypoint=[seed](long long step)
        {
            auto random=[seed,step](std::uint32_t channel){return static_cast<float>(sharkHash(static_cast<std::uint32_t>(step)*0x9e3779b9u+channel+seed)&0x00ffffffu)/16777216.0f;};
            const float angle=random(1)*Config::FULL_TURN;
            const float radius=Config::Ocean::SHARK_ROAM_RADIUS_MIN+random(2)*(Config::Ocean::SHARK_ROAM_RADIUS_MAX-Config::Ocean::SHARK_ROAM_RADIUS_MIN);
            return Vec3{std::cos(angle)*radius,Config::Ocean::SHARK_HEIGHT+(random(3)*2-1)*Config::Ocean::SHARK_HEIGHT_VARIATION,std::sin(angle)*radius};
        };
        const auto step=static_cast<long long>(segment);const auto a=waypoint(step-1),b=waypoint(step),c=waypoint(step+1),d=waypoint(step+2);
        auto spline=[t](float p0,float p1,float p2,float p3,bool derivative)
        {
            const float first=-p0+p2,second=2*p0-5*p1+4*p2-p3,third=-p0+3*p1-3*p2+p3;
            return derivative?.5f*(first+2*second*t+3*third*t*t)/Config::Ocean::SHARK_WAYPOINT_SECONDS:
                .5f*(2*p1+first*t+second*t*t+third*t*t*t);
        };
        // Nội suy cả vị trí lẫn tiếp tuyến để đổi điểm ngẫu nhiên mà thân không giật hoặc quay gấp.
        result.position={state.observer.x+spline(a.x,b.x,c.x,d.x,false),state.observer.y+spline(a.y,b.y,c.y,d.y,false),state.observer.z+spline(a.z,b.z,c.z,d.z,false)};
        const Vec3 velocity{spline(a.x,b.x,c.x,d.x,true),spline(a.y,b.y,c.y,d.y,true),spline(a.z,b.z,c.z,d.z,true)};
        result.yaw=std::atan2(-velocity.x,-velocity.z);result.pitch=std::clamp(std::atan2(velocity.y,std::hypot(velocity.x,velocity.z)),-Config::Ocean::SHARK_MAX_PITCH,Config::Ocean::SHARK_MAX_PITCH);result.species=Config::Ocean::SHARK_SPECIES;return result;
    }
    const bool ray=index>=Config::Ocean::SCHOOLS*Config::Ocean::SCHOOL_SIZE;
    const int group=ray?index-Config::Ocean::SCHOOLS*Config::Ocean::SCHOOL_SIZE:index/Config::Ocean::SCHOOL_SIZE;
    const int member=ray?0:index%Config::Ocean::SCHOOL_SIZE;
    const int anchor=ray?2+group*2:1+group*(Config::Ocean::ANCHORS-3)/(Config::Ocean::SCHOOLS-1);
    const auto center=state.anchors[anchor],previous=state.anchors[anchor-1],next=state.anchors[anchor+1];
    const float length=std::max(.001f,std::hypot(next.x-previous.x,next.z-previous.z));
    const Vec3 forward{(next.x-previous.x)/length,0,(next.z-previous.z)/length},right{forward.z,0,-forward.x};
    const float a=static_cast<float>(std::fmod(time*Config::Ocean::SWIM_RATE,Config::FULL_TURN))+group*Config::Ocean::GROUP_PHASE;
    const float radius=ray?Config::Ocean::RAY_RADIUS:Config::Ocean::SCHOOL_RADIUS,depth=ray?Config::Ocean::RAY_DEPTH_RADIUS:Config::Ocean::SCHOOL_DEPTH_RADIUS;
    const float side=(group%2?1.f:-1.f)*(ray?Config::Ocean::RAY_SIDE:Config::Ocean::SCHOOL_SIDE)+radius*std::cos(a)+std::sin(member*Config::Ocean::MEMBER_PHASE)*Config::Ocean::MEMBER_WIDTH;
    const float along=Config::Ocean::SCHOOL_FORWARD+depth*std::sin(a)-member*Config::Ocean::MEMBER_TRAIL;
    // Pha độ cao có chu kỳ riêng để cá không giật khi quỹ đạo ngang khép vòng.
    const float wave=static_cast<float>(std::fmod((time*Config::Ocean::SWIM_RATE+group*Config::Ocean::GROUP_PHASE)*Config::Ocean::HEIGHT_RATE+group,Config::FULL_TURN));
    result.position={center.x+right.x*side+forward.x*along,center.y+(ray?Config::Ocean::RAY_HEIGHT:Config::Ocean::SCHOOL_HEIGHT)+Config::Ocean::HEIGHT_WAVE*std::sin(wave)+(member%3-1)*Config::Ocean::MEMBER_HEIGHT,center.z+right.z*side+forward.z*along};
    const Vec3 velocity{right.x*(-radius*std::sin(a))+forward.x*depth*std::cos(a),Config::Ocean::HEIGHT_WAVE*Config::Ocean::HEIGHT_RATE*std::cos(wave),right.z*(-radius*std::sin(a))+forward.z*depth*std::cos(a)};
    // Model nguồn nhìn -Z sau đổi hệ tọa độ GLB sang DxLib.
    result.yaw=std::atan2(-velocity.x,-velocity.z);result.pitch=std::atan2(velocity.y,std::hypot(velocity.x,velocity.z));result.roll=Config::Ocean::ROLL*std::sin(a);
    result.species=ray?2:group%2;result.phase=member%Config::Ocean::POSE_PHASES;return result;
}

Vec3 EnvironmentRegion::dust(const State& state,int index,double time)
{
    const float key=static_cast<float>(index+1);const float x=fraction(key*.75487766f),y=fraction(key*.56984029f),z=fraction(key*.43857902f);
    const float drift=static_cast<float>(std::fmod(time*Config::Ocean::DUST_RISE,1.0));
    return {state.minimum.x+(state.maximum.x-state.minimum.x)*x,state.minimum.y+(state.maximum.y-state.minimum.y)*fraction(y+drift),state.minimum.z+(state.maximum.z-state.minimum.z)*z};
}

EnvironmentRegion::Bubble EnvironmentRegion::bubble(const State& state,int index,double time)
{
    Bubble result;if(!state.valid || index<0 || index>=Config::Ocean::BUBBLE_COUNT)return result;
    const int anchor=index%Config::Ocean::ANCHORS;const float key=static_cast<float>(index+1);
    const auto center=state.anchors[anchor],before=state.anchors[std::max(0,anchor-1)],after=state.anchors[std::min(Config::Ocean::ANCHORS-1,anchor+1)];
    const float length=std::max(.001f,std::hypot(after.x-before.x,after.z-before.z));
    const Vec3 forward{(after.x-before.x)/length,0,(after.z-before.z)/length},right{forward.z,0,-forward.x};
    const double cycle=key*.61803398875+time*(Config::Ocean::BUBBLE_RISE+fraction(key*.75487766f)*Config::Ocean::BUBBLE_RISE_VARIATION)/Config::Ocean::BUBBLE_HEIGHT;
    const float phase=static_cast<float>(cycle-std::floor(cycle));
    const float sway=static_cast<float>(std::sin(std::fmod(time*Config::Ocean::BUBBLE_SWAY_RATE+key,Config::FULL_TURN)))*Config::Ocean::BUBBLE_SWAY;
    const float side=((index/Config::Ocean::ANCHORS)%2?1.f:-1.f)*(Config::Ocean::BUBBLE_SIDE+fraction(key*.43857902f)*Config::Ocean::BUBBLE_SIDE_VARIATION)+sway;
    const float along=(fraction(key*.56984029f)*2-1)*Config::Ocean::BUBBLE_DEPTH;
    result.position={center.x+right.x*side+forward.x*along,center.y-Config::Ocean::BUBBLE_BOTTOM+phase*Config::Ocean::BUBBLE_HEIGHT,center.z+right.z*side+forward.z*along};
    result.radius=(Config::Ocean::BUBBLE_RADIUS+fraction(key*.41421356f)*Config::Ocean::BUBBLE_RADIUS_VARIATION)*(.7f+.3f*phase);
    // Mờ trước khi tái sinh để không thấy bọt nhảy từ trên xuống dưới.
    result.alpha=smooth(0,.12f,phase)*(1-smooth(.78f,1,phase))*weight(state,result.position);
    return result;
}

Vec3 EnvironmentRegion::moonDirection(float hour)
{
    // Cùng quỹ đạo mặt trăng trong shader trời, hướng này nhìn từ nước lên.
    const float angle=(hour-6)*Config::FULL_TURN/24;
    Vec3 result{-std::cos(angle)*std::sin(Config::SKY_SUN_AZIMUTH),std::max(-std::sin(angle),Config::Ocean::MOON_MIN_HEIGHT),-std::cos(angle)*std::cos(Config::SKY_SUN_AZIMUTH)};
    const float length=std::sqrt(result.x*result.x+result.y*result.y+result.z*result.z);
    result.x/=length;result.y/=length;result.z/=length;return result;
}
