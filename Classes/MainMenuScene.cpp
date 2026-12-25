#include "MainMenuScene.h"

#include "HelloWorldScene.h"
cocos2d::Scene* MainMenuScene::CreateScene(GameSession*) {
  return HelloWorld::createScene();
}
