#include "Skydome.h"

using namespace KamataEngine;


void Skydome::Initialize(KamataEngine::Model* model) {
	model_ = model;
	worldTransform_.Initialize();
	color_.Initialize();
	color_.SetColor({1.0f, 1.0f, 1.0f, 1.0f});
}

void Skydome::Update() {
	worldTransform_.TransferMatrix();
}

void Skydome::Draw(KamataEngine::Camera& camera) { 
if (model_) {
		model_->Draw(worldTransform_, camera, &color_);
	}
}