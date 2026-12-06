#include "PlayerBullet.h"
#include "AttackEffects.h"
#include "MapChipField.h"
#include "SoundManager.h"
#include "calc.h"
#include <cassert>
#include <cmath>

using namespace KamataEngine;

void PlayerBullet::Initialize(Model* model, Camera* camera, MapChipField* mapChipField, const Vector3& position, const Vector3& velocity) {
	assert(model);
	assert(mapChipField);

	model_ = model;
	camera_ = camera;
	mapChipField_ = mapChipField;
	velocity_ = velocity;

	worldTransform_.Initialize();
	worldTransform_.translation_ = position;
	worldTransform_.scale_ = {kScale, kScale, kScale};
	// 飛ぶ方向へ向ける（モデルの先端は +Z）
	worldTransform_.rotation_.y = std::atan2(velocity.x, velocity.z);

	objectColor_.Initialize();
	objectColor_.SetColor({1.0f, 1.0f, 1.0f, 1.0f});
}

void PlayerBullet::Update() {
	// 移動
	worldTransform_.translation_ = calc::Add(worldTransform_.translation_, velocity_);

	// 炎のゆらめき：太さと長さを少しずつずらして変え、明るさも揺らす（1 より大きいと光って見える）
	++frameCount_;
	float flicker = std::sin(static_cast<float>(frameCount_) * 0.9f);
	float flicker2 = std::sin(static_cast<float>(frameCount_) * 1.7f + 1.0f);
	worldTransform_.scale_ = {kScale * (1.0f + 0.08f * flicker), kScale * (1.0f + 0.08f * flicker), kScale * (1.0f + 0.12f * flicker2)};
	float brightness = 1.3f + 0.2f * flicker2;
	objectColor_.SetColor({brightness, brightness, brightness, 1.0f});

	// 壁ブロックに入ったら消える
	MapChipField::IndexSet index = mapChipField_->GetMapChipIndexByPosition(worldTransform_.translation_);
	if (mapChipField_->GetMapChipTypeByIndex(index.x, index.y) == MapChipType::kBlock) {
		isDead_ = true;
		SpawnHitEffect(false);
	}

	// 寿命が尽きたら消える
	if (--deathTimer_ <= 0) {
		isDead_ = true;
	}

	worldTransform_.matWorld_ = calc::MakeAffineMatrix(worldTransform_.scale_, worldTransform_.rotation_, worldTransform_.translation_);
	worldTransform_.TransferMatrix();
}

void PlayerBullet::Draw() { model_->Draw(worldTransform_, *camera_, &objectColor_); }

Vector3 PlayerBullet::GetWorldPosition() const {
	return {worldTransform_.matWorld_.m[3][0], worldTransform_.matWorld_.m[3][1], worldTransform_.matWorld_.m[3][2]};
}

AABB PlayerBullet::GetAABB() const {
	Vector3 worldPos = GetWorldPosition();
	AABB aabb;
	aabb.min = {worldPos.x - kSize / 2.0f, worldPos.y - kSize / 2.0f, worldPos.z - kSize / 2.0f};
	aabb.max = {worldPos.x + kSize / 2.0f, worldPos.y + kSize / 2.0f, worldPos.z + kSize / 2.0f};
	return aabb;
}

void PlayerBullet::OnCollision() {
	if (isDead_) {
		return;
	}
	isDead_ = true;
	SpawnHitEffect(true);
	SoundManager::GetInstance()->PlaySe(Se::kHit);
}

void PlayerBullet::SpawnHitEffect(bool hitEnemy) {
	if (!effects_) {
		return;
	}
	// 当たった所で小さな閃光と、火花が飛び散る（敵に当たったときは、飛んできた向きに多めに飛ぶ）
	Vector3 position = worldTransform_.translation_;
	effects_->SpawnFlash(position, hitEnemy ? 0.7f : 0.45f, 8, AttackEffects::kSparkColor);
	int32_t count = hitEnemy ? 8 : 5;
	effects_->Burst(position, count, 0.08f, 0.06f, 14, 0.22f);
	if (hitEnemy) {
		for (int32_t i = 0; i < 4; ++i) {
			float spread = (static_cast<float>(i) - 1.5f) * 0.25f;
			Vector3 velocity = {velocity_.x * 0.35f + velocity_.z * spread * 0.3f, 0.03f, velocity_.z * 0.35f - velocity_.x * spread * 0.3f};
			// 小さな火の粉を少しずつずらして重ねる
			for (int32_t k = 0; k < 3; ++k) {
				float rate = 0.7f + 0.15f * static_cast<float>(k);
				effects_->Emit(position, {velocity.x * rate, velocity.y * rate, velocity.z * rate}, 10 + k * 2, 0.12f, 0.01f);
			}
		}
	}
}
