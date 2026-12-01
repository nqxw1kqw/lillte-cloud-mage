#pragma once
#include "Scene.h"


class SceneBase
{
public:

    virtual ~SceneBase() = default;

    virtual void Init() {}
    virtual void Update(float dt) = 0;
    virtual void Draw() = 0;

    bool IsFinished() const
    {
        return m_isFinished;
    }

    SceneID GetNextScene() const
    {
        return m_nextScene;
    }

protected:

    bool m_isFinished = false;
    SceneID m_nextScene = SceneID::Title;
};