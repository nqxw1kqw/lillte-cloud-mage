#include "GameScene.h"
#include "DxLib.h"

void GameScene::Init()
{
	m_game.Init();
}

void GameScene::Update(float dt)
{
    m_game.Update(dt);

    if (m_game.IsGameOver())
    {
        m_isFinished = true;
        m_nextScene = SceneID::Title;
    }
}

void GameScene::Draw()
{
	m_game.Render();
}
