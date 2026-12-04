#include "Script.h"
#include "ScriptRegistry.h"
#include "Cloud.h"
#include "Input.h"
#include <algorithm>
#include <cmath>

namespace
{
    bool finite(Vec3 v) {return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}

    class Spin final : public Script
    {
        void onUpdate(ScriptContext& context,float dt) override
        {
            const auto r=context.rotation(),speed=context.parameters();const float delta=dt*context.rate();
            context.setRotation({r.x+speed.x*delta,r.y+speed.y*delta,r.z+speed.z*delta});
        }
    };

    class Bob final : public Script
    {
        void onStart(ScriptContext& context) override {initial_=context.localPosition();}
        void onUpdate(ScriptContext& context,float dt) override
        {
            time_+=dt;const float phase=std::sin(time_*context.rate());const auto amplitude=context.parameters();
            context.setLocalPosition({initial_.x+amplitude.x*phase,initial_.y+amplitude.y*phase,initial_.z+amplitude.z*phase});
        }
        Vec3 initial_{};float time_=0;
    };

    class CharacterController final : public Script
    {
        void onStart(ScriptContext& context) override
        {
            velocity_=0;grounded_=false;
            context.setAnimationMotion(SceneEditor::AnimationState::Idle);
        }
        void onUpdate(ScriptContext& context,float dt) override
        {
            const auto settings=context.parameters();const auto& input=context.input();
            const auto direction=context.moveDirection();
            float x=direction.x,z=direction.z;const float length=std::hypot(x,z);
            if(length>1) {x/=length;z/=length;}
            if(grounded_ && input.spacePressed())velocity_=std::abs(settings.z);
            velocity_-=std::abs(settings.y)*dt;
            const bool animate=context.object().animator.enabled;
            const auto before=animate?context.worldPosition():Vec3{};
            const auto motion=context.move({x*settings.x*dt,velocity_*dt,z*settings.x*dt});
            grounded_=motion.floor<-1;if(grounded_ || (motion.hit && motion.normal.y<0))velocity_=0;
            if(animate)
            {
                using State=SceneEditor::AnimationState;
                const bool moving=dt>0 && std::hypot(motion.position.x-before.x,motion.position.z-before.z)>dt*Config::Editor::ANIMATOR_MOVE_SPEED;
                context.setAnimationMotion(grounded_?(moving?State::Move:State::Idle):(velocity_>0?State::Jump:State::Fall));
            }
        }
        float velocity_=0;bool grounded_=false;
    };
}

Vec3 ScriptContext::worldPosition() const
{
    Vec3 result;scene_.position(object(),clouds_,clouds_.time(),result);return result;
}

Vec3 ScriptContext::moveDirection() const
{
    return movementCamera_?movementCamera_->worldDirection(input_.moveX(),input_.moveZ()):Vec3{input_.moveX(),0,input_.moveZ()};
}

bool ScriptContext::setLocalPosition(Vec3 value)
{
    if(!finite(value))return false;
    const float limit=Config::Editor::MAX_OFFSET;
    value={std::clamp(value.x,-limit,limit),std::clamp(value.y,-limit,limit),std::clamp(value.z,-limit,limit)};
    scene_.runtimeObject(self_).offset=value;return true;
}

bool ScriptContext::setRotation(Vec3 value)
{
    if(!finite(value))return false;
    auto& target=scene_.runtimeObject(self_);target.pitch=std::remainder(value.x,360.0f);target.yaw=std::remainder(value.y,360.0f);target.roll=std::remainder(value.z,360.0f);return true;
}

bool ScriptContext::setScale(float value)
{
    if(!std::isfinite(value))return false;
    float minimum=Config::Editor::MIN_SCALE,maximum=Config::Editor::MAX_SCALE;
    for(int i=0;i<scene_.count();++i)
    {
        int ancestor=i;while(ancestor>=0 && ancestor!=self_)ancestor=scene_.at(ancestor).parent;
        if(ancestor!=self_)continue;
        const float relative=scene_.worldScale(scene_.at(i))/object().scale;
        minimum=std::max(minimum,Config::Editor::MIN_WORLD_SCALE/relative);maximum=std::min(maximum,Config::Editor::MAX_WORLD_SCALE/relative);
    }
    if(minimum>maximum)return false;
    scene_.runtimeObject(self_).scale=std::clamp(value,minimum,maximum);return true;
}

ScenePhysics::Motion ScriptContext::move(Vec3 displacement)
{
    const auto from=worldPosition();if(!finite(displacement)) {ScenePhysics::Motion result;result.position=from;return result;}
    const Vec3 to{from.x+displacement.x,from.y+displacement.y,from.z+displacement.z};
    auto result=physics_.move(from,to,clouds_.time(),clouds_.time(),self_);
    if(tracked_)*tracked_=result;
    Vec3 delta{result.position.x-from.x,result.position.y-from.y,result.position.z-from.z};
    if(object().parent>=0)
    {
        const auto& parent=scene_.at(object().parent);const auto x=scene_.transformVector(parent,{1,0,0}),y=scene_.transformVector(parent,{0,1,0}),z=scene_.transformVector(parent,{0,0,1});
        const float square=scene_.worldScale(parent)*scene_.worldScale(parent);
        delta={(delta.x*x.x+delta.y*x.y+delta.z*x.z)/square,(delta.x*y.x+delta.y*y.y+delta.z*y.z)/square,(delta.x*z.x+delta.y*z.y+delta.z*z.z)/square};
    }
    const auto local=localPosition();setLocalPosition({local.x+delta.x,local.y+delta.y,local.z+delta.z});return result;
}

void registerEngineScripts(ScriptRegistry& registry)
{
    registry.add<Spin>(L"Spin",{0,Config::Editor::DEFAULT_SPIN_SPEED,0},Config::Editor::DEFAULT_SCRIPT_RATE,L"src/Script.cpp");
    registry.add<Bob>(L"Bob",{0,1,0},Config::Editor::DEFAULT_SCRIPT_RATE,L"src/Script.cpp");
    registry.add<CharacterController>(L"CharacterController",{Config::Editor::CONTROLLER_SPEED,Config::Editor::CONTROLLER_GRAVITY,Config::Editor::CONTROLLER_JUMP},Config::Editor::DEFAULT_SCRIPT_RATE,L"src/Script.cpp");
}
