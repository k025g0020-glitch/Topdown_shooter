#define NOMINMAX
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

#include "Enemy.h"
#include "EnemyBullet.h"
#include "Player.h"
#include "MapChipField.h"
#include "SoundManager.h"
#include "calc.h"

using namespace KamataEngine;

Enemy::Param Enemy::GetParam(Type type) {
	switch (type) {
	case Type::kShooter:
		// 遠距離型：闇の魔術師。足は遅めで、距離をとって弾を撃つ
		// 色はモデルの色をそのまま使う（白 = 色を変えない）
		return {60, 15, 0.05f, 11.0f, 1.0f, 0.8f, {1.0f, 1.0f, 1.0f, 1.0f}, 4};
	case Type::kSwarm:
		// 群れ型：小さいスライム。HPは少ない（通常弾3発）が、足が速い
		return {25, 10, 0.11f, 10.0f, 0.6f, 0.5f, {1.0f, 1.0f, 1.0f, 1.0f}, 1};
	case Type::kBoss:
		// ボス：大きな炎の魔人。HPが多く、接触ダメージも大きい
		return {3000, 30, 0.04f, 0.0f, 3.0f, 2.4f, {1.0f, 1.0f, 1.0f, 1.0f}, 0};
	case Type::kChaser:
	default:
		// 近接型：骸骨の戦士。気づいたら追いかけてくる
		return {80, 20, 0.085f, 9.0f, 1.0f, 0.8f, {1.0f, 1.0f, 1.0f, 1.0f}, 3};
	}
}

const Enemy::LimbLayout& Enemy::GetLimbLayout(Type type) {
	// 骸骨の戦士：剣を持つ右腕は胴体のモデルに含まれるので、左腕だけ振る
	static const LimbLayout kSkeleton = {
	    0.078f, -0.12f, 0.13f, 0.28f, {false, true}, {Vector3{0.16f, 0.17f, 0.0f}, Vector3{-0.16f, 0.17f, 0.0f}}, {false, false},
	};
	// 炎の魔人：腕のモデルは右腕なので、左腕は左右反転して使う
	static const LimbLayout kBoss = {
	    0.13f, -0.1f, 0.13f, 0.3f, {true, true}, {Vector3{0.27f, 0.17f, 0.0f}, Vector3{-0.27f, 0.17f, 0.0f}}, {false, true},
	};
	return type == Type::kBoss ? kBoss : kSkeleton;
}

void Enemy::Initialize(Model* model, Camera* camera, MapChipField* mapChipField, const Vector3& position, Type type) {
	assert(model);
	assert(mapChipField);

	model_ = model;
	camera_ = camera;
	mapChipField_ = mapChipField;

	type_ = type;
	param_ = GetParam(type);
	hp_ = param_.maxHp;
	width_ = param_.width;
	height_ = kHeight * param_.scale;

	worldTransform_.Initialize();
	for (size_t i = 0; i < 2; ++i) {
		thighTransforms_[i].Initialize();
		shinTransforms_[i].Initialize();
		armTransforms_[i].Initialize();
	}
	walkBlend_ = 0.0f;
	mageHemTransform_.Initialize();
	mageArmsTransform_.Initialize();
	mageOrbTransform_.Initialize();
	orbColor_.Initialize();
	slimeHopping_ = false;
	slimeHopPhase_ = 0.0f;
	worldTransform_.translation_ = position;
	worldTransform_.scale_ = {param_.scale, param_.scale, param_.scale};
	// 小さい敵が宙に浮かないよう、足元を床に合わせる（等倍のとき足元は y = -0.4）
	worldTransform_.translation_.y = -0.4f * (1.0f - param_.scale);

	// 手前(-Z)向き（カメラの方を向く）
	worldTransform_.rotation_.y = std::numbers::pi_v<float>;
	targetRotationY_ = worldTransform_.rotation_.y;

	// 歩行アニメーションがそろわないよう、開始タイミングをずらす
	walkTimer_ = position.x * 0.37f + position.z * 0.11f;

	hitTimer_ = 0;
	isAggro_ = false;
	// 撃つタイミングも敵ごとにずらす
	shootTimer_ = kShootInterval / 2 + static_cast<int32_t>(position.x * 7.0f) % kShootInterval;

	objectColor_.Initialize();
	objectColor_.SetColor(param_.color);
}

