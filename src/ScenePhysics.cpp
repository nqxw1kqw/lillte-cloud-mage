#include "ScenePhysics.h"
#include "SceneEditor.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    Vec3 add(Vec3 a,Vec3 b) {return {a.x+b.x,a.y+b.y,a.z+b.z};}
    Vec3 sub(Vec3 a,Vec3 b) {return {a.x-b.x,a.y-b.y,a.z-b.z};}
    Vec3 mul(Vec3 a,float factor) {return {a.x*factor,a.y*factor,a.z*factor};}
    float dot(Vec3 a,Vec3 b) {return a.x*b.x+a.y*b.y+a.z*b.z;}
    float component(Vec3 v,int axis) {return axis==0?v.x:axis==1?v.y:v.z;}

    Vec3 inBoxSpace(Vec3 p,const ScenePhysics::Box& box)
    {
        return {dot(p,box.axes[0]),dot(p,box.axes[1]),dot(p,box.axes[2])};
    }

    Vec3 outsideBox(Vec3 p,Vec3 half)
    {
        return {p.x-std::clamp(p.x,-half.x,half.x),p.y-std::clamp(p.y,-half.y,half.y),
            p.z-std::clamp(p.z,-half.z,half.z)};
    }

    Vec3 segmentBoxSeparation(Vec3 a,Vec3 edge,Vec3 half)
    {
        if(edge.x==0 && edge.y==0 && edge.z==0)return outsideBox(a,half);
        // Khoảng cách tới AABB là hàm bậc hai theo từng đoạn giữa các mặt hộp.
        std::array<float,8> breaks{0,1};size_t size=2;
        for(int axis=0;axis<3;++axis)
        {
            const float v=component(edge,axis);
            if(std::abs(v)<Config::ScenePhysics::EPSILON)continue;
            for(float sign:{-1.f,1.f})
            {
                const float t=(sign*component(half,axis)-component(a,axis))/v;
                if(t>0 && t<1)breaks[size++]=t;
            }
        }
        std::sort(breaks.begin(),breaks.begin()+size);
        Vec3 best=outsideBox(a,half);float distance=dot(best,best);
        for(size_t i=1;i<size && distance>0;++i)
        {
            const float lo=breaks[i-1],hi=breaks[i],mid=(lo+hi)*.5f;
            const auto outside=outsideBox(add(a,mul(edge,mid)),half);
            const Vec3 slope{outside.x!=0?edge.x:0,outside.y!=0?edge.y:0,outside.z!=0?edge.z:0};
            const float speed=dot(slope,slope);
            const float optimum=speed>0?std::clamp(mid-dot(outside,slope)/speed,lo,hi):mid;
            const auto gap=outsideBox(add(a,mul(edge,optimum)),half);
            const float current=dot(gap,gap);
            if(current<distance){best=gap;distance=current;}
        }
        return best;
    }
}

bool ScenePhysics::box(int index,double time,Box& result) const
{
    if(!scene_ || !clouds_ || index<0 || index>=scene_->count())return false;
    const auto& object=scene_->at(index);
    return object.collider.enabled && object.collider.kind==SceneEditor::ColliderKind::Box &&
        objectBox(index,time,object.collider.half,object.collider.center,result);
}

bool ScenePhysics::capsule(int index,Capsule& result) const
{
    if(!scene_ || index<0 || index>=scene_->count())return false;
    const auto& object=scene_->at(index);
    if(!object.collider.enabled || object.collider.kind!=SceneEditor::ColliderKind::Capsule)return false;
    const float scale=scene_->worldScale(object);
    result={object.collider.radius*scale,object.collider.height*scale};
    return true;
}

bool ScenePhysics::triggerBox(int index,double time,Box& result) const
{
    if(!scene_ || !clouds_ || index<0 || index>=scene_->count())return false;
    const auto& collider=scene_->at(index).collider;
    return collider.enabled && collider.kind==SceneEditor::ColliderKind::Trigger &&
        objectBox(index,time,collider.half,collider.center,result);
}

