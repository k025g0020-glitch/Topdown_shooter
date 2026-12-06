#include "Fireball.h"
#include "Enemy.h"
#include "AttackEffects.h"
#include "MapChipField.h"
#include "SoundManager.h"
#include "calc.h"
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

void Fireball::Initialize(Model* model, Camera* camera, MapChipField* mapChipField, const std::list<Enemy*>* enemies, const Vector3& position, const Vector3& direction) {
	model_ = model;
	camera_ = camera;
	mapChipField_ = mapChipField;
	enemies_ = enemies;

	worldTransform_.Initialize();
	worldTransform_.translation_ = position;
	worldTransform_.scale_ = {kScale, kScale, kScale};

	objectColor_.Initialize();
	objectColor_.SetColor({1.3f, 1.2f, 1.1f, 1.0f});

	velocity_ = calc::Multiply(kSpeed, direction);

	// 出した瞬間の行列を決めておく（最初の Update より先に描かれても、正しい位置に出るように）
	worldTransform_.matWorld_ = calc::MakeAffineMatrix(worldTransform_.scale_, worldTransform_.rotation_, worldTransform_.translation_);
	worldTransform_.TransferMatrix();
}

void Fireball::Update() {
	if (isDead_) {
		return;
	}

	// 移動
	worldTransform_.translation_ = calc::Add(worldTransform_.translation_, velocity_);
	// 回転させて燃えている感じを出す。大きさと明るさも脈打たせる
	worldTransform_.rotation_ = calc::Add(worldTransform_.rotation_, {0.15f, 0.2f, 0.1f});
	++frameCount_;
	float pulse = std::sin(static_cast<float>(frameCount_) * 0.6f);
	float scale = kScale * (1.0f + 0.12f * pulse);
	worldTransform_.scale_ = {scale, scale, scale};
	// モデルに炎の色が付いているので、明るさだけ変える（1 より大きいと光って見える）
	objectColor_.SetColor({1.3f + 0.3f * pulse, 1.2f + 0.25f * pulse, 1.1f + 0.2f * pulse, 1.0f});

	// 小さく細かい火の粉で炎の尾を引く
	for (int i = 0; i < kTrailCount && effects_; ++i) {
		Vector3 offset = {RandomRange(-0.35f, 0.35f), RandomRange(-0.35f, 0.35f), RandomRange(-0.35f, 0.35f)};
		Vector3 velocity = calc::Add(calc::Multiply(RandomRange(-0.15f, -0.05f), velocity_), {RandomRange(-0.01f, 0.01f), RandomRange(0.0f, 0.02f), RandomRange(-0.01f, 0.01f)});
		effects_->Emit(calc::Add(worldTransform_.translation_, offset), velocity, static_cast<int32_t>(RandomRange(12.0f, 24.0f)), RandomRange(0.25f, 0.4f), 0.02f);
	}

	worldTransform_.matWorld_ = calc::MakeAffineMatrix(worldTransform_.scale_, worldTransform_.rotation_, worldTransform_.translation_);
	worldTransform_.TransferMatrix();

	// 壁に当たったら爆発
	MapChipField::IndexSet index = mapChipField_->GetMapChipIndexByPosition(worldTransform_.translation_);
	if (mapChipField_->GetMapChipTypeByIndex(index.x, index.y) == MapChipType::kBlock) {
		Explode();
		return;
	}

	// 敵に当たったら爆発
	const Vector3& pos = worldTransform_.translation_;
	AABB aabb = {{pos.x - kSize / 2.0f, pos.y - kSize / 2.0f, pos.z - kSize / 2.0f}, {pos.x + kSize / 2.0f, pos.y + kSize / 2.0f, pos.z + kSize / 2.0f}};
	for (Enemy* enemy : *enemies_) {
		if (!enemy->IsDead() && calc::IsCollision(aabb, enemy->GetAABB())) {
			Explode();
			return;
		}
	}

	// 射程切れでも爆発
	if (--lifeTimer_ <= 0) {
		Explode();
	}
}

void Fireball::Explode() {
	isDead_ = true;
	SoundManager::GetInstance()->PlaySe(Se::kExplosion);
	const Vector3& center = worldTransform_.translation_;

	// 爆発範囲内（XZ平面の距離）の敵にダメージ。自キャラは対象外
	for (Enemy* enemy : *enemies_) {
		if (enemy->IsDead()) {
			continue;
		}
		Vector3 diff = calc::Subtract(enemy->GetWorldPosition(), center);
		diff.y = 0.0f;
		if (calc::Length(diff) <= explosionRadius_) {
			enemy->TakeDamage(explosionDamage_);
		}
	}

	// 爆発の見た目：全方向に炎を飛び散らせる（爆発範囲が広いほど遠くまで・多く）
	const float sizeRate = explosionRadius_ / kDefaultExplosionRadius;
	// 大きな閃光が光って、画面が揺れる
	if (effects_) {
		effects_->SpawnFlash(center, 1.6f * sizeRate, 14, AttackEffects::kFlashColor);
		effects_->SpawnFlash(center, 0.9f * sizeRate, 8, AttackEffects::kSparkColor);
		effects_->Shake(0.22f * sizeRate, 12);
	}
	// 小さく細かい火の粉をたくさん飛び散らせる（速さ・大きさ・寿命をばらつかせ、もこもこした爆炎に見せる）
	const int kNumBurst = effects_ ? static_cast<int>(static_cast<float>(kExplosionParticleCount) * sizeRate) : 0;
	for (int i = 0; i < kNumBurst; ++i) {
		float angle = RandomRange(0.0f, 2.0f * std::numbers::pi_v<float>);
		float speed = RandomRange(0.03f, 0.28f) * sizeRate;
		Vector3 velocity = {std::cos(angle) * speed, RandomRange(0.0f, 0.16f), std::sin(angle) * speed};
		effects_->Emit(center, velocity, static_cast<int32_t>(RandomRange(18.0f, 36.0f)), RandomRange(0.45f, 0.7f), 0.03f);
	}
}

void Fireball::Draw() {
	if (!isDead_) {
		model_->Draw(worldTransform_, *camera_, &objectColor_);
	}
}
