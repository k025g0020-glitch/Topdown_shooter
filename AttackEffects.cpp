#define NOMINMAX
#include "AttackEffects.h"
#include "FireParticles.h"
#include "calc.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace KamataEngine;

namespace {
float RandomRange(float min, float max) {
	static std::mt19937 engine{std::random_device{}()};
	std::uniform_real_distribution<float> dist(min, max);
	return dist(engine);
}
} // namespace

void AttackEffects::Initialize(Model* flashModel, Camera* camera, FireParticles* particles, std::function<void(float, int32_t)> shake) {
	flashModel_ = flashModel;
	camera_ = camera;
	particles_ = particles;
	shake_ = shake;
	flashes_.clear();
}

AttackEffects::Effect& AttackEffects::AddEffect(std::list<Effect>& list, const Vector3& center, float maxSize, int32_t life, const Vector4& color) {
	Effect& effect = list.emplace_back();
	effect.worldTransform.Initialize();
	effect.color.Initialize();
	effect.color.SetColor(color);
	effect.center = center;
	effect.baseColor = color;
	effect.maxSize = maxSize;
	effect.timer = 0;
	effect.life = std::max(1, life);
	effect.worldTransform.matWorld_ = calc::MakeAffineMatrix({0.01f, 0.01f, 0.01f}, {0.0f, 0.0f, 0.0f}, center);
	effect.worldTransform.TransferMatrix();
	return effect;
}

void AttackEffects::SpawnFlash(const Vector3& center, float maxScale, int32_t life, const Vector4& color) {
	if (!flashModel_) {
		return;
	}
	AddEffect(flashes_, center, maxScale, life, color);
}

void AttackEffects::Burst(const Vector3& center, int32_t count, float speed, float upSpeed, int32_t life, float size) {
	if (!particles_) {
		return;
	}
	// 小さく細かい火の粉をたくさん出す（速さと寿命も少しずつばらつかせる）
	const int32_t total = static_cast<int32_t>(static_cast<float>(count) * kBurstDensity);
	const float fineSize = size * kBurstFineness;
	for (int32_t i = 0; i < total; ++i) {
		float angle = RandomRange(0.0f, 2.0f * std::numbers::pi_v<float>);
		float s = speed * RandomRange(0.3f, 1.1f);
		Vector3 velocity = {std::sin(angle) * s, upSpeed * RandomRange(0.2f, 1.2f), std::cos(angle) * s};
		int32_t particleLife = static_cast<int32_t>(static_cast<float>(life) * RandomRange(0.6f, 1.2f));
		particles_->Emit(center, velocity, particleLife, fineSize * RandomRange(0.5f, 1.0f), 0.01f);
	}
}

void AttackEffects::Emit(const Vector3& position, const Vector3& velocity, int32_t life, float startScale, float endScale) {
	if (particles_) {
		particles_->Emit(position, velocity, life, startScale, endScale);
	}
}

void AttackEffects::Shake(float power, int32_t frames) {
	if (shake_) {
		shake_(power, frames);
	}
}

void AttackEffects::Update() {
	// 閃光：一気にふくらんで、しぼみながら暗くなる
	for (Effect& flash : flashes_) {
		++flash.timer;
		float t = static_cast<float>(flash.timer) / static_cast<float>(flash.life);
		float scale = flash.maxSize * (t < 0.3f ? t / 0.3f : 1.0f - 0.6f * (t - 0.3f) / 0.7f);
		float fade = 1.0f - t * t;
		flash.color.SetColor({flash.baseColor.x * fade, flash.baseColor.y * fade, flash.baseColor.z * fade, 1.0f});
		flash.worldTransform.matWorld_ = calc::MakeAffineMatrix({scale, scale, scale}, {0.0f, t * 3.0f, 0.0f}, flash.center);
		flash.worldTransform.TransferMatrix();
	}
	flashes_.remove_if([](const Effect& effect) { return effect.timer >= effect.life; });
}

void AttackEffects::Draw() {
	for (Effect& flash : flashes_) {
		flashModel_->Draw(flash.worldTransform, *camera_, &flash.color);
	}
}
