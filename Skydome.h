#pragma once
#include "KamataEngine.h"


class Skydome {
public:
	void Initialize(KamataEngine::Model* model);
	void Update();
	void Draw(KamataEngine::Camera& camera);
	// 空の色（洞窟では黒にして、マップの外を真っ暗にする）
	void SetColor(const KamataEngine::Vector4& color) { color_.SetColor(color); }

private:
	KamataEngine::WorldTransform worldTransform_;
	KamataEngine::Model* model_ = nullptr;
	KamataEngine::ObjectColor color_;
};