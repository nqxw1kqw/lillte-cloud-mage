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
    encounter_={};aimOrigin_=-1;aimOffset_=0;aimDirection_=1;
    region_=cloudId>=Config::Ocean::FIRST_STAIR-1?2:cloudId>=Config::MOTH_CLOUD_ID?1:0;
    dreamBlend_=cloudId>=Config::MOTH_CLOUD_ID?1.f:0.f;
    journeyBlend_=cloudId>=Config::Ocean::FIRST_STAIR-1 && cloudId<Config::Ocean::LAST_STAIR?1.0f:0.0f;
}

bool EnvironmentRegion::dreamSitePose(const Config::Dream::Site& site,const CloudField& clouds,DreamSitePose& pose)
{
    using namespace Config::Dream;
    if(clouds.count()<=Config::MOTH_LAST_CLOUD_ID+1)return false;
    const auto& start=clouds.at(site.stair-1);
    const auto& next=clouds.at(site.stair);
    const float dx=next.x-start.x, dz=next.z-start.z;
    const float length=std::hypot(dx,dz);
    pose.forward=length>0.001f?Vec3{dx/length,0,dz/length}:Vec3{0,0,1};
    const auto forward=pose.forward;
    const float clearance=site.radius+ROUTE_CLEARANCE;
    const float side=std::copysign(1.f,site.side);
    const float depth=start.z+forward.z*site.ahead-forward.x*site.side;
    float outward=side*(start.x+forward.x*site.ahead+forward.z*site.side);

    // Tìm mép ngoài của hành lang ở độ sâu này từ tọa độ gốc của tuyến.
    for(int i=Config::REST_ISLAND_ID;i<=Config::MOTH_LAST_CLOUD_ID;++i)
    {
        const auto& a=clouds.at(i);
        const auto& b=clouds.at(i+1);
        const float aDepth=a.z-depth, bDepth=b.z-depth;
        const float nearDepth=std::max(-clearance,std::min(aDepth,bDepth));
        const float farDepth=std::min(clearance,std::max(aDepth,bDepth));
        if(nearDepth>farDepth)continue;

        const float depthSpan=b.z-a.z;
        const float outwardSpan=side*(b.x-a.x);
        if(std::abs(depthSpan)<0.001f)
        {
            outward=std::max(outward,std::max(side*a.x,side*b.x)+clearance);
            continue;
        }

        // Chiếu mép tròn của đoạn vào mặt cắt, kể cả khi nó đi qua một khúc cua.
        const float offset=std::clamp(clearance*outwardSpan*std::copysign(1.f,depthSpan)/
            std::hypot(outwardSpan,depthSpan),nearDepth,farDepth);
        const float section=side*a.x+outwardSpan*(offset-aDepth)/depthSpan;
        const float reach=std::sqrt(std::max(0.f,clearance*clearance-offset*offset));
        outward=std::max(outward,section+reach);
    }
    pose.center={side*outward,start.y+site.height,depth};
    return true;
}

void EnvironmentRegion::advanceJourney(float dt,const Player& player,const CloudField& clouds,Vec3 travel)
{
    dt=std::clamp(dt,0.f,Config::MAX_DT);
    const int id=player.courseCloud();
    const float delta=std::clamp(dt,0.f,Config::MAX_DT)/Config::Ocean::TRANSITION_SECONDS;
    auto crossing=[&](int firstId,float& blend)
    {
        float target=id>=firstId?1.f:0.f;
        if(!player.grounded() && (id==firstId-1 || id==firstId))
        {
            const auto a=clouds.cloudPosition(firstId-1),b=clouds.cloudPosition(firstId),p=player.position();
            const float dx=b.x-a.x,dz=b.z-a.z;
            target=smooth(Config::Ocean::ENTRY_JUMP_START,Config::Ocean::ENTRY_JUMP_END,
                ((p.x-a.x)*dx+(p.z-a.z)*dz)/std::max(.001f,dx*dx+dz*dz));
        }
        blend+=std::clamp(target-blend,-delta,delta);
    };
    crossing(Config::MOTH_CLOUD_ID,dreamBlend_);
    crossing(Config::Ocean::FIRST_STAIR-1,journeyBlend_);
    advanceEncounter(dt,player,clouds,travel);
}

void EnvironmentRegion::advanceEncounter(float dt,const Player& player,const CloudField& clouds,Vec3 travel)
{
    using namespace Config::Course;
    const int courseId=player.courseCloud(), supportId=player.supportingCloud();
    const int region=courseId<Config::MOTH_CLOUD_ID?0:courseId<Config::Ocean::FIRST_STAIR-1?1:2;
    const auto a=clouds.cloudPosition(std::max(0,courseId-1)),b=clouds.cloudPosition(std::min(Config::STAIR_COUNT-1,courseId+1));
    const float forward=(travel.x*(b.x-a.x)+travel.z*(b.z-a.z))/std::max(.001f,std::hypot(b.x-a.x,b.z-a.z));
    if(std::abs(forward)>dt*TURN_EPSILON)encounter_.direction=forward>0?1:-1;
    if(region!=region_)
    {
        const int direction=encounter_.direction;
        encounter_={};encounter_.direction=direction;region_=region;aimOrigin_=-1;
    }
    if(!CORE_ATTACKS_ENABLED)
    {
        const int direction=encounter_.direction;
        encounter_={};encounter_.direction=direction;aimOrigin_=-1;aimOffset_=0;
        return;
    }
    if(region==0)return;
    auto& attack=encounter_;
    attack.ocean=region==2;
    attack.elapsed+=dt;
    auto setPhase=[&](Attack next){attack.phase=next;attack.elapsed=0;};
    switch(attack.phase)
    {
    case Attack::Waiting:
        if(attack.elapsed<LOCK_WAIT)return;
        {
            const int first=attack.ocean?Config::Ocean::FIRST_STAIR-1:Config::MOTH_CLOUD_ID;
            const int last=attack.ocean?Config::STAIR_COUNT-1:Config::MOTH_LAST_CLOUD_ID;
            const int direction=attack.direction,remaining=direction>0?last-courseId:courseId-first;
            if(remaining<=0 && supportId<Config::STAIR_COUNT)return;
            const int range=attack.ocean?1:(direction>0?3:2);
            if(aimOrigin_!=courseId || aimDirection_!=direction){aimOrigin_=courseId;aimDirection_=direction;aimOffset_=0;}
            const int targetCount=std::max(1,std::min(range,remaining));
            attack.target=-1;
            for(int candidate=0;candidate<targetCount;++candidate)
            {
                const int offset=(aimOffset_+candidate)%targetCount;
                const int target=courseId+direction*(1+offset);
                if(!clouds.solidAt(target,clouds.time()) || Config::movingCloud(target))continue;
                attack.target=target;
                aimOffset_=(offset+1)%targetCount;
                break;
            }
            if(attack.target<0)return;
            attack.hit=false;setPhase(Attack::Mark);
        }
        break;
    case Attack::Mark:
        if(attack.elapsed>=(attack.ocean?BITE_WARNING:LASER_WARNING))setPhase(attack.ocean?Attack::Roar:Attack::Strike);
        break;
    case Attack::Roar:
        if(attack.elapsed>=BITE_ROAR)setPhase(Attack::Strike);
        break;
    case Attack::Strike:
        {
            const bool contact=!attack.ocean || attack.elapsed>=BITE_DIVE;
            if(contact && player.grounded() && !Config::movingCloud(supportId) && supportId==attack.target)attack.hit=true;
            if(attack.elapsed>=(attack.ocean?BITE_DIVE:LASER_HIT))
            {
                if(attack.ocean)setPhase(Attack::Return);
                else {attack.target=-1;setPhase(Attack::Waiting);}
            }
        }
        break;
    case Attack::Return:
        if(attack.elapsed>=BITE_RETURN){attack.target=-1;setPhase(Attack::Waiting);}
        break;
    }
}

