#include "ScenePhysics.h"
#include "SceneEditor.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>

namespace
{
    Vec3 add(Vec3 a,Vec3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
    Vec3 sub(Vec3 a,Vec3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
    Vec3 mul(Vec3 a,float factor) {return {a.x*factor,a.y*factor,a.z*factor};}
    float dot(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
    float component(Vec3 v,int axis) {return axis==0?v.x:axis==1?v.y:v.z;}
}

bool ScenePhysics::box(int index,double time,Box& result) const
{
    if(!scene_ || !clouds_ || index<0 || index>=scene_->count())return false;
    const auto& object=scene_->at(index);
    if(!object.collider.enabled || !scene_->visible(object))return false;
    Vec3 origin;if(!scene_->position(object,*clouds_,time,origin))return false;
    result.center=add(origin,scene_->transformVector(object,object.collider.center));
    const float scale=scene_->worldScale(object);result.half=mul(object.collider.half,scale);
    result.axes[0]=mul(scene_->transformVector(object,{1,0,0}),1/scale);
    result.axes[1]=mul(scene_->transformVector(object,{0,1,0}),1/scale);
    result.axes[2]=mul(scene_->transformVector(object,{0,0,1}),1/scale);
    return true;
}

bool ScenePhysics::enabled(int support) const
{
    if(support>=-1)return false;
    const int index=-support-2;
    return scene_ && index<scene_->count() && scene_->at(index).collider.enabled && scene_->visible(scene_->at(index));
}

Vec3 ScenePhysics::displacement(int support,double from,double to) const
{
    Box a,b;if(!enabled(support) || !box(-support-2,from,a) || !box(-support-2,to,b))return {};
    return sub(b.center,a.center);
}

bool ScenePhysics::sweepBox(const Box& start,const Box& end,const Vec3& from,const Vec3& to,Contact& contact) const
{
    const Vec3 bodyCenter{0,Config::ScenePhysics::BODY_HEIGHT*.5f,0};
    const Vec3 centerFrom=add(from,bodyCenter),relative=sub(add(to,bodyCenter),end.center);
    const Vec3 origin=sub(centerFrom,start.center);
    float p[3]{},d[3]{},half[3]{};
    bool inside=true;float penetration=1e30f;int nearAxis=0;float nearSign=1;
    for(int axis=0;axis<3;++axis)
    {
        const auto n=start.axes[axis];p[axis]=dot(origin,n);d[axis]=dot(relative,n)-p[axis];
        half[axis]=component(start.half,axis)+Config::ScenePhysics::BODY_RADIUS*(std::abs(n.x)+std::abs(n.z))+
            Config::ScenePhysics::BODY_HEIGHT*.5f*std::abs(n.y);
        const float depth=half[axis]-std::abs(p[axis]);inside=inside && depth>=-Config::ScenePhysics::EPSILON;
        if(depth<penetration) {penetration=depth;nearAxis=axis;nearSign=p[axis]>=0?1.0f:-1.0f;}
    }
    if(inside)
    {
        // Chạm mặt bệ nhưng đi song song/đi ra ngoài thì không coi là mắc bên trong.
        if(penetration<=Config::ScenePhysics::SKIN && d[nearAxis]*nearSign>=-Config::ScenePhysics::EPSILON)return false;
        contact.fraction=0;contact.normal=mul(start.axes[nearAxis],nearSign);
        contact.position=add(from,mul(contact.normal,std::max(0.0f,penetration)));
        contact.penetration=penetration>Config::ScenePhysics::SKIN;contact.shift=sub(end.center,start.center);return true;
    }
    float enter=0,leave=1;Vec3 normal{};
    for(int axis=0;axis<3;++axis)
    {
        if(std::abs(d[axis])<Config::ScenePhysics::EPSILON)
        {
            if(p[axis]<-half[axis] || p[axis]>half[axis])return false;
            continue;
        }
        float first=(-half[axis]-p[axis])/d[axis],last=(half[axis]-p[axis])/d[axis];
        const float sign=d[axis]>0?-1.0f:1.0f;
        if(first>last)std::swap(first,last);
        if(first>=enter) {enter=first;normal=mul(start.axes[axis],sign);}
        leave=std::min(leave,last);if(enter>leave)return false;
    }
    if(enter<0 || enter>1 || leave<0 || dot(normal,normal)<.5f)return false;
    contact.fraction=enter;contact.normal=normal;contact.position=add(from,mul(sub(to,from),enter));
    contact.shift=sub(end.center,start.center);contact.penetration=false;return true;
}

bool ScenePhysics::sweep(const Vec3& from,const Vec3& to,double fromTime,double toTime,Contact& contact,int ignore) const
{
    if(!scene_)return false;
    bool found=false;contact.fraction=1;
    for(int i=0;i<scene_->count();++i)
    {
        if(i==ignore)continue;
        Box a,b;if(!box(i,fromTime,a) || !box(i,toTime,b))continue;
        Contact candidate;
        if(sweepBox(a,b,from,to,candidate) && (!found || candidate.fraction<contact.fraction))
        {
            found=true;contact=candidate;contact.id=-i-2;
        }
    }
    return found;
}

bool ScenePhysics::supportHeight(int support,float x,float z,double time,float& height) const
{
    Box b;if(!enabled(support) || !box(-support-2,time,b))return false;
    const float radius=b.half.x+b.half.y+b.half.z+Config::ScenePhysics::BODY_HEIGHT;
    Contact contact;
    if(!sweepBox(b,b,{x,b.center.y+radius,z},{x,b.center.y-radius,z},contact) || contact.normal.y<Config::ScenePhysics::MIN_FLOOR_Y)return false;
    height=contact.position.y;return true;
}

ScenePhysics::Motion ScenePhysics::move(const Vec3& from,const Vec3& to,double fromTime,double toTime,int ignore) const
{
    Motion result;result.position=from;Vec3 target=to;double currentTime=fromTime;
    for(int iteration=0;iteration<Config::ScenePhysics::SLIDE_STEPS;++iteration)
    {
        Contact contact;
        if(!sweep(result.position,target,currentTime,toTime,contact,ignore)) {result.position=target;return result;}
        result.hit=true;result.normal=contact.normal;result.shift=contact.shift;
        Vec3 remaining=sub(target,contact.position);
        const Vec3 carry=mul(contact.shift,1-contact.fraction);remaining=sub(remaining,carry);
        const float inward=dot(remaining,contact.normal);
        if(contact.normal.y>=Config::ScenePhysics::MIN_FLOOR_Y && (inward<=0 || contact.penetration))result.floor=contact.id;
        if(inward<0)remaining=sub(remaining,mul(contact.normal,inward));
        result.position=add(contact.position,mul(contact.normal,Config::ScenePhysics::SKIN));
        target=add(result.position,add(remaining,carry));currentTime+=(toTime-currentTime)*contact.fraction;
        if(dot(sub(target,result.position),sub(target,result.position))<Config::ScenePhysics::EPSILON*Config::ScenePhysics::EPSILON)return result;
    }
    return result;
}
