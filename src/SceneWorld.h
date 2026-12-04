#pragma once
#include "ScriptRegistry.h"
#include "Camera.h"
#include <string>

class SceneWorld
{
public:
    struct Transition { int scene=-1,spawn=0; };
    ~SceneWorld();
    void capture(const SceneEditor& scene);
    void restore(SceneEditor& scene) const;
    bool validate(const SceneEditor& scene);
    bool start(SceneEditor& scene,const CloudField& clouds,const Input& input);
    bool update(float dt,Transition* transition=nullptr,const Camera* movementCamera=nullptr);
    bool placePlayer(SceneEditor& scene,const CloudField& clouds,int spawn) const;
    bool respawnAtCheckpoint(Camera* view=nullptr);
    int collectedPickups() const {return collectedPickups_;}
    int pickupCount() const {return pickupCount_;}
    bool checkpointActive() const {return checkpointActive_;}
    bool hasTriggers() const {return hasTriggers_;}
    void stop();
    bool camera(Camera& result,float dt=0,bool snap=false) const;
    const wchar_t* error() const { return error_.c_str(); }
    const ScriptRegistry& registry() const { return registry_; }
private:
    int playerIndex(const SceneEditor& scene) const;
    void updateTriggers(int actor,Vec3 from,Vec3 to,const ScenePhysics::Motion& motion);
    ScriptRegistry registry_;
    std::unique_ptr<SceneEditor> initial_;
    std::array<std::unique_ptr<Script>,Config::Editor::MAX_OBJECTS> scripts_{};
    SceneEditor* scene_=nullptr;
    const CloudField* clouds_=nullptr;
    const Input* input_=nullptr;
    ScenePhysics physics_;
    std::array<bool,Config::Editor::MAX_OBJECTS> triggerInside_{};
    bool hasTriggers_=false,checkpointActive_=false;
    int pickupCount_=0,collectedPickups_=0;
    Vec3 checkpointPosition_{};
    unsigned long long revision_=0;
    std::wstring error_;
};