void EnvironmentRegion::applyEncounter(State& state,const CloudField& clouds,double time) const
{
    using namespace Config::Course;
    const auto& e=encounter_;
    state.encounterAudio=CORE_ATTACKS_ENABLED;
    state.growl=false;state.dive=0;
    if(!CORE_ATTACKS_ENABLED)return;
    if(!e.ocean || e.target<0)return;
    state.growl=e.phase==Attack::Roar || e.phase==Attack::Strike;
    state.bitePoint=clouds.cloudPositionAt(e.target,time);
    clouds.supportAtTime(e.target,state.bitePoint.x,state.bitePoint.z,state.bitePoint.y,time);
    if(e.phase==Attack::Strike)state.dive=smooth(0,BITE_DIVE,e.elapsed);
    if(e.phase==Attack::Return)state.dive=1-smooth(0,BITE_RETURN,e.elapsed);
}

EnvironmentRegion::State EnvironmentRegion::sample(const CloudField& clouds,Vec3 observer,float seaLevel,float visibility)
{
    State result;if(!Config::Ocean::ENABLED || clouds.count()<Config::Ocean::LAST_STAIR)return result;
    result.observer=observer;
    float lowX=std::numeric_limits<float>::max(),highX=-lowX,highY=-lowX;
    for(int i=0;i<Config::Ocean::ANCHORS;++i)
    {
        // Pha gốc cùng seed giữ khối nước ổn định khi mây đang trượt.
        const auto p=clouds.cloudPositionAt(Config::Ocean::FIRST_STAIR-1+i,0);result.anchors[i]=p;
        lowX=std::min(lowX,p.x);highX=std::max(highX,p.x);highY=std::max(highY,p.y);
    }
    const auto before=clouds.cloudPositionAt(Config::Ocean::FIRST_STAIR-2,0);
    result.minimum={lowX-Config::Ocean::SIDE_MARGIN,seaLevel-Config::Ocean::BOTTOM_MARGIN,std::min(before.z,result.anchors.front().z-Config::Ocean::EDGE_BLEND)};
    result.maximum={highX+Config::Ocean::SIDE_MARGIN,highY+Config::Ocean::TOP_MARGIN,result.anchors.back().z+Config::Ocean::SIDE_MARGIN};
    result.valid=result.maximum.z-result.minimum.z>2*Config::Ocean::EDGE_BLEND && result.maximum.y>result.minimum.y;
    // Trong hành trình, cả world đổi theo mốc bậc; đứng ở mép bậc 21 vẫn hoàn tất chuyển.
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
            // Tiến quanh vùng bơi, tránh ba điểm ngẫu nhiên buộc thân cá quay ngược tại chỗ.
            const float angle=static_cast<float>(std::fmod(step*static_cast<double>(Config::Ocean::SHARK_WAYPOINT_TURN),Config::FULL_TURN))+
                random(1)*Config::Ocean::SHARK_WAYPOINT_JITTER;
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
        result.yaw=std::atan2(-velocity.x,-velocity.z);result.pitch=std::clamp(std::atan2(velocity.y,std::hypot(velocity.x,velocity.z)),-Config::Ocean::SHARK_MAX_PITCH,Config::Ocean::SHARK_MAX_PITCH);result.species=Config::Ocean::SHARK_SPECIES;
        if(state.dive>0)
        {
            const auto p=result.position,target=state.bitePoint;
            const float dx=target.x-p.x,dy=target.y-p.y,dz=target.z-p.z;
            const float distance=std::max(.01f,std::sqrt(dx*dx+dy*dy+dz*dz));
            const float along=state.dive*(distance-Config::Ocean::SHARK_LENGTH*Config::Course::SHARK_SNOUT)/distance;
            result.position={p.x+dx*along,p.y+dy*along,p.z+dz*along};
            result.yaw+=state.dive*std::remainder(std::atan2(-dx,-dz)-result.yaw,Config::FULL_TURN);
            result.pitch+=state.dive*(std::atan2(dy,std::hypot(dx,dz))-result.pitch);
        }
        return result;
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