bool ScenePhysics::overlapsVolume(const Box& volume,int actor,Vec3 feet) const
{
    Capsule body;
    if(capsule(actor,body))
    {
        const auto a=inBoxSpace(sub(add(feet,{0,body.radius,0}),volume.center),volume);
        const auto edge=inBoxSpace({0,body.height-2*body.radius,0},volume);
        const auto gap=segmentBoxSeparation(a,edge,volume.half);
        return dot(gap,gap)<=body.radius*body.radius;
    }
    using namespace Config::ScenePhysics;
    const auto origin=sub(add(feet,{0,BODY_HEIGHT*.5f,0}),volume.center);
    for(int axis=0;axis<3;++axis)
    {
        const auto n=volume.axes[axis];
        const float extent=BODY_RADIUS*(std::abs(n.x)+std::abs(n.z))+BODY_HEIGHT*.5f*std::abs(n.y);
        if(std::abs(dot(origin,n))>component(volume.half,axis)+extent)return false;
    }
    return true;
}

bool ScenePhysics::crossesVolume(const Box& volume,int actor,Vec3 from,Vec3 to,Contact& contact) const
{
    Capsule body;
    return capsule(actor,body)?sweepCapsule(volume,volume,body,from,to,contact):sweepBox(volume,volume,from,to,contact);
}

float ScenePhysics::cameraClearance(Vec3 focus,Vec3 eye,float radius,double time,int target,int camera) const
{
    if(!scene_)return 1.f;
    float nearest=1.f;
    const Vec3 feetOffset{0,radius,0};
    const Vec3 from=sub(focus,feetOffset),to=sub(eye,feetOffset);
    for(int i=0;i<scene_->count();++i)
    {
        if(i==camera)continue;
        Box wall;
        if(!box(i,time,wall))continue;
        if(target>=0)
        {
            int owner=i;
            while(owner>=0 && owner!=target)owner=scene_->at(owner).parent;
            if(owner==target)continue;
        }
        Contact hit;
        if(sweepCapsule(wall,wall,{radius,radius*2},from,to,hit,true))
            nearest=std::min(nearest,hit.fraction);
        if(nearest==0)break;
    }
    return nearest;
}

bool ScenePhysics::objectBox(int index,double time,Vec3 half,Vec3 center,Box& result) const
{
    const auto& object=scene_->at(index);
    if(!scene_->visible(object))return false;
    Vec3 origin;if(!scene_->position(object,*clouds_,time,origin))return false;
    result.center=add(origin,scene_->transformVector(object,center));
    const float scale=scene_->worldScale(object);result.half=mul(half,scale);
    result.axes[0]=mul(scene_->transformVector(object,{1,0,0}),1/scale);
    result.axes[1]=mul(scene_->transformVector(object,{0,1,0}),1/scale);
    result.axes[2]=mul(scene_->transformVector(object,{0,0,1}),1/scale);
    return true;
}

bool ScenePhysics::enteredPortal(int index,Vec3 from,Vec3 to,Contact& contact,int actor) const
{
    if(!scene_ || !clouds_ || index<0 || index>=scene_->count() || scene_->at(index).type!=SceneEditor::Type::Portal)return false;
    const auto& half=Config::Editor::PORTAL_HALF;
    Box portal;
    if(!objectBox(index,clouds_->time(),{half[0],half[1],half[2]},{},portal))return false;
    // Bắt thời điểm bước vào. Điểm đến nằm trong cửa vẫn có thể bước ra bình thường.
    Capsule body;
    if(capsule(actor,body))return !overlapsVolume(portal,actor,from) && sweepCapsule(portal,portal,body,from,to,contact);
    Contact overlap;
    return !sweepBox(portal,portal,from,from,overlap) && sweepBox(portal,portal,from,to,contact);
}

