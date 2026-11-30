#include "SceneWorld.h"
#include "Cloud.h"
#include <algorithm>
#include <cmath>
#include <exception>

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
    scene_=&scene;clouds_=&clouds;input_=&input;revision_=scene.revision();physics_.bind(scene,clouds);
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

bool SceneWorld::update(float dt)
{
    if(!scene_ || !std::isfinite(dt))return false;
    if(scene_->revision()!=revision_)
    {
        auto* scene=scene_;const auto* clouds=clouds_;const auto* input=input_;
        if(!start(*scene,*clouds,*input))return false;
    }
    dt=std::clamp(dt,0.0f,Config::MAX_DT);
    try
    {
        for(int i=0;i<scene_->count();++i)if(scripts_[static_cast<size_t>(i)] && scene_->visible(scene_->at(i)) && scene_->at(i).behaviour.enabled)
        {
            ScriptContext context(*scene_,*clouds_,physics_,*input_,i);scripts_[static_cast<size_t>(i)]->onUpdate(context,dt);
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
    scene_=nullptr;clouds_=nullptr;input_=nullptr;
}

bool SceneWorld::camera(Camera& result) const
{
    if(!scene_)return false;
    for(int i=0;i<scene_->count();++i)if(scene_->at(i).type==SceneEditor::Type::Camera && scene_->visible(scene_->at(i)))
    {
        Vec3 position;if(!scene_->position(scene_->at(i),*clouds_,clouds_->time(),position))continue;
        auto forward=scene_->transformVector(scene_->at(i),{0,0,1});const float length=std::sqrt(forward.x*forward.x+forward.y*forward.y+forward.z*forward.z);
        forward={forward.x/length,forward.y/length,forward.z/length};
        // Camera nhìn thẳng đứng cần một độ lệch nhỏ vì renderer dùng trục lên Y.
        if(std::abs(forward.y)>1-Config::Studio::GIZMO_EPSILON)forward.z=Config::Studio::GIZMO_EPSILON;
        result.setView(position,{position.x+forward.x,position.y+forward.y,position.z+forward.z});return true;
    }
    return false;
}