void Enemy::Update() {
	// 種類ごとの行動
	Think();

	// 衝突情報を初期化
	CollisionMapInfo collisionMapInfo;
	collisionMapInfo.move = velocity_;
	// スライムは跳ねている間だけ進み、地面にいる間は止まり気味になる
	if (type_ == Type::kSwarm) {
		float moveFactor = GetSlimeMoveFactor();
		collisionMapInfo.move.x *= moveFactor;
		collisionMapInfo.move.z *= moveFactor;
	}

	// マップとの衝突判定
	MapCollision(collisionMapInfo);
	lastHitWall_ = collisionMapInfo.hitWallX || collisionMapInfo.hitWallZ;
	++animFrame_;

	// 衝突応答
	OnWallCollision(collisionMapInfo);

	// 判定結果を反映して移動
	ApplyMove(collisionMapInfo);

	// 旋回（最短方向に回る）
	float diff = std::remainder(targetRotationY_ - worldTransform_.rotation_.y, 2.0f * std::numbers::pi_v<float>);
	worldTransform_.rotation_.y += diff * kTurnRate;

	// 種類ごとの動きのアニメーション
	float speed = std::sqrt(velocity_.x * velocity_.x + velocity_.z * velocity_.z);
	worldTransform_.rotation_.x = 0.0f;
	if (IsBiped()) {
		// 二足歩行の敵：手足を動かして歩く
		UpdateWalkCycle(speed);
		// ボスは行動に合わせた身ぶりをし、攻撃の予告や衝撃波を出す
		if (type_ == Type::kBoss) {
			UpdateBossPose();
			UpdateBossFx();
		}
	} else if (type_ == Type::kShooter) {
		// 闇の魔術師：進む方向へ傾き、裾がなびく。溜めで腕を持ち上げる
		UpdateMagePose();
	} else if (type_ == Type::kSwarm) {
		// スライム：ぴょんぴょん跳ねて進む
		UpdateSlimeHop(speed);
	}

	// 色はモデルの色に掛け算される。1 より大きい値にすると明るく光って見える
	// 通常時の色（ハイライト中は黄色っぽく明るくする）
	Vector4 baseColor = isHighlighted_ ? kHighlightColor : param_.color;

	// 攻撃の溜め中は白く点滅して膨らむ（攻撃してくる合図）
	float chargeScale = 1.0f;
	float chargeRatio = GetChargeRatio();
	if (chargeRatio >= 0.0f) {
		// 闇の魔術師は玉が大きくなる演出があるので、体の膨らみは控えめにする
		// ボスは身ぶりと床の予告で攻撃を知らせるので、膨らみは控えめにして、点滅も溜めの終わりだけにする
		float chargeSwell = (type_ == Type::kBoss) ? 0.04f : (type_ == Type::kShooter ? 0.06f : 0.25f);
		chargeScale = 1.0f + chargeSwell * chargeRatio;
		bool flash = (type_ == Type::kBoss) ? (chargeRatio > 0.6f && (animFrame_ / 3) % 2 == 0) : ((animFrame_ / 3) % 2 == 0);
		if (flash) {
			baseColor = kChargeFlashColor;
		}
	}

	if (type_ == Type::kBoss) {
		// 目を覚ます演出：脈打つように大きさが変わる
		if (bossState_ == BossState::kWake) {
			chargeScale = 1.0f + 0.1f * std::sin(static_cast<float>(animFrame_) * 0.5f);
		}
		// 突進後のすき：暗くなって動きが止まる（攻撃のチャンス）
		if (bossState_ == BossState::kStun) {
			baseColor = {baseColor.x * 0.5f, baseColor.y * 0.5f, baseColor.z * 0.5f, 1.0f};
		}
	}

	// 被弾演出
	float hitScale = 1.0f;
	if (hitTimer_ > 0) {
		--hitTimer_;
		// 経過割合 1.0（被弾直後）→ 0.0（演出終了）
		float t = static_cast<float>(hitTimer_) / static_cast<float>(kHitFlashTime);
		// 一瞬膨らんで元の大きさに戻る
		float maxHitScale = (type_ == Type::kBoss) ? kBossHitScale : kHitScale;
		hitScale = 1.0f + (maxHitScale - 1.0f) * t;
		// 2フレームごとに赤と通常色を切り替えて点滅
		if ((hitTimer_ / 2) % 2 == 0) {
			baseColor = kHitFlashColor;
		}
	}
	objectColor_.SetColor(baseColor);
	if (type_ == Type::kShooter) {
		// 魔法の玉：ゆっくり脈打って光る。溜め中と撃った直後はさらに明るく
		float castRatio = static_cast<float>(mageCastTimer_) / static_cast<float>(kMageCastTime);
		float glow = 1.25f + 0.2f * std::sin(static_cast<float>(animFrame_) * 0.12f) + 0.8f * mageArmRaise_ + 1.2f * castRatio;
		orbColor_.SetColor({baseColor.x * glow, baseColor.y * glow, baseColor.z * glow, 1.0f});
	}
	float scale = param_.scale * chargeScale * hitScale;
	worldTransform_.scale_ = {scale, scale, scale};

	// 種類ごとの見た目の動き（当たり判定には影響しない）
	Vector3 drawScale = worldTransform_.scale_;
	Vector3 drawTranslation = worldTransform_.translation_;
	const float kTwoPi = 2.0f * std::numbers::pi_v<float>;
	if (type_ == Type::kShooter) {
		// 闇の魔術師：宙に浮いてゆっくり上下する
		drawTranslation.y += kFloatHeight + std::sin(static_cast<float>(animFrame_) * kTwoPi / 90.0f + walkTimer_) * kFloatAmplitude;
	} else if (type_ == Type::kSwarm) {
		// スライム：跳ねる高さ・つぶれ具合・傾き
		float height = 0.0f;
		float squash = 0.0f;
		float lean = 0.0f;
		CalcSlimePose(height, squash, lean);
		drawScale = {scale * (1.0f + squash), scale * (1.0f - squash), scale * (1.0f + squash)};
		// つぶれても足元（等倍のとき y = -0.4）が床から離れないように位置を合わせる
		drawTranslation.y += 0.4f * (drawScale.y - scale) + height * scale;
		worldTransform_.rotation_.x = lean;
	}

	// 行列更新
	if (IsBiped() && limbModels_.thigh && limbModels_.shin) {
		UpdateBipedMatrices(drawScale, drawTranslation);
	} else if (HasMageParts()) {
		UpdateMageMatrices(drawScale, drawTranslation);
	} else {
		worldTransform_.matWorld_ = calc::MakeAffineMatrix(drawScale, worldTransform_.rotation_, drawTranslation);
	}
	worldTransform_.TransferMatrix();
}

void Enemy::UpdateMagePose() {
	// 速度を自分の向きから見た「前後」と「左右」に分ける（+Z が正面）
	const float rotY = worldTransform_.rotation_.y;
	const float forward = velocity_.x * std::sin(rotY) + velocity_.z * std::cos(rotY);
	const float side = velocity_.x * std::cos(rotY) - velocity_.z * std::sin(rotY);
	// 進む方向へ傾く（X軸の正の回転で上が前へ傾く。Z軸の正の回転で上が左(-X)へ傾く）
	const float targetLean = std::clamp(forward / param_.speed, -1.0f, 1.0f) * kMageLean;
	const float targetRoll = -std::clamp(side / param_.speed, -1.0f, 1.0f) * kMageRoll;
	mageLean_ += (targetLean - mageLean_) * kMageTiltRate;
	mageRoll_ += (targetRoll - mageRoll_) * kMageTiltRate;

	// 攻撃の溜め中は腕を持ち上げて玉を掲げる
	const float charge = std::max(0.0f, GetChargeRatio());
	mageArmRaise_ += (charge - mageArmRaise_) * 0.25f;
	if (mageCastTimer_ > 0) {
		--mageCastTimer_;
	}
	// 玉は常にゆっくり回り、溜め中は勢いよく回る
	orbSpin_ += 0.05f + 0.3f * charge;
}

void Enemy::UpdateMageMatrices(const Vector3& scale, const Vector3& translation) {
	const float t = static_cast<float>(animFrame_) + walkTimer_ * 60.0f;
	const float castRatio = static_cast<float>(mageCastTimer_) / static_cast<float>(kMageCastTime);

	// 胴体：向き・位置に、前後左右の傾きを加える
	Matrix4x4 root = calc::MakeAffineMatrix(scale, {0.0f, worldTransform_.rotation_.y, 0.0f}, translation);
	Matrix4x4 body = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {mageLean_, 0.0f, mageRoll_}, {0.0f, 0.0f, 0.0f}), root);
	worldTransform_.matWorld_ = body;

	// 裾：体の傾きより大きく後ろへなびき、止まっていてもゆらゆら揺れる
	// （下にのびた裾は、X軸の正の回転で後ろへ、Z軸の正の回転で右(+X)へ動く）
	float hemX = mageLean_ * kMageHemTrail + 0.05f * std::sin(t * 0.07f);
	float hemZ = mageRoll_ * kMageHemTrail + 0.04f * std::sin(t * 0.05f + 1.0f);
	mageHemTransform_.matWorld_ = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {hemX, 0.0f, hemZ}, {0.0f, kMageWaistY, 0.0f}), body);

	// 腕：ゆっくり上下に揺れ、溜めで持ち上げる（前にのびた腕は、X軸の負の回転で上がる）
	float armX = 0.06f * std::sin(t * 0.07f + 0.5f) - kMageArmRaiseAngle * mageArmRaise_ + 0.3f * castRatio;
	Matrix4x4 arms = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {armX, 0.0f, 0.0f}, {0.0f, kMageShoulderY, 0.0f}), body);
	mageArmsTransform_.matWorld_ = arms;

	// 玉：手の間で少し浮き沈みしながら回る。溜めで大きくなり、撃った瞬間に一瞬はじける
	float orbScale = 1.0f + kMageOrbChargeScale * mageArmRaise_ + 0.5f * castRatio + 0.05f * std::sin(t * 0.2f);
	Vector3 orbPosition = {kMageOrbOffset.x, kMageOrbOffset.y + 0.012f * std::sin(t * 0.1f), kMageOrbOffset.z};
	// 傾けた軸の周りに回す（先に回してから傾ける）
	Matrix4x4 orbLocal = calc::Multiply(calc::MakeRotateYMatrix(orbSpin_), calc::MakeAffineMatrix({orbScale, orbScale, orbScale}, {0.35f, 0.0f, 0.0f}, orbPosition));
	mageOrbTransform_.matWorld_ = calc::Multiply(orbLocal, arms);

	mageHemTransform_.TransferMatrix();
	mageArmsTransform_.TransferMatrix();
	mageOrbTransform_.TransferMatrix();
}

void Enemy::UpdateSlimeHop(float speed) {
	const bool moving = speed > 0.01f;
	// 動き出したら、しゃがむところから跳ね始める
	if (!slimeHopping_ && moving) {
		slimeHopping_ = true;
		slimeHopPhase_ = 0.0f;
	}
	if (!slimeHopping_) {
		return;
	}
	// 速く動くほど速く跳ねる
	float rate = std::clamp(kSlimeHopRate * speed / param_.speed, kSlimeHopRateMin, kSlimeHopRate);
	slimeHopPhase_ += rate;
	if (slimeHopPhase_ >= 1.0f) {
		slimeHopPhase_ -= 1.0f;
		// 止まっていたら、着地したところで跳ねるのをやめる（空中で止まらない）
		if (!moving) {
			slimeHopping_ = false;
			slimeHopPhase_ = 0.0f;
		}
	}
}

float Enemy::GetSlimeMoveFactor() const {
	if (!slimeHopping_) {
		return 1.0f;
	}
	bool inAir = slimeHopPhase_ >= kSlimeCrouchEnd && slimeHopPhase_ < kSlimeLandStart;
	return inAir ? kSlimeAirMove : kSlimeGroundMove;
}

void Enemy::CalcSlimePose(float& height, float& squash, float& lean) const {
	const float pi = std::numbers::pi_v<float>;
	height = 0.0f;
	squash = 0.0f;
	lean = 0.0f;
	if (!slimeHopping_) {
		// 止まっているとき：呼吸するようにゆっくりぷるぷるする
		squash = std::sin(static_cast<float>(animFrame_) * 2.0f * pi / 50.0f + walkTimer_) * kSlimeSquashIdle;
		return;
	}
	const float u = slimeHopPhase_;
	if (u < kSlimeCrouchEnd) {
		// しゃがむ：だんだん平たくつぶれて、少し後ろへ反る
		float t = u / kSlimeCrouchEnd;
		squash = 0.22f * std::sin(t * pi * 0.5f);
		lean = -0.12f * t;
	} else if (u < kSlimeLandStart) {
		// 空中：放物線を描いて跳ぶ。跳んだ直後と着地の直前は縦にのびる
		float t = (u - kSlimeCrouchEnd) / (kSlimeLandStart - kSlimeCrouchEnd);
		float arc = std::sin(t * pi);
		height = kSlimeHopHeight * arc;
		squash = -0.16f * (1.0f - arc);
		lean = 0.15f * arc;
	} else {
		// 着地：ぺしゃっとつぶれてから、ぷるんと揺れて元に戻る
		float t = (u - kSlimeLandStart) / (1.0f - kSlimeLandStart);
		squash = 0.28f * (1.0f - t) * std::cos(t * pi * 2.5f);
	}
}

void Enemy::UpdateWalkCycle(float speed) {
	// 動いている間は歩く動きを強め、止まったら少しずつ立ち姿勢に戻す
	float targetBlend = (speed > 0.01f) ? 1.0f : 0.0f;
	walkBlend_ += (targetBlend - walkBlend_) * kWalkBlendRate;
	if (speed > 0.01f) {
		// 速いほど足を速く運ぶ。体が大きいほど一歩が大きいので、ゆっくり運ぶ
		float cadence = kWalkCadence * std::sqrt(speed / param_.scale);
		walkTimer_ += std::min(cadence, kWalkCadenceMax);
	}
}