bool ScenePhysics::enabled(int support) const
{
    if(support>=-1)return false;
    const int index=-support-2;
    return scene_ && index<scene_->count() && scene_->at(index).collider.enabled &&
        scene_->at(index).collider.kind==SceneEditor::ColliderKind::Box && scene_->visible(scene_->at(index));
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

bool ScenePhysics::sweepCapsule(const Box& start,const Box& end,Capsule body,Vec3 from,Vec3 to,Contact& contact,bool allowInitialExit)
{
    using namespace Config::ScenePhysics;
    const auto translation=sub(end.center,start.center);
    const auto displacement=sub(to,from);
    const auto relative=inBoxSpace(sub(displacement,translation),start);
    const auto a=inBoxSpace(sub(add(from,{0,body.radius,0}),start.center),start);
    const auto edge=inBoxSpace({0,body.height-2*body.radius,0},start);
    float time=0;
    for(int i=0;i<CAPSULE_SWEEP_STEPS;++i)
    {
        const auto point=add(a,mul(relative,time));
        const auto separation=segmentBoxSeparation(point,edge,start.half);
        const float distance=std::sqrt(dot(separation,separation));
        float depth=body.radius-distance;
        Vec3 normal{};
        if(distance>EPSILON)normal=mul(separation,1/distance);
        else
        {
            // Khi trục capsule đã ở trong hộp, tách theo mặt thoát gần nhất.
            const auto center=add(point,mul(edge,.5f));
            depth=std::numeric_limits<float>::infinity();
            for(int axis=0;axis<3;++axis)
            {
                const float coordinate=component(center,axis);
                const float extent=component(start.half,axis)+body.radius+std::abs(component(edge,axis))*.5f;
                if(extent-std::abs(coordinate)>=depth)continue;
                depth=extent-std::abs(coordinate);
                const float sign=coordinate>=0?1.f:-1.f;
                normal={axis==0?sign:0,axis==1?sign:0,axis==2?sign:0};
            }
        }
        const float inward=-dot(relative,normal);
        if(depth>=-CAPSULE_TOLERANCE)
        {
            // Tâm camera ở ngoài hộp có thể rời vùng đệm mà không bị chặn tại điểm bám.
            if(allowInitialExit && time==0 && distance>EPSILON && inward<-EPSILON)return false;
            if(depth<=SKIN && inward<=EPSILON)return false;
            const auto world=add(add(mul(start.axes[0],normal.x),mul(start.axes[1],normal.y)),mul(start.axes[2],normal.z));
            contact.fraction=time;contact.normal=world;
            contact.position=add(add(from,mul(displacement,time)),mul(world,std::max(0.f,depth)));
            contact.penetration=depth>SKIN;contact.shift=translation;
            return true;
        }
        // Tiến tới mặt phân cách tiếp xúc gần nhất, kể cả khi đích đã qua hẳn vật cản.
        if(inward<=EPSILON)return false;
        time+=-depth/inward;
        if(time>1)return false;
    }
    return false;
}

bool ScenePhysics::sweep(const Vec3& from,const Vec3& to,double fromTime,double toTime,Contact& contact,int ignore) const
{
    if(!scene_)return false;
    bool found=false;contact.fraction=1;
    Capsule body;const bool round=capsule(ignore,body);
    for(int i=0;i<scene_->count();++i)
    {
        if(i==ignore)continue;
        Box a,b;if(!box(i,fromTime,a) || !box(i,toTime,b))continue;
        Contact candidate;
        const bool hit=round?sweepCapsule(a,b,body,from,to,candidate):sweepBox(a,b,from,to,candidate);
        if(hit && (!found || candidate.fraction<contact.fraction))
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
    result.path[result.pathSize++]=from;
    for(int iteration=0;iteration<Config::ScenePhysics::SLIDE_STEPS;++iteration)
    {
        Contact contact;
        if(!sweep(result.position,target,currentTime,toTime,contact,ignore))
        {
            result.position=target;result.path[result.pathSize++]=target;return result;
        }
        result.hit=true;result.normal=contact.normal;result.shift=contact.shift;
        Vec3 remaining=sub(target,contact.position);
        const Vec3 carry=mul(contact.shift,1-contact.fraction);remaining=sub(remaining,carry);
        const float inward=dot(remaining,contact.normal);
        if(contact.normal.y>=Config::ScenePhysics::MIN_FLOOR_Y && (inward<=0 || contact.penetration))result.floor=contact.id;
        if(inward<0)remaining=sub(remaining,mul(contact.normal,inward));
        result.position=add(contact.position,mul(contact.normal,Config::ScenePhysics::SKIN));
        result.path[result.pathSize++]=result.position;
        target=add(result.position,add(remaining,carry));currentTime+=(toTime-currentTime)*contact.fraction;
        if(dot(sub(target,result.position),sub(target,result.position))<Config::ScenePhysics::EPSILON*Config::ScenePhysics::EPSILON)return result;
    }
    return result;
}
