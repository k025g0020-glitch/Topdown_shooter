// ボスの行動（Enemy クラスのうち、ボス専用の部分）
#define NOMINMAX
#include <algorithm>
#include <cmath>
#include <numbers>

#include "Enemy.h"
#include "FireParticles.h"
#include "MapChipField.h"
#include "Player.h"
#include "SoundManager.h"
#include "calc.h"

using namespace KamataEngine;

namespace {
// 0→1 をなめらかにつなぐ（始めと終わりがゆっくり）
float SmoothStep(float t) {
	t = std::clamp(t, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}
} // namespace

void Enemy::StartBossBattle() {
	if (type_ != Type::kBoss || bossState_ != BossState::kSleep) {
		return;
	}
	isAggro_ = true;
	bossState_ = BossState::kWake;
	bossTimer_ = kBossWakeTime;

	// 目を覚まして吠える：地面が揺れ、火の粉が舞い上がる
	BossShake(0.5f, 45);
	SoundManager::GetInstance()->PlaySe(Se::kBossRoar);
	EmitBossBurst(GetBossPoint(0.6f), 24, 0.12f, 0.05f, 40, 0.5f);
}

void Enemy::ThinkBoss() {
	Vector3 desiredVelocity = {};

	// 自キャラへの方向（XZ平面）
	Vector3 dirToPlayer = {};
	bool hasTarget = player_ && !player_->IsDead();
	if (hasTarget) {
		Vector3 toPlayer = calc::Subtract(player_->GetTranslation(), worldTransform_.translation_);
		toPlayer.y = 0.0f;
		if (calc::Length(toPlayer) > 0.001f) {
			dirToPlayer = calc::Normalize(toPlayer);
		}
	}
	const float kTwoPi = 2.0f * std::numbers::pi_v<float>;
	const float angleToPlayer = std::atan2(dirToPlayer.x, dirToPlayer.z);

	switch (bossState_) {
	case BossState::kSleep:
		// ボス戦開始まで何もしない
		break;

	case BossState::kWake:
		targetRotationY_ = angleToPlayer;
		if (--bossTimer_ <= 0) {
			EndBossAction();
		}
		break;

	case BossState::kChase:
		// ゆっくり追いかけ、時間が来たら次の攻撃へ
		desiredVelocity = calc::Multiply(param_.speed, dirToPlayer);
		targetRotationY_ = angleToPlayer;
		if (--bossTimer_ <= 0) {
			StartNextBossAction();
		}
		break;

	case BossState::kCharge:
		// 止まって自キャラの方を向きながら溜める
		targetRotationY_ = angleToPlayer;
		if (--bossTimer_ <= 0) {
			bossState_ = bossPendingAction_;
			bossVolleyCount_ = 0;
			bossTimer_ = 0;
			if (bossState_ == BossState::kDash) {
				// 溜め終わりの瞬間に向いている方向へ突進する
				bossDashDirection_ = GetFacingDirection();
				bossTimer_ = kBossDashTime;
				lastHitWall_ = false;
				BossShake(0.2f, 8);
				EmitBossBurst(GetBossPoint(0.0f), 12, 0.08f, 0.03f, 25, 0.4f);
			}
		}
		break;

	case BossState::kRadial:
		// 全方位に弾をばらまく（撃つたびに角度を半分ずらして、すき間を変える）
		if (--bossTimer_ <= 0) {
			int32_t numBullets = IsBossPhase2() ? kBossRadialBulletsPhase2 : kBossRadialBullets;
			float step = kTwoPi / static_cast<float>(numBullets);
			float offset = (bossVolleyCount_ % 2 == 0) ? 0.0f : step / 2.0f;
			for (int32_t i = 0; i < numBullets; ++i) {
				float angle = offset + step * static_cast<float>(i);
				FireBullet({std::sin(angle), 0.0f, std::cos(angle)}, kBossBulletSpeed);
			}
			bossTimer_ = kBossRadialInterval;
			// 両腕を振り下ろして地面をたたき、火の粉と一緒に弾が広がる
			bossPose_.armX[0] = bossPose_.armX[1] = -0.2f;
			bossPose_.armZ[0] = bossPose_.armZ[1] = 0.7f;
			bossPose_.lean = 0.25f;
			bossPose_.crouch = 0.25f;
			EmitBossBurst(GetBossPoint(0.4f), 16, 0.14f, 0.02f, 30, 0.45f);
			BossShake(0.25f, 10);
			SoundManager::GetInstance()->PlaySe(Se::kRumble, 0.6f);
			if (++bossVolleyCount_ >= kBossRadialVolleys) {
				EndBossAction();
			}
		}
		break;

	case BossState::kFan:
		// 自キャラに向けて扇状に弾を撃つ
		targetRotationY_ = angleToPlayer;
		if (--bossTimer_ <= 0) {
			for (int32_t i = 0; i < kBossFanBullets; ++i) {
				float t = static_cast<float>(i) / static_cast<float>(kBossFanBullets - 1); // 0 → 1
				float angle = angleToPlayer - kBossFanSpread + 2.0f * kBossFanSpread * t;
				FireBullet({std::sin(angle), 0.0f, std::cos(angle)}, kBossBulletSpeed * 1.3f);
			}
			bossTimer_ = kBossFanInterval;
			{
				// 左右の腕で交互に、投げつけるように前へ突き出す
				size_t arm = static_cast<size_t>(bossVolleyCount_ % 2);
				bossPose_.armX[arm] = -1.5f;
				bossPose_.armZ[arm] = 0.1f;
				bossPose_.lean = 0.15f;
				Vector3 hand = GetBossHandPosition(arm);
				Vector3 forward = GetFacingDirection();
				if (bossFx_.particles) {
					for (int32_t i = 0; i < 8; ++i) {
						float spread = (static_cast<float>(i) - 3.5f) * 0.05f;
						Vector3 velocity = {forward.x * 0.15f + forward.z * spread, 0.01f, forward.z * 0.15f - forward.x * spread};
						bossFx_.particles->Emit(hand, velocity, 20, 0.4f, 0.05f);
					}
				}
				BossShake(0.1f, 6);
			}
			if (++bossVolleyCount_ >= kBossFanVolleys) {
				EndBossAction();
			}
		}
		break;

	case BossState::kDash:
		// 突進：速度を直接決める。壁に当たるか時間切れで止まり、すきができる
		velocity_ = calc::Multiply(kBossDashSpeed, bossDashDirection_);
		// 足元に火の粉を残しながら走る
		if (bossFx_.particles && animFrame_ % 2 == 0) {
			Vector3 feet = GetBossPoint(0.05f);
			bossFx_.particles->Emit(feet, {-bossDashDirection_.x * 0.03f, 0.03f, -bossDashDirection_.z * 0.03f}, 25, 0.5f, 0.05f);
		}
		if (--bossTimer_ <= 0 || lastHitWall_) {
			bossState_ = BossState::kStun;
			bossTimer_ = kBossStunTime;
			velocity_ = {};
			if (lastHitWall_) {
				// 壁に激突：大きく揺れ、ぶつかった所から火の粉
				BossShake(0.7f, 25);
				SoundManager::GetInstance()->PlaySe(Se::kRumble);
				EmitBossBurst(calc::Add(GetBossPoint(0.4f), calc::Multiply(width_ * 0.5f, bossDashDirection_)), 30, 0.12f, 0.06f, 35, 0.5f);
				// 激突の反動でのけぞってから、ふらつく
				bossPose_.lean = -0.4f;
			} else {
				BossShake(0.15f, 8);
			}
		}
		return;

	case BossState::kStun:
		if (--bossTimer_ <= 0) {
			EndBossAction();
		}
		break;

	case BossState::kSummon:
		// 周りに手下（群れ型）を呼び出す
		if (spawnCallback_) {
			for (int32_t i = 0; i < kBossSummonCount; ++i) {
				float angle = kTwoPi * static_cast<float>(i) / static_cast<float>(kBossSummonCount);
				Vector3 position = worldTransform_.translation_;
				position.x += std::sin(angle) * kBossSummonRadius;
				position.z += std::cos(angle) * kBossSummonRadius;
				spawnCallback_(Type::kSwarm, position);
				// 手下が出る場所に火の粉
				EmitBossBurst({position.x, -0.2f, position.z}, 10, 0.05f, 0.08f, 30, 0.4f);
			}
		}
		// 両腕を振り下ろして呼び出す
		bossPose_.armX[0] = bossPose_.armX[1] = -0.4f;
		bossPose_.armZ[0] = bossPose_.armZ[1] = 0.8f;
		bossPose_.crouch = 0.2f;
		BossShake(0.25f, 12);
		SoundManager::GetInstance()->PlaySe(Se::kRumble, 0.5f);
		EndBossAction();
		break;
	}

	// 目標速度へなめらかに近づける
	velocity_ = calc::Lerp(velocity_, desiredVelocity, kAccelRate);
	velocity_.y = 0.0f;
}

void Enemy::StartNextBossAction() {
	// 攻撃の順番（第2段階では手下の呼び出しが加わる）
	static const BossState kActionsPhase1[] = {BossState::kRadial, BossState::kFan, BossState::kDash};
	static const BossState kActionsPhase2[] = {BossState::kRadial, BossState::kSummon, BossState::kFan, BossState::kDash};

	if (IsBossPhase2()) {
		bossPendingAction_ = kActionsPhase2[bossActionIndex_ % std::size(kActionsPhase2)];
	} else {
		bossPendingAction_ = kActionsPhase1[bossActionIndex_ % std::size(kActionsPhase1)];
	}
	++bossActionIndex_;

	bossState_ = BossState::kCharge;
	bossChargeDuration_ = IsBossPhase2() ? kBossChargeTimePhase2 : kBossChargeTime;
	bossTimer_ = bossChargeDuration_;
}

void Enemy::EndBossAction() {
	bossState_ = BossState::kChase;
	bossTimer_ = IsBossPhase2() ? kBossChaseTimePhase2 : kBossChaseTime;
}

// ---------------------------------------------------------------------------
// ボスの攻撃演出
// ---------------------------------------------------------------------------

void Enemy::UpdateBossPose() {
	BossPose target;
	const float t = static_cast<float>(animFrame_);
	auto bothArms = [&target](float armX, float armZ) {
		target.armX[0] = target.armX[1] = armX;
		target.armZ[0] = target.armZ[1] = armZ;
	};

	// 溜めている間は、これから行う攻撃の構えをとる
	const bool isCharging = bossState_ == BossState::kCharge;
	const BossState poseState = isCharging ? bossPendingAction_ : bossState_;
	switch (poseState) {
	case BossState::kSleep:
		// うずくまって眠る（ゆっくり息をする）
		bothArms(-0.1f, 0.05f);
		target.lean = 0.3f + 0.03f * std::sin(t * 0.05f);
		target.crouch = 0.15f;
		break;
	case BossState::kWake:
		// 両腕を広げてのけぞり、吠える
		bothArms(-1.3f, 0.9f);
		target.lean = -0.3f;
		break;
	case BossState::kRadial:
		// 両腕を頭の上に振り上げる
		bothArms(-2.7f, 0.35f);
		target.lean = -0.15f;
		break;
	case BossState::kFan:
		// 右腕を後ろへ引き、左腕で狙いをつける
		target.armX[0] = 0.9f;
		target.armZ[0] = 0.25f;
		target.armX[1] = -0.7f;
		target.armZ[1] = 0.15f;
		target.lean = -0.1f;
		break;
	case BossState::kDash:
		// 頭を下げて角を前に向け、腕を後ろへ引く（溜め中は低く身構える）
		bothArms(0.8f, 0.3f);
		target.lean = isCharging ? 0.55f : 0.6f;
		target.crouch = isCharging ? 0.3f : 0.1f;
		break;
	case BossState::kStun:
		// ふらふらとうなだれる（攻撃のチャンス）
		bothArms(-0.3f, 0.1f);
		target.lean = 0.5f + 0.08f * std::sin(t * 0.15f);
		target.crouch = 0.35f;
		break;
	case BossState::kSummon:
		// 両腕を大きく広げて掲げる
		bothArms(-1.7f, 0.9f);
		target.lean = -0.2f;
		break;
	default:
		break;
	}
	// 溜めが進むほど、力をためて腕が震える
	if (isCharging) {
		float shiver = 0.05f * std::sin(t * 1.3f) * std::max(0.0f, GetChargeRatio());
		target.armX[0] += shiver;
		target.armX[1] -= shiver;
	}

	// 少しずつ近づける
	for (size_t i = 0; i < 2; ++i) {
		bossPose_.armX[i] += (target.armX[i] - bossPose_.armX[i]) * kBossPoseRate;
		bossPose_.armZ[i] += (target.armZ[i] - bossPose_.armZ[i]) * kBossPoseRate;
	}
	bossPose_.lean += (target.lean - bossPose_.lean) * kBossPoseRate;
	bossPose_.crouch += (target.crouch - bossPose_.crouch) * kBossPoseRate;
}

void Enemy::UpdateBossFx() {
	const float frame = static_cast<float>(animFrame_);
	FireParticles* particles = bossFx_.particles;
	if (!particles) {
		return;
	}

	// ---- 攻撃の溜め：攻撃ごとの構えと一緒に、火の粉で次の攻撃を知らせる ----
	if (bossState_ == BossState::kCharge) {
		const float charge = std::max(0.0f, GetChargeRatio());
		switch (bossPendingAction_) {
		case BossState::kRadial:
			// 全方位弾：両手の上に炎が集まる
			for (size_t i = 0; i < 2; ++i) {
				particles->Emit(GetBossHandPosition(i), {0.0f, 0.02f, 0.0f}, 20, 0.5f * charge + 0.2f, 0.05f);
			}
			break;
		case BossState::kFan:
			// 扇状弾：引いた右手に炎が集まる
			if (animFrame_ % 2 == 0) {
				particles->Emit(GetBossHandPosition(0), {0.0f, 0.02f, 0.0f}, 20, 0.3f + 0.4f * charge, 0.05f);
			}
			break;
		case BossState::kDash:
			// 突進：前足で地面をかいて、土煙のように火の粉が上がる
			if (animFrame_ % 6 == 0) {
				EmitBossBurst(GetBossPoint(0.02f), 5, 0.04f, 0.03f, 20, 0.35f);
			}
			break;
		case BossState::kSummon:
			// 手下の呼び出し：手下が出る場所から光の粒が立ちのぼる
			for (int32_t i = 0; i < kBossSummonCount; ++i) {
				if ((animFrame_ + i) % 8 != 0) {
					continue;
				}
				float angle = 2.0f * std::numbers::pi_v<float> * static_cast<float>(i) / static_cast<float>(kBossSummonCount);
				Vector3 position = {worldTransform_.translation_.x + std::sin(angle) * kBossSummonRadius, -0.3f,
				    worldTransform_.translation_.z + std::cos(angle) * kBossSummonRadius};
				particles->Emit(position, {0.0f, 0.05f, 0.0f}, 30, 0.3f, 0.05f);
			}
			break;
		default:
			break;
		}
	}

	// ---- 突進後のすき：頭の上で火の粉がくるくる回る（目を回している） ----
	if (bossState_ == BossState::kStun && animFrame_ % 3 == 0) {
		Vector3 head = GetBossPoint(1.15f);
		float angle = frame * 0.35f;
		particles->Emit({head.x + std::cos(angle) * 0.8f, head.y, head.z + std::sin(angle) * 0.8f}, {0.0f, 0.0f, 0.0f}, 18, 0.3f, 0.05f);
	}
}

void Enemy::EmitBossBurst(const Vector3& center, int32_t count, float speed, float upSpeed, int32_t life, float size) {
	if (!bossFx_.particles) {
		return;
	}
	for (int32_t i = 0; i < count; ++i) {
		float angle = 2.0f * std::numbers::pi_v<float> * (static_cast<float>(i) + 0.5f * static_cast<float>(animFrame_ % 2)) / static_cast<float>(count);
		Vector3 velocity = {std::sin(angle) * speed, upSpeed, std::cos(angle) * speed};
		bossFx_.particles->Emit(center, velocity, life, size, 0.05f);
	}
}

void Enemy::BossShake(float power, int32_t frames) {
	if (bossFx_.shake) {
		bossFx_.shake(power, frames);
	}
}

Vector3 Enemy::GetBossPoint(float heightRatio) const {
	// 足元はいつも y = -0.4
	return {worldTransform_.translation_.x, -0.4f + heightRatio * kHeight * param_.scale, worldTransform_.translation_.z};
}

Vector3 Enemy::GetBossHandPosition(size_t index) const {
	// 腕のモデルのこぶしの位置（モデルを作るスクリプトと合わせてある）を、今の腕の行列で動かす
	static const Vector3 kFistOffset = {0.035f, -0.33f, 0.08f};
	return calc::Transform(kFistOffset, armTransforms_[index].matWorld_);
}

Vector3 Enemy::GetFacingDirection() const {
	return {std::sin(worldTransform_.rotation_.y), 0.0f, std::cos(worldTransform_.rotation_.y)};
}
