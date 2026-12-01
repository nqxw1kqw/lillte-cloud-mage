#pragma once

#include <memory>
#include "SceneBase.h"
#include "Scene.h"

class SceneBase;

enum class SceneID;

class SceneManager
{
public:

    void ChangeScene(SceneID next);

    bool Init();
    void Update(float dt);
    void Draw();

private:

    std::unique_ptr<SceneBase> m_scene;
};