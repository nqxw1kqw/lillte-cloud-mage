#pragma once
#include "SceneEditor.h"
#include "ScenePhysics.h"

class Input;
class CloudField;

// Hành vi chỉ sửa bản cảnh đang chạy, không ghi ngược vào tệp editor.
class ScriptContext
{
public:
    ScriptContext(SceneEditor& scene,const CloudField& clouds,ScenePhysics& physics,const Input& input,int self,
        ScenePhysics::Motion* tracked=nullptr,const Camera* movementCamera=nullptr)
        : scene_(scene),clouds_(clouds),physics_(physics),input_(input),self_(self),tracked_(tracked),movementCamera_(movementCamera) {}
    const SceneEditor::Object& object() const { return scene_.at(self_); }
    const Input& input() const { return input_; }
    const Vec3& parameters() const { return object().behaviour.values; }
    float rate() const { return object().behaviour.rate; }
    Vec3 localPosition() const { return object().offset; }
    Vec3 rotation() const { return {object().pitch,object().yaw,object().roll}; }
    Vec3 worldPosition() const;
    Vec3 moveDirection() const;
    bool setLocalPosition(Vec3 position);
    bool setRotation(Vec3 degrees);
    bool setScale(float scale);
    void setVisible(bool visible) {scene_.runtimeObject(self_).visible=visible;}
    void setAnimationMotion(SceneEditor::AnimationState state) {scene_.setAnimationMotion(self_,state);}
    ScenePhysics::Motion move(Vec3 displacement);
private:
    SceneEditor& scene_;
    const CloudField& clouds_;
    ScenePhysics& physics_;
    const Input& input_;
    int self_;
    ScenePhysics::Motion* tracked_;
    const Camera* movementCamera_;
};

class Script
{
public:
    virtual ~Script()=default;
    virtual void onStart(ScriptContext&) {}
    virtual void onUpdate(ScriptContext&,float dt)=0;
    virtual void onStop(ScriptContext&) {}
    virtual void onTriggerEnter(ScriptContext&,int /*actor*/) {}
    virtual void onTriggerExit(ScriptContext&,int /*actor*/) {}
};
