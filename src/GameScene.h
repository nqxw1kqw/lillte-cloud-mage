#pragma once
#include "SceneBase.h"
#include "Game.h"

class GameScene : public SceneBase
{
public:
	void Init()override;
	void Update(float dt)override;
	void Draw()override;
private:
	Game m_game;
};