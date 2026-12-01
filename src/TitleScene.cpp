#include "TitleScene.h"
#include "DxLib.h"

void TitleScene::Init()
{
	m_isFinished = false;

	DxLib::SetBackgroundColor(255, 0, 0);
}

void TitleScene::Update(float dt)
{








	if (CheckHitKey(KEY_INPUT_SPACE))
	{
		m_isFinished = true;
		m_nextScene = SceneID::Game;
	}
}

void TitleScene::Draw()
{
}
