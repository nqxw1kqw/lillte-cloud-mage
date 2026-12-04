#include "SceneWorld.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>
#include <exception>
#include <cwchar>

SceneWorld::~SceneWorld() {stop();}

void SceneWorld::capture(const SceneEditor& scene)
{
    initial_=std::make_unique<SceneEditor>();initial_->copyRuntime(scene);
}

void SceneWorld::restore(SceneEditor& scene) const
{
    if(initial_)scene.copyRuntime(*initial_);
}

bool SceneWorld::validate(const SceneEditor& scene)
{
    error_.clear();
    for(int i=0;i<scene.count();++i)
    {
        const auto& behaviour=scene.at(i).behaviour;
        if(behaviour.enabled && registry_.find(behaviour.className.data())<0)
        {
            error_=L"Chưa đăng ký lớp C++: ";error_+=behaviour.className.data();return false;
        }
    }
    return true;
}

bool SceneWorld::start(SceneEditor& scene,const CloudField& clouds,const Input& input)
{
    stop();if(!validate(scene))return false;
    scene.clearAnimationMotion();
    scene_=&scene;clouds_=&clouds;input_=&input;revision_=scene.revision();physics_.bind(scene,clouds);
    for(int i=0;i<scene.count();++i)
    {
        const auto& object=scene.at(i);
        if(!object.collider.enabled || object.collider.kind!=SceneEditor::ColliderKind::Trigger)continue;
        hasTriggers_=true;
        if(object.collider.action==SceneEditor::TriggerAction::Pickup && scene.visible(object))++pickupCount_;
    }
    try
    {
        for(int i=0;i<scene.count();++i)if(scene.at(i).behaviour.enabled)
        {
            const int type=registry_.find(scene.at(i).behaviour.className.data());
            scripts_[static_cast<size_t>(i)]=registry_.at(type).create();
            if(!scripts_[static_cast<size_t>(i)]) {error_=L"Không tạo được đối tượng hành vi C++";stop();return false;}
            ScriptContext context(scene,clouds,physics_,input,i);scripts_[static_cast<size_t>(i)]->onStart(context);
        }
        return true;
    }
    catch(const std::exception&) {error_=L"Hành vi C++ gặp lỗi khi khởi tạo";stop();return false;}
    catch(...) {error_=L"Hành vi C++ gặp lỗi khi khởi tạo";stop();return false;}
}

int SceneWorld::playerIndex(const SceneEditor& scene) const
{
    int result=-1;
    for(int i=0;i<scene.count();++i)
    {
        const auto& object=scene.at(i);
        if(!scene.visible(object) || !object.behaviour.enabled ||
            std::wcscmp(object.behaviour.className.data(),L"CharacterController")!=0)continue;
        if(result>=0 || object.parent>=0)return -1;
        result=i;
    }
    return result;
}

bool SceneWorld::placePlayer(SceneEditor& scene,const CloudField& clouds,int spawn) const
{
    const int destination=scene.spawnPoint(spawn),player=playerIndex(scene);
    Vec3 position;
    if(destination<0 || player<0 || !scene.visible(scene.at(destination)) ||
       !scene.position(scene.at(destination),clouds,clouds.time(),position))return false;
    const float limit=Config::Editor::MAX_OFFSET;
    if(std::abs(position.x)>limit || std::abs(position.y)>limit || std::abs(position.z)>limit)return false;
    scene.runtimeObject(player).offset=position;
    return true;
}

bool SceneWorld::respawnAtCheckpoint(Camera* view)
{
    if(!scene_ || !checkpointActive_)return false;
    const int player=playerIndex(*scene_);
    if(player<0 || !scripts_[static_cast<size_t>(player)])return false;
    scene_->runtimeObject(player).offset=checkpointPosition_;
    ScriptContext context(*scene_,*clouds_,physics_,*input_,player);
    scripts_[static_cast<size_t>(player)]->onStart(context);
    for(int i=0;i<scene_->count();++i)
    {
        ScenePhysics::Box volume;
        triggerInside_[i]=physics_.triggerBox(i,clouds_->time(),volume) && physics_.overlapsVolume(volume,player,checkpointPosition_);
    }
    if(view)camera(*view,0,true);
    return true;
}

void SceneWorld::updateTriggers(int actor,Vec3 from,Vec3 to,const ScenePhysics::Motion& motion)
{
    struct Event { int zone;float time;bool enter;size_t order; };
    constexpr size_t maxEvents=Config::Editor::MAX_OBJECTS*(3*(Config::ScenePhysics::SLIDE_STEPS+1)+1);
    std::array<Event,maxEvents> events;size_t count=0;
    const auto emit=[&](int zone,float time,bool enter)
    {
        events[count]={zone,time,enter,count};
        ++count;
    };
    const size_t steps=motion.pathSize>=2?motion.pathSize-1:1;
    for(int zone=0;zone<scene_->count();++zone)
    {
        ScenePhysics::Box volume;
        if(!physics_.triggerBox(zone,clouds_->time(),volume))
        {
            if(triggerInside_[zone])emit(zone,0,false);
            triggerInside_[zone]=false;
            continue;
        }
        bool inside=triggerInside_[zone];
        for(size_t step=0;step<steps;++step)
        {
            const Vec3 a=step?motion.path[step]:from;
            const Vec3 b=step+1==steps?to:motion.path[step+1];
            const bool initial=physics_.overlapsVolume(volume,actor,a),final=physics_.overlapsVolume(volume,actor,b);
            const float time=static_cast<float>(step);
            if(initial!=inside)emit(zone,time,initial);
            ScenePhysics::Contact hit;
            const bool crossed=!initial && physics_.crossesVolume(volume,actor,a,b,hit);
            const float entry=crossed?hit.fraction:1;
            if(!initial && (final || crossed))emit(zone,time+entry,true);
            if(!final && (initial || crossed))
            {
                const float exit=physics_.crossesVolume(volume,actor,b,a,hit)?1-hit.fraction:1;
                emit(zone,time+std::max(initial?0.f:entry,exit),false);
            }
            inside=final;
        }
        triggerInside_[zone]=inside;
    }
    std::sort(events.begin(),events.begin()+count,[](const Event& a,const Event& b)
    {
        if(a.time!=b.time)return a.time<b.time;
        if(a.zone!=b.zone)return a.zone<b.zone;
        return a.order<b.order;
    });
    for(size_t i=0;i<count;++i)
    {
        const auto& event=events[i];
        auto& object=scene_->runtimeObject(event.zone);
        if(event.enter)
        {
            if(!scene_->visible(object))continue;
            if(object.collider.action==SceneEditor::TriggerAction::Pickup)
            {
                object.visible=false;
                ++collectedPickups_;
            }
            else if(object.collider.action==SceneEditor::TriggerAction::Checkpoint)
                checkpointActive_=scene_->position(object,*clouds_,clouds_->time(),checkpointPosition_);
        }
        auto* script=scripts_[static_cast<size_t>(event.zone)].get();
        if(script && object.behaviour.enabled)
        {
            ScriptContext context(*scene_,*clouds_,physics_,*input_,event.zone);
            if(event.enter)script->onTriggerEnter(context,actor);
            else script->onTriggerExit(context,actor);
        }
    }
}

bool SceneWorld::update(float dt,Transition* transition,const Camera* movementCamera)
{
    if(transition)*transition={};
    if(!scene_ || !std::isfinite(dt))return false;
    if(scene_->revision()!=revision_)
    {
        auto* scene=scene_;const auto* clouds=clouds_;const auto* input=input_;
        if(!start(*scene,*clouds,*input))return false;
    }
    dt=std::clamp(dt,0.0f,Config::MAX_DT);
    const int player=(transition || hasTriggers_) && scene_->worldScene()?playerIndex(*scene_):-1;
    Vec3 from;
    const bool track=player>=0 && scene_->position(scene_->at(player),*clouds_,clouds_->time(),from);
    try
    {
        ScenePhysics::Motion motion;
        for(int i=0;i<scene_->count();++i)if(scripts_[static_cast<size_t>(i)] && scene_->visible(scene_->at(i)) && scene_->at(i).behaviour.enabled)
        {
            const auto* basis=movementCamera && movementCamera->followsThirdPerson(scene_->at(i).editorId)?movementCamera:nullptr;
            ScriptContext context(*scene_,*clouds_,physics_,*input_,i,i==player && hasTriggers_?&motion:nullptr,basis);
            scripts_[static_cast<size_t>(i)]->onUpdate(context,dt);
        }
        Vec3 to;
        if(track && scene_->position(scene_->at(player),*clouds_,clouds_->time(),to))
        {
            if(hasTriggers_)updateTriggers(player,from,to,motion);
            if(!transition)return true;
            float earliest=2;
            for(int i=0;i<scene_->count();++i)
            {
                const auto& object=scene_->at(i);
                ScenePhysics::Contact contact;
                if(object.type==SceneEditor::Type::Portal && object.portalScene>=0 &&
                    physics_.enteredPortal(i,from,to,contact,player) && contact.fraction<earliest)
                {
                    earliest=contact.fraction;
                    *transition={object.portalScene,object.spawnId};
                }
            }
        }
        return true;
    }
    catch(...) {error_=L"Hành vi C++ gặp lỗi khi cập nhật";stop();return false;}
}

void SceneWorld::stop()
{
    for(size_t i=0;i<scripts_.size();++i)if(scripts_[i])
    {
        try {if(scene_ && clouds_ && input_) {ScriptContext context(*scene_,*clouds_,physics_,*input_,static_cast<int>(i));scripts_[i]->onStop(context);}}catch(...) {}
        scripts_[i].reset();
    }
    if(scene_)scene_->clearAnimationMotion();
    triggerInside_.fill(false);hasTriggers_=checkpointActive_=false;
    pickupCount_=collectedPickups_=0;checkpointPosition_={};
    scene_=nullptr;clouds_=nullptr;input_=nullptr;
}

bool SceneWorld::camera(Camera& result,float dt,bool snap) const
{
    if(!scene_)return false;
    for(int i=0;i<scene_->count();++i)if(scene_->at(i).type==SceneEditor::Type::Camera && scene_->visible(scene_->at(i)))
    {
        const auto& camera=scene_->at(i);
        const double time=clouds_->time();
        if(camera.cameraFollow.enabled)
        {
            const int target=camera.parent>=0?camera.parent:playerIndex(*scene_);
            Vec3 focus;
            if(target>=0 && scene_->position(scene_->at(target),*clouds_,time,focus))
            {
                const Camera::FollowTarget follow{focus,camera.editorId,scene_->at(target).editorId,i,target,camera.yaw,camera.pitch};
                result.followThirdPerson(camera.cameraFollow,follow,physics_,time,dt,snap);
                return true;
            }
        }
        Vec3 position;if(!scene_->position(camera,*clouds_,time,position))continue;
        auto forward=scene_->transformVector(camera,{0,0,1});const float length=std::sqrt(forward.x*forward.x+forward.y*forward.y+forward.z*forward.z);
        forward={forward.x/length,forward.y/length,forward.z/length};
        // Camera nhìn thẳng đứng cần một độ lệch nhỏ vì renderer dùng trục lên Y.
        if(std::abs(forward.y)>1-Config::Studio::GIZMO_EPSILON)forward.z=Config::Studio::GIZMO_EPSILON;
        result.setView(position,{position.x+forward.x,position.y+forward.y,position.z+forward.z});return true;
    }
    result.clearThirdPerson();
    return false;
}
