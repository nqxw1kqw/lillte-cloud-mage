#include "SceneManager.h"
#include "TitleScene.h"
#include "GameScene.h"

void SceneManager::ChangeScene(SceneID next)
{

	switch (next)
	{
	case SceneID::Title:
		m_scene = std::make_unique<TitleScene>();
		break;
	case SceneID::Game:
		m_scene = std::make_unique<GameScene>();

		break;
	case SceneID::Tutorial:
		//m_scene = std::make_unique<SceneBase>();

		break;
	case SceneID::Option:
		//m_scene = std::make_unique<SceneBase>();

		break;
	default:
		break;
	}

	if (m_scene)
	{
		m_scene->Init();
	}

}

bool SceneManager::Init()
{
	ChangeScene(SceneID::Title);

	return true;
}

void SceneManager::Update(float dt)
{
	if (m_scene)
	{
		m_scene->Update(dt);

		if (m_scene->IsFinished())
		{
			ChangeScene(
				m_scene->GetNextScene()
			);
		}
	}
}

void SceneManager::Draw()
{
	if (m_scene)
	{
		m_scene->Draw();
	}

}