void Enemy::UpdateBipedMatrices(const Vector3& scale, const Vector3& translation) {
	const LimbLayout& layout = GetLimbLayout(type_);
	const float phase = 2.0f * std::numbers::pi_v<float> * walkTimer_;
	const float sinPhase = std::sin(phase);
	const float cosPhase = std::cos(phase);

	// 脚の振り（正の値で右脚が前・左脚が後ろ）
	const float swing = sinPhase * kHipSwing * walkBlend_;
	// 脚を開くと足元が上がるので、その分だけ体を下げて足を床につける
	// ボスの身ぶり（ほかの敵は 0）。身をかがめるとひざが曲がって腰が下がる
	const float crouch = bossPose_.crouch;
	const float drop = layout.legLength * (1.0f - std::cos(swing)) + layout.legLength * (1.0f - std::cos(crouch));
	// 体重を乗せている脚の側へ少し傾ける（右脚を前に出している間は左脚に乗る）
	const float roll = kBodyRoll * cosPhase * walkBlend_;
	// 歩いている間は少し前かがみになる
	const float lean = kWalkLean * walkBlend_ + bossPose_.lean;

	// 腰：大きさ・向き・位置 ＋ 左右の傾き
	Vector3 rootTranslation = {translation.x, translation.y - drop * scale.y, translation.z};
	Matrix4x4 root = calc::MakeAffineMatrix(scale, {0.0f, worldTransform_.rotation_.y, 0.0f}, rootTranslation);
	Matrix4x4 pelvis = calc::Multiply(calc::MakeRotateZMatrix(roll), root);
	// 胴体：脚の付け根の高さを中心に前へ傾ける
	Matrix4x4 leanMatrix = calc::Multiply(
	    calc::Multiply(calc::MakeTranslateMatrix({0.0f, -layout.hipY, 0.0f}), calc::MakeRotateXMatrix(lean)), calc::MakeTranslateMatrix({0.0f, layout.hipY, 0.0f}));
	worldTransform_.matWorld_ = calc::Multiply(leanMatrix, pelvis);

	for (size_t i = 0; i < 2; ++i) {
		// [0]右 [1]左
		const float side = (i == 0) ? 1.0f : -1.0f;
		// この脚の振り（正の値で前）。左右の脚は逆に動く
		const float legSwing = swing * side;
		// 脚を前へ運んでいる間（振りが増えている間）はひざを曲げて足を持ち上げる
		const float kneeBend = kKneeBend * std::max(0.0f, cosPhase * side) * walkBlend_ + 2.0f * crouch;

		// X軸の正の回転で、下にのびた脚は後ろへ動く。前に出すときは負の回転
		Matrix4x4 thigh = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {-legSwing - crouch, 0.0f, 0.0f}, {layout.hipX * side, layout.hipY, 0.0f}), pelvis);
		Matrix4x4 shin = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {kneeBend, 0.0f, 0.0f}, {0.0f, -layout.thighLength, 0.0f}), thigh);
		thighTransforms_[i].matWorld_ = thigh;
		shinTransforms_[i].matWorld_ = shin;
		thighTransforms_[i].TransferMatrix();
		shinTransforms_[i].TransferMatrix();

		// 腕は同じ側の脚と逆に振る（右脚が前なら右腕は後ろ）
		if (layout.hasArm[i]) {
			const float armSwing = (swing / kHipSwing) * kArmSwing * side;
			Vector3 armScale = {layout.armMirror[i] ? -1.0f : 1.0f, 1.0f, 1.0f};
			Vector3 armRotation = {armSwing + bossPose_.armX[i], 0.0f, bossPose_.armZ[i] * side};
			armTransforms_[i].matWorld_ = calc::Multiply(calc::MakeAffineMatrix(armScale, armRotation, layout.shoulder[i]), worldTransform_.matWorld_);
			armTransforms_[i].TransferMatrix();
		}
	}
}

void Enemy::Think() {
	// ボスは専用の行動
	if (type_ == Type::kBoss) {
		ThinkBoss();
		return;
	}

	Vector3 desiredVelocity = {};

	if (player_ && !player_->IsDead()) {
		// 自キャラへのベクトル（XZ平面）
		Vector3 toPlayer = calc::Subtract(player_->GetTranslation(), worldTransform_.translation_);
		toPlayer.y = 0.0f;
		float distance = calc::Length(toPlayer);
		Vector3 dirToPlayer = (distance > 0.001f) ? calc::Multiply(1.0f / distance, toPlayer) : Vector3{};

		// 一定距離まで近づいたら気づく（集団の仲間にも知らせる）
		if (!isAggro_ && distance <= param_.detectRange) {
			BecomeAggro();
		}

		if (isAggro_) {
			switch (type_) {
			case Type::kChaser:
			case Type::kSwarm:
				// まっすぐ追いかける
				desiredVelocity = calc::Multiply(param_.speed, dirToPlayer);
				break;

			case Type::kBoss:
				break;

			case Type::kShooter:
				// 近すぎたら離れ、遠すぎたら近づく。ちょうどいい距離ならその場で止まる
				if (distance < kShooterNearDistance) {
					desiredVelocity = calc::Multiply(-param_.speed, dirToPlayer);
				} else if (distance > kShooterFarDistance) {
					desiredVelocity = calc::Multiply(param_.speed, dirToPlayer);
				}
				UpdateShoot(distance);
				// 溜め中は止まる
				if (shootTimer_ <= kShootChargeTime) {
					desiredVelocity = {};
				}
				break;
			}

			// 自キャラの方を向く
			targetRotationY_ = std::atan2(dirToPlayer.x, dirToPlayer.z);
		}
	}

	// 仲間と重ならないように離れる
	desiredVelocity = calc::Add(desiredVelocity, CalcSeparation());

	// 目標速度へなめらかに近づける
	velocity_ = calc::Lerp(velocity_, desiredVelocity, kAccelRate);
	velocity_.y = 0.0f;
}

void Enemy::UpdateShoot(float distanceToPlayer) {
	if (--shootTimer_ > 0) {
		return;
	}
	shootTimer_ = kShootInterval;

	// 遠すぎる（画面外）ときは撃たない
	if (distanceToPlayer > param_.detectRange * 1.5f || !enemyBullets_ || !modelBullet_) {
		return;
	}

	// 撃つ瞬間の自キャラの位置へ向けて撃つ
	Vector3 toPlayer = calc::Subtract(player_->GetTranslation(), worldTransform_.translation_);
	toPlayer.y = 0.0f;
	FireBullet(calc::Normalize(toPlayer), kEnemyBulletSpeed);
}

void Enemy::FireBullet(const Vector3& direction, float speed) {
	if (!enemyBullets_ || !modelBullet_) {
		return;
	}
	// 弾は自キャラと同じ高さ(y = 0)を飛ばす
	Vector3 position = worldTransform_.translation_;
	position.y = 0.0f;

	EnemyBullet* bullet = new EnemyBullet();
	bullet->Initialize(modelBullet_, camera_, mapChipField_, position, calc::Multiply(speed, direction));
	enemyBullets_->push_back(bullet);
	SoundManager::GetInstance()->PlaySe(Se::kEnemyShot, GetSoundVolume());

	// 闇の魔術師：撃った反動でのけぞり、玉が一瞬はじける
	if (type_ == Type::kShooter) {
		mageCastTimer_ = kMageCastTime;
		mageLean_ -= kMageCastKick;
	}
}

float Enemy::GetChargeRatio() const {
	if (type_ == Type::kShooter && isAggro_ && shootTimer_ <= kShootChargeTime) {
		return 1.0f - static_cast<float>(shootTimer_) / static_cast<float>(kShootChargeTime);
	}
	if (type_ == Type::kBoss && bossState_ == BossState::kCharge) {
		return 1.0f - static_cast<float>(bossTimer_) / static_cast<float>(bossChargeDuration_);
	}
	return -1.0f;
}

float Enemy::GetSoundVolume() const {
	if (!player_) {
		return 1.0f;
	}
	Vector3 toPlayer = calc::Subtract(player_->GetTranslation(), worldTransform_.translation_);
	toPlayer.y = 0.0f;
	// kSoundNear マスまでは最大、kSoundFar マスで 0
	float t = (calc::Length(toPlayer) - kSoundNear) / (kSoundFar - kSoundNear);
	return 1.0f - std::clamp(t, 0.0f, 1.0f);
}

void Enemy::BecomeAggro() {
	isAggro_ = true;

	// 気づいたときの声（スライムははねる音）
	if (type_ == Type::kSwarm) {
		SoundManager::GetInstance()->PlaySe(Se::kSlime, GetSoundVolume());
	} else if (type_ != Type::kBoss) {
		SoundManager::GetInstance()->PlaySe(Se::kEnemyVoice, GetSoundVolume());
	}

	// 集団に属していなければ自分だけ
	if (groupId_ < 0 || !enemies_) {
		return;
	}

	// 同じ集団の仲間も一斉に気づく
	for (Enemy* other : *enemies_) {
		if (other != this && other->groupId_ == groupId_) {
			other->isAggro_ = true;
		}
	}
}

Vector3 Enemy::CalcSeparation() const {
	Vector3 push = {};
	// ボスは押されない
	if (!enemies_ || type_ == Type::kBoss) {
		return push;
	}
	for (const Enemy* other : *enemies_) {
		if (other == this || other->IsDead()) {
			continue;
		}
		Vector3 away = calc::Subtract(worldTransform_.translation_, other->worldTransform_.translation_);
		away.y = 0.0f;
		float distance = calc::Length(away);
		// 近いほど強く押し離す
		float radius = (width_ + other->width_) / 2.0f + 0.1f;
		radius = std::max(radius, kSeparationRadius * std::min(param_.scale, other->param_.scale));
		if (distance > 0.0001f && distance < radius) {
			push = calc::Add(push, calc::Multiply(kSeparationPower * (1.0f - distance / radius) / distance, away));
		}
	}
	return push;
}

Vector3 Enemy::CornerPosition(const Vector3& center, Corner corner) {
	Vector3 offsetTable[kNumCorner] = {
	    {+width_ / 2.0f, 0.0f, -width_ / 2.0f}, // kRightNear
	    {-width_ / 2.0f, 0.0f, -width_ / 2.0f}, // kLeftNear
	    {+width_ / 2.0f, 0.0f, +width_ / 2.0f}, // kRightFar
	    {-width_ / 2.0f, 0.0f, +width_ / 2.0f}, // kLeftFar
	};

	const Vector3& offset = offsetTable[static_cast<uint32_t>(corner)];
	return {center.x + offset.x, center.y + offset.y, center.z + offset.z};
}

// マップ衝突判定の主処理
void Enemy::MapCollision(CollisionMapInfo& info) {
	MapCollisionFar(info);
	MapCollisionNear(info);
	MapCollisionRight(info);
	MapCollisionLeft(info);
}

// 奥(+Z)方向の当たり判定
void Enemy::MapCollisionFar(CollisionMapInfo& info) {
	if (info.move.z <= 0.0f) {
		return;
	}

	// 移動後の4つの角の座標
	std::array<Vector3, kNumCorner> positionsNew;
	for (uint32_t i = 0; i < positionsNew.size(); ++i) {
		positionsNew[i] = CornerPosition(calc::Add(worldTransform_.translation_, info.move), static_cast<Corner>(i));
	}

	MapChipType mapChipType;
	MapChipType mapChipTypeNext;
	bool hit = false;

	// 左奥点の判定（CSVでは +Z が上の行 = indexが小さい方向）
	MapChipField::IndexSet indexSet;
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kLeftFar]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y + 1);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	// 右奥点の判定
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kRightFar]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y + 1);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	if (hit) {
		const Vector3& pos = worldTransform_.translation_;
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z + width_ / 2.0f});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z + info.move.z + width_ / 2.0f});

		if (indexSetNow.y != indexSet.y) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveZ = rect.bottom - pos.z - (width_ / 2.0f + kBlank);
			info.move.z = std::max(0.0f, moveZ);
			info.hitWallZ = true;
		}
	}
}

