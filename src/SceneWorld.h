#pragma once
#include "ScriptRegistry.h"
#include "Camera.h"
#include <string>

class SceneWorld
{
public:
    ~SceneWorld();
    void capture(const SceneEditor& scene);
    void restore(SceneEditor& scene) const;
    bool validate(const SceneEditor& scene);
    bool start(SceneEditor& scene,const CloudField& clouds,const Input& input);
    bool update(float dt);
    void stop();
    bool camera(Camera& result) const;
    const wchar_t* error() const { return error_.c_str(); }
    const ScriptRegistry& registry() const { return registry_; }
private:
    ScriptRegistry registry_;
    std::unique_ptr<SceneEditor> initial_;
    std::array<std::unique_ptr<Script>,Config::Editor::MAX_OBJECTS> scripts_{};
    SceneEditor* scene_=nullptr;
    const CloudField* clouds_=nullptr;
    const Input* input_=nullptr;
    ScenePhysics physics_;
    unsigned long long revision_=0;
    std::wstring error_;
};