// 手前(-Z)方向の当たり判定
void Enemy::MapCollisionNear(CollisionMapInfo& info) {
	if (info.move.z >= 0.0f) {
		return;
	}

	std::array<Vector3, kNumCorner> positionsNew;
	for (uint32_t i = 0; i < positionsNew.size(); ++i) {
		positionsNew[i] = CornerPosition(calc::Add(worldTransform_.translation_, info.move), static_cast<Corner>(i));
	}

	MapChipType mapChipType;
	MapChipType mapChipTypeNext;
	bool hit = false;

	// 左手前点の判定
	MapChipField::IndexSet indexSet;
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kLeftNear]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y - 1);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	// 右手前点の判定
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kRightNear]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y - 1);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	if (hit) {
		const Vector3& pos = worldTransform_.translation_;
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z - width_ / 2.0f});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z + info.move.z - width_ / 2.0f});

		if (indexSetNow.y != indexSet.y) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveZ = rect.top + (width_ / 2.0f + kBlank) - pos.z;
			info.move.z = std::min(0.0f, moveZ);
			info.hitWallZ = true;
		}
	}
}

// 右(+X)方向の当たり判定
void Enemy::MapCollisionRight(CollisionMapInfo& info) {
	if (info.move.x <= 0.0f) {
		return;
	}

	std::array<Vector3, kNumCorner> positionsNew;
	for (uint32_t i = 0; i < positionsNew.size(); ++i) {
		positionsNew[i] = CornerPosition(calc::Add(worldTransform_.translation_, info.move), static_cast<Corner>(i));
	}

	MapChipType mapChipType;
	MapChipType mapChipTypeNext;
	bool hit = false;

	// 右奥点の判定
	MapChipField::IndexSet indexSet;
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kRightFar]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x - 1, indexSet.y);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	// 右手前点の判定
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kRightNear]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x - 1, indexSet.y);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	if (hit) {
		const Vector3& pos = worldTransform_.translation_;
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x + width_ / 2.0f, 0.0f, pos.z});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x + info.move.x + width_ / 2.0f, 0.0f, pos.z + info.move.z});

		if (indexSetNow.x != indexSet.x) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveX = rect.left - (width_ / 2.0f) - kBlank - pos.x;
			info.move.x = std::max(0.0f, moveX);
			info.hitWallX = true;
		}
	}
}

// 左(-X)方向の当たり判定
void Enemy::MapCollisionLeft(CollisionMapInfo& info) {
	if (info.move.x >= 0.0f) {
		return;
	}

	std::array<Vector3, kNumCorner> positionsNew;
	for (uint32_t i = 0; i < positionsNew.size(); ++i) {
		positionsNew[i] = CornerPosition(calc::Add(worldTransform_.translation_, info.move), static_cast<Corner>(i));
	}

	MapChipType mapChipType;
	MapChipType mapChipTypeNext;
	bool hit = false;

	// 左奥点の判定
	MapChipField::IndexSet indexSet;
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kLeftFar]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x + 1, indexSet.y);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	// 左手前点の判定
	indexSet = mapChipField_->GetMapChipIndexByPosition(positionsNew[kLeftNear]);
	mapChipType = mapChipField_->GetMapChipTypeByIndex(indexSet.x, indexSet.y);
	mapChipTypeNext = mapChipField_->GetMapChipTypeByIndex(indexSet.x + 1, indexSet.y);
	if (mapChipType == MapChipType::kBlock && mapChipTypeNext != MapChipType::kBlock) {
		hit = true;
	}

	if (hit) {
		const Vector3& pos = worldTransform_.translation_;
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x - width_ / 2.0f, 0.0f, pos.z});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x + info.move.x - width_ / 2.0f, 0.0f, pos.z + info.move.z});

		if (indexSetNow.x != indexSet.x) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveX = rect.right + (width_ / 2.0f) + kBlank - pos.x;
			info.move.x = std::min(0.0f, moveX);
			info.hitWallX = true;
		}
	}
}

// 判定結果を反映して移動させる
void Enemy::ApplyMove(const CollisionMapInfo& info) {
	worldTransform_.translation_.x += info.move.x;
	worldTransform_.translation_.z += info.move.z;
}

// 壁に接触している場合の処理
void Enemy::OnWallCollision(const CollisionMapInfo& info) {
	if (info.hitWallX) {
		velocity_.x *= (1.0f - kAttenuationWall);
	}
	if (info.hitWallZ) {
		velocity_.z *= (1.0f - kAttenuationWall);
	}
}

// --- ワールド座標の取得 ---
Vector3 Enemy::GetWorldPosition() const {
	Vector3 worldPos;
	worldPos.x = worldTransform_.matWorld_.m[3][0];
	worldPos.y = worldTransform_.matWorld_.m[3][1];
	worldPos.z = worldTransform_.matWorld_.m[3][2];
	return worldPos;
}

// --- AABBの計算と取得 ---
AABB Enemy::GetAABB() {
	Vector3 worldPos = GetWorldPosition();
	AABB aabb;
	aabb.min = {worldPos.x - width_ / 2.0f, worldPos.y - height_ / 2.0f, worldPos.z - width_ / 2.0f};
	aabb.max = {worldPos.x + width_ / 2.0f, worldPos.y + height_ / 2.0f, worldPos.z + width_ / 2.0f};
	return aabb;
}

// --- 衝突応答処理 ---
void Enemy::OnCollision(const Player* player) {
	(void)player;
}

void Enemy::TakeDamage(int32_t damage) {
	if (isDead_) {
		return;
	}
	// 眠っているボスはダメージを受けない（部屋の外から倒されないように）
	if (type_ == Type::kBoss && bossState_ == BossState::kSleep) {
		return;
	}
	// 攻撃されたら、遠くにいても自キャラに気づく（集団の仲間にも知らせる）
	if (!isAggro_) {
		BecomeAggro();
	}
	// HPを減らす
	hp_ -= damage;
	// 被弾演出を開始
	hitTimer_ = kHitFlashTime;

	// HPが0になったら倒される
	if (hp_ <= 0) {
		isDead_ = true;
	}
}

EnemyCorpse::Setup Enemy::MakeCorpseSetup(const Vector3& knockDirection) const {
	EnemyCorpse::Setup setup;
	switch (type_) {
	case Type::kShooter:
		setup.kind = EnemyCorpse::Kind::kMage;
		break;
	case Type::kSwarm:
		setup.kind = EnemyCorpse::Kind::kSlime;
		break;
	case Type::kBoss:
		setup.kind = EnemyCorpse::Kind::kBoss;
		break;
	case Type::kChaser:
	default:
		setup.kind = EnemyCorpse::Kind::kSkeleton;
		break;
	}
	// 足元の中心（足元はいつも y = -0.4）
	setup.center = {worldTransform_.translation_.x, -0.4f, worldTransform_.translation_.z};
	setup.scale = param_.scale;
	setup.rotationY = worldTransform_.rotation_.y;
	setup.knockDirection = knockDirection;
	setup.color = param_.color;

	// 今描いている姿の部品をそのまま渡す
	setup.pieces.push_back({model_, worldTransform_.matWorld_, EnemyCorpse::PieceRole::kBody});
	if (IsBiped() && limbModels_.thigh && limbModels_.shin) {
		const LimbLayout& layout = GetLimbLayout(type_);
		for (size_t i = 0; i < 2; ++i) {
			setup.pieces.push_back({limbModels_.thigh, thighTransforms_[i].matWorld_, EnemyCorpse::PieceRole::kLimb});
			setup.pieces.push_back({limbModels_.shin, shinTransforms_[i].matWorld_, EnemyCorpse::PieceRole::kLimb});
			if (layout.hasArm[i] && limbModels_.arm) {
				setup.pieces.push_back({limbModels_.arm, armTransforms_[i].matWorld_, EnemyCorpse::PieceRole::kLimb});
			}
		}
	}
	if (HasMageParts()) {
		setup.pieces.push_back({mageModels_.hem, mageHemTransform_.matWorld_, EnemyCorpse::PieceRole::kLimb});
		setup.pieces.push_back({mageModels_.arms, mageArmsTransform_.matWorld_, EnemyCorpse::PieceRole::kLimb});
		setup.pieces.push_back({mageModels_.orb, mageOrbTransform_.matWorld_, EnemyCorpse::PieceRole::kOrb});
	}
	return setup;
}

void Enemy::Draw() {
	model_->Draw(worldTransform_, *camera_, &objectColor_);

	// 闇の魔術師の裾・腕・玉（玉だけ明るく光らせる）
	if (HasMageParts()) {
		mageModels_.hem->Draw(mageHemTransform_, *camera_, &objectColor_);
		mageModels_.arms->Draw(mageArmsTransform_, *camera_, &objectColor_);
		mageModels_.orb->Draw(mageOrbTransform_, *camera_, &orbColor_);
	}

	// 二足歩行の敵の手足（胴体と同じ色で光る）
	if (IsBiped() && limbModels_.thigh && limbModels_.shin) {
		const LimbLayout& layout = GetLimbLayout(type_);
		for (size_t i = 0; i < 2; ++i) {
			limbModels_.thigh->Draw(thighTransforms_[i], *camera_, &objectColor_);
			limbModels_.shin->Draw(shinTransforms_[i], *camera_, &objectColor_);
			if (layout.hasArm[i] && limbModels_.arm) {
				limbModels_.arm->Draw(armTransforms_[i], *camera_, &objectColor_);
			}
		}
	}
}
