#define NOMINMAX
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <random>
#include <numbers>

#include "Enemy.h"
#include "FireField.h"
#include "FireParticles.h"
#include "Fireball.h"
#include "SoundManager.h"
#include "MapChipField.h"
#include "Player.h"
#include "AttackEffects.h"
#include "calc.h"

using namespace KamataEngine;

void Player::Initialize(Model* model, Camera* camera, MapChipField* mapChipField, const Vector3& position) {
	assert(model);
	assert(mapChipField);

	model_ = model;
	camera_ = camera;

	worldTransform_.Initialize();
	worldTransform_.translation_ = position;
	mapChipField_ = mapChipField;

	// 初期は奥(+Z)向き
	worldTransform_.rotation_.y = 0.0f;
	targetRotationY_ = worldTransform_.rotation_.y;

	// スキル強化はそのプレイ中だけ有効（始めるたびに未強化に戻る）
	upgradeLevels_ = {};

	hp_ = GetMaxHp();
	invincibleTimer_ = 0;
	isDead_ = false;

	mp_ = GetMaxMp();
	skillCooldownTimers_ = {};

	// 杖と腕
	staffWorldTransform_.Initialize();
	staffColor_.Initialize();
	staffGlow_ = 0.0f;
	rightArmWorldTransform_.Initialize();
	leftArmWorldTransform_.Initialize();
	staffMotion_ = StaffMotion::kNone;
	staffMotionTimer_ = 0;
	rightArmAngle_ = kArmRestAngle;
	staffTilt_ = kStaffRestTilt;
	leftArmAngle_ = kLeftArmRestAngle;
	pendingSkill_ = PendingSkill::kNone;
}

void Player::InitializeSkills(const SkillModels& models) {
	skillModels_ = models;
	// スキルの炎はすべて炎の舌のモデルで描く
	fireParticles_ = new FireParticles();
	fireParticles_->Initialize(models.flame, camera_, mapChipField_);
	fireParticles_->SetFlameShape(true);
	flameJetTransform_.Initialize();
	flameJetColor_.Initialize();
	flameJetBlend_ = 0.0f;
}

void Player::Update() {

	// 入力による移動量の計算
	Move();

	// SPACE で前転開始
	StartRoll();

	// 衝突情報を初期化
	CollisionMapInfo collisionMapInfo;
	// 移動量（前転中は前転の速度で動く）
	collisionMapInfo.move = isRolling_ ? calc::Multiply(kRollSpeed, rollDirection_) : velocity_;

	// 衝突判定関数を呼び出す
	MapCollision(collisionMapInfo);

	// 壁に接触している場合の処理
	OnWallCollision(collisionMapInfo);

	// 判定結果を反映して移動させる
	ApplyMove(collisionMapInfo);
	moveAmount_ = collisionMapInfo.move;
	moveAmount_.y = 0.0f;

	// 無敵時間を減らす
	if (invincibleTimer_ > 0) {
		--invincibleTimer_;
	}
	// 前転のクールダウンを減らす
	if (rollCooldownTimer_ > 0) {
		--rollCooldownTimer_;
	}

	if (isRolling_) {
		// 前転中は回転演出のみ（向きは転がる方向で固定）
		UpdateRoll();
	} else {
		// 狙う敵の更新（敵の上で左クリック）
		UpdateTarget();

		// 狙う方向の決定（向きも狙う方向になる）
		Aim();

		// 旋回制御
		Turn();
	}

	worldTransform_.matWorld_ = calc::MakeAffineMatrix(worldTransform_.scale_, worldTransform_.rotation_, worldTransform_.translation_);
	worldTransform_.TransferMatrix();

	// スキル（前転中は使えない）
	if (!isRolling_) {
		UpdateSkills();
	} else {
		isChanneling_ = false;
	}

	// 火炎放射の音（押している間ループ）
	UpdateFlameSound();

	// 通常攻撃（前転中・火炎放射中は撃てない）
	if (!isRolling_ && !isChanneling_) {
		Attack();
	} else if (fireTimer_ > 0) {
		--fireTimer_;
	}

	// 振りかぶったスキルを、振り下ろしたときに発動
	UpdatePendingSkill();

	// 杖・左腕の動き
	UpdateArms();

	// 杖の光：だんだん弱まる（1 より大きい色で光って見える）
	staffGlow_ *= kStaffGlowDecay;
	staffColor_.SetColor({1.0f + 1.6f * staffGlow_, 1.0f + 0.9f * staffGlow_, 1.0f + 0.4f * staffGlow_, 1.0f});

	// 火炎放射の炎のモデル（杖の位置が決まった後に置く）
	UpdateFlameJet();

	// 火炎球の更新と削除
	for (Fireball* fireball : fireballs_) {
		fireball->Update();
	}
	fireballs_.remove_if([](Fireball* fireball) {
		if (fireball->IsDead()) {
			delete fireball;
			return true;
		}
		return false;
	});

	// 炎の円の更新と削除
	for (FireField* field : fireFields_) {
		field->Update();
	}
	fireFields_.remove_if([](FireField* field) {
		if (field->IsDead()) {
			delete field;
			return true;
		}
		return false;
	});

	// 炎の見た目の更新
	if (fireParticles_) {
		fireParticles_->Update();
	}

	// 弾の更新
	for (PlayerBullet* bullet : bullets_) {
		bullet->Update();
	}

	// 弾の後ろに、小さく細かい火の粉の尾を引く
	// 通常攻撃なので、スキルの炎のモデルではなく、攻撃演出のふつうの火の粉を使う
	if (attackEffects_) {
		static std::mt19937 engine{std::random_device{}()};
		std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
		for (PlayerBullet* bullet : bullets_) {
			if (bullet->IsDead()) {
				continue;
			}
			for (int32_t i = 0; i < 2; ++i) {
				Vector3 position = calc::Add(bullet->GetWorldPosition(), {dist(engine) * 0.08f, dist(engine) * 0.08f, dist(engine) * 0.08f});
				attackEffects_->Emit(position, {dist(engine) * 0.005f, 0.01f, dist(engine) * 0.005f}, 10, 0.13f + 0.03f * dist(engine), 0.01f);
			}
		}
	}

	// 寿命が尽きた・壁や敵に当たった弾を削除
	bullets_.remove_if([](PlayerBullet* bullet) {
		if (bullet->IsDead()) {
			delete bullet;
			return true;
		}
		return false;
	});
}

void Player::Attack() {
	if (fireTimer_ > 0) {
		--fireTimer_;
	}

	// 左クリックを押している間、一定間隔で連射（SPACE は回避用に空けておく）
	if (!Input::GetInstance()->IsPressMouse(0) || fireTimer_ > 0 || !modelBullet_) {
		return;
	}
	// 火炎球・炎の円で杖を振っている間は撃たない
	if (staffMotion_ == StaffMotion::kBigSwing || staffMotion_ == StaffMotion::kRaise) {
		return;
	}
	fireTimer_ = GetFireInterval();

	// 杖を前へ振る
	StartStaffMotion(StaffMotion::kSwing);

	// マウスカーソルの方向に飛ばす。弾数アップしていれば、狙う方向を中心に扇状に広げる
	const int32_t count = GetBulletCount();
	const float spread = kBulletSpreadDeg * std::numbers::pi_v<float> / 180.0f;
	const float baseAngle = std::atan2(aimDirection_.x, aimDirection_.z);
	for (int32_t i = 0; i < count; ++i) {
		// 例：3発なら -1, 0, +1 番目の角度
		float angle = baseAngle + (static_cast<float>(i) - static_cast<float>(count - 1) / 2.0f) * spread;
		Vector3 direction = {std::sin(angle), 0.0f, std::cos(angle)};
		Vector3 velocity = calc::Multiply(kBulletSpeed, direction);

		PlayerBullet* newBullet = new PlayerBullet();
		newBullet->Initialize(modelBullet_, camera_, mapChipField_, worldTransform_.translation_, velocity);
		newBullet->SetDamage(GetBulletDamage());
		newBullet->SetEffects(attackEffects_);
		bullets_.push_back(newBullet);
	}

	// 撃った瞬間：杖の先が光り、狙う方向へ火の粉がはじける
	staffGlow_ = std::max(staffGlow_, 0.6f);
	if (attackEffects_) {
		Vector3 tip = GetStaffTipPosition();
		attackEffects_->SpawnFlash(tip, 0.45f, 6, AttackEffects::kSparkColor);
		for (int32_t i = 0; i < 10; ++i) {
			float side = (static_cast<float>(i) - 4.5f) * 0.012f;
			float speed = 0.05f + 0.006f * static_cast<float>(i % 5);
			Vector3 velocity = {aimDirection_.x * speed + aimDirection_.z * side, 0.02f, aimDirection_.z * speed - aimDirection_.x * side};
			attackEffects_->Emit(tip, velocity, 8 + i % 4, 0.1f, 0.01f);
		}
	}
}

void Player::UpdateSkills() {
	Input* input = Input::GetInstance();

	// クールダウンを減らす
	for (int32_t& timer : skillCooldownTimers_) {
		if (timer > 0) {
			--timer;
		}
	}

	if (!fireParticles_ || !enemies_) {
		return;
	}

	// Q: 押している間、火炎放射
	isChanneling_ = input->PushKey(DIK_Q) && HasEnoughMp(kSkillFlamethrower);
	if (isChanneling_) {
		mp_ -= GetSkillMpCost(kSkillFlamethrower);
		UpdateFlamethrower();
	} else {
		// 火炎放射していないときだけMPが回復
		mp_ = std::min(GetMaxMp(), mp_ + GetMpRegen());
	}

	// E: 火炎球。杖を大きく振りかぶり、振り下ろしたときにカーソル（または指定した敵）の方向へ発射
	if (input->TriggerKey(DIK_E) && skillCooldownTimers_[kSkillFireball] <= 0 && HasEnoughMp(kSkillFireball) && pendingSkill_ == PendingSkill::kNone) {
		mp_ -= GetSkillMpCost(kSkillFireball);
		skillCooldownTimers_[kSkillFireball] = GetSkillCooldown(kSkillFireball);
		StartStaffMotion(StaffMotion::kBigSwing);
		pendingSkill_ = PendingSkill::kFireball;
		pendingSkillTimer_ = kFireballCastDelay;
		SoundManager::GetInstance()->PlaySe(Se::kCast);
	}

	// R: 炎の円。杖を高く掲げ、地面へ突き下ろしたときに自キャラを中心に炎の円を出す
	if (input->TriggerKey(DIK_R) && skillCooldownTimers_[kSkillFireRing] <= 0 && HasEnoughMp(kSkillFireRing) && pendingSkill_ == PendingSkill::kNone) {
		mp_ -= GetSkillMpCost(kSkillFireRing);
		skillCooldownTimers_[kSkillFireRing] = GetSkillCooldown(kSkillFireRing);
		StartStaffMotion(StaffMotion::kRaise);
		pendingSkill_ = PendingSkill::kFireRing;
		pendingSkillTimer_ = kFireRingCastDelay;
		SoundManager::GetInstance()->PlaySe(Se::kCast);
	}
}

void Player::UpdatePendingSkill() {
	if (pendingSkill_ == PendingSkill::kNone) {
		return;
	}
	// 振りかぶっている間は、杖の先に炎が集まって光が強くなる
	UpdateCastGather();
	if (--pendingSkillTimer_ > 0) {
		return;
	}
	if (enemies_ && fireParticles_) {
		if (pendingSkill_ == PendingSkill::kFireball) {
			LaunchFireball();
		} else if (pendingSkill_ == PendingSkill::kFireRing) {
			LaunchFireRing();
		}
	}
	pendingSkill_ = PendingSkill::kNone;
}

void Player::LaunchFireball() {
	// 爆発の範囲とダメージ（大爆発で強化）
	int32_t powerLevel = upgradeLevels_[kUpgradeFireballPower];
	float radius = Fireball::kDefaultExplosionRadius + kFireballRadiusPerLevel * static_cast<float>(powerLevel);
	int32_t damage = Fireball::kDefaultExplosionDamage + kFireballDamagePerLevel * powerLevel;

	// 三連火炎球なら左右にも1発ずつ（振り下ろした瞬間の狙う方向へ）
	const float spread = kFireballMultiSpreadDeg * std::numbers::pi_v<float> / 180.0f;
	const float baseAngle = std::atan2(aimDirection_.x, aimDirection_.z);
	const int32_t count = upgradeLevels_[kUpgradeFireballMulti] > 0 ? 3 : 1;
	for (int32_t i = 0; i < count; ++i) {
		float angle = baseAngle + (static_cast<float>(i) - static_cast<float>(count - 1) / 2.0f) * spread;
		Vector3 direction = {std::sin(angle), 0.0f, std::cos(angle)};

		Fireball* fireball = new Fireball();
		Vector3 spawnPosition = calc::Add(worldTransform_.translation_, calc::Multiply(0.8f, direction));
		fireball->Initialize(skillModels_.fireball, camera_, mapChipField_, enemies_, spawnPosition, direction);
		fireball->SetExplosion(radius, damage);
		fireball->SetEffects(attackEffects_);
		fireballs_.push_back(fireball);
	}

	// 振り下ろした瞬間：杖の先で大きな閃光、火の粉がはじけて画面が少し揺れる
	staffGlow_ = 1.0f;
	SoundManager::GetInstance()->PlaySe(Se::kFireballShot);
	if (attackEffects_) {
		Vector3 tip = GetStaffTipPosition();
		attackEffects_->SpawnFlash(tip, 1.0f, 10, AttackEffects::kFlashColor);
		attackEffects_->Burst(tip, 10, 0.07f, 0.05f, 16, 0.3f);
		attackEffects_->Shake(0.12f, 8);
	}
}

void Player::LaunchFireRing() {
	// 半径・ダメージ（炎の円 拡大）と持続時間（炎の円 持続）
	int32_t powerLevel = upgradeLevels_[kUpgradeFireRingPower];
	float radius = FireField::kDefaultRadius + kFireRingRadiusPerLevel * static_cast<float>(powerLevel);
	int32_t damage = FireField::kDefaultTickDamage + kFireRingDamagePerLevel * powerLevel;
	int32_t duration = FireField::kDefaultDuration + kFireRingDurationPerLevel * upgradeLevels_[kUpgradeFireRingQuick];

	FireField* field = new FireField();
	field->Initialize(enemies_, fireParticles_, worldTransform_.translation_);
	field->SetParams(radius, duration, damage);
	fireFields_.push_back(field);

	// 杖を地面に突き下ろした瞬間：足元から炎が噴き上がって画面が揺れる
	staffGlow_ = 1.0f;
	SoundManager::GetInstance()->PlaySe(Se::kFireCircle);
	if (attackEffects_) {
		const Vector3& center = worldTransform_.translation_;
		attackEffects_->SpawnFlash({center.x, -0.3f, center.z}, 1.4f, 12, AttackEffects::kFlashColor);
		attackEffects_->Burst({center.x, -0.3f, center.z}, 28, 0.16f, 0.1f, 24, 0.45f);
		attackEffects_->Shake(0.35f, 14);
	}
}

void Player::UpdateCastGather() {
	// 光をだんだん強める
	staffGlow_ = std::max(staffGlow_, std::min(1.0f, staffGlow_ + 0.15f));
	if (!attackEffects_) {
		return;
	}
	static std::mt19937 engine{std::random_device{}()};
	std::uniform_real_distribution<float> dist(-1.0f, 1.0f);
	Vector3 tip = GetStaffTipPosition();
	// 周りから杖の先へ吸い込まれるように火の粉を出す
	for (int32_t i = 0; i < 8; ++i) {
		Vector3 offset = {dist(engine) * 0.6f, dist(engine) * 0.4f + 0.2f, dist(engine) * 0.6f};
		Vector3 start = calc::Add(tip, offset);
		attackEffects_->Emit(start, calc::Multiply(-0.12f, offset), 8, 0.12f, 0.02f);
	}
}

Vector3 Player::GetStaffTipPosition() const {
	if (!modelStaff_) {
		return worldTransform_.translation_;
	}
	return calc::Transform(kStaffTipOffset, staffWorldTransform_.matWorld_);
}

// ---- 杖を振る動き ----

namespace {
// 杖の動きのキーフレーム（t: 経過割合 0～1, arm: 右腕の角度, tilt: 杖の傾き）
struct StaffKey {
	float t;
	float arm;
	float tilt;
};
// 通常攻撃：腕を前に出しながら杖を前へ振り、戻す
const StaffKey kSwingKeys[] = {{0.0f, 0.2f, 0.1f}, {0.35f, 1.0f, 1.4f}, {1.0f, 0.2f, 0.1f}};
// 火炎球：腕を頭の上に上げ杖を後ろへ倒して振りかぶる → 前へ大きく振り下ろす（ここで発射）→ 戻す
const StaffKey kBigSwingKeys[] = {{0.0f, 0.2f, 0.1f}, {0.3f, 2.4f, -0.6f}, {0.45f, 1.1f, 1.7f}, {0.65f, 1.0f, 1.6f}, {1.0f, 0.2f, 0.1f}};
// 炎の円：杖を立てたまま頭の上に掲げる → 前の地面へ突き下ろす（ここで発動）→ 戻す
const StaffKey kRaiseKeys[] = {{0.0f, 0.2f, 0.1f}, {0.35f, 2.6f, 0.0f}, {0.47f, 0.9f, 0.15f}, {0.7f, 0.9f, 0.15f}, {1.0f, 0.2f, 0.1f}};

// キーフレームの間をなめらかにつなぐ
template <size_t N> void SampleStaffKeys(const StaffKey (&keys)[N], float t, float& outArm, float& outTilt) {
	for (size_t i = 0; i + 1 < N; ++i) {
		if (t <= keys[i + 1].t) {
			float local = (t - keys[i].t) / (keys[i + 1].t - keys[i].t);
			float smooth = local * local * (3.0f - 2.0f * local);
			outArm = keys[i].arm + (keys[i + 1].arm - keys[i].arm) * smooth;
			outTilt = keys[i].tilt + (keys[i + 1].tilt - keys[i].tilt) * smooth;
			return;
		}
	}
	outArm = keys[N - 1].arm;
	outTilt = keys[N - 1].tilt;
}
} // namespace

void Player::StartStaffMotion(StaffMotion motion) {
	staffMotion_ = motion;
	switch (motion) {
	case StaffMotion::kSwing:
		staffMotionTime_ = kSwingTime;
		break;
	case StaffMotion::kBigSwing:
		staffMotionTime_ = kBigSwingTime;
		break;
	case StaffMotion::kRaise:
		staffMotionTime_ = kRaiseTime;
		break;
	default:
		staffMotionTime_ = 1;
		break;
	}
	staffMotionTimer_ = staffMotionTime_;
}

void Player::UpdateArms() {
	++idleTimer_;

	// 目標の角度：構え（ゆっくり揺れる）／火炎放射中は杖と左手を前に突き出す
	float idleSway = std::sin(static_cast<float>(idleTimer_) * 0.05f) * 0.04f;
	float targetArm = kArmRestAngle + idleSway;
	float targetTilt = kStaffRestTilt + idleSway;
	float targetLeftArm = kLeftArmRestAngle - idleSway;
	if (isChanneling_) {
		targetArm = kArmChannelAngle;
		targetTilt = kStaffChannelTilt;
		targetLeftArm = kLeftArmChannelAngle;
	}

	if (staffMotionTimer_ > 0) {
		// 振る動きの最中はキーフレームどおりに動かす
		--staffMotionTimer_;
		float t = 1.0f - static_cast<float>(staffMotionTimer_) / static_cast<float>(staffMotionTime_);
		switch (staffMotion_) {
		case StaffMotion::kSwing:
			SampleStaffKeys(kSwingKeys, t, rightArmAngle_, staffTilt_);
			break;
		case StaffMotion::kBigSwing:
			SampleStaffKeys(kBigSwingKeys, t, rightArmAngle_, staffTilt_);
			break;
		case StaffMotion::kRaise:
			SampleStaffKeys(kRaiseKeys, t, rightArmAngle_, staffTilt_);
			// 炎の円では左手も上げる
			targetLeftArm = kLeftArmRestAngle + 1.2f * std::sin(t * std::numbers::pi_v<float>);
			break;
		default:
			break;
		}
		if (staffMotionTimer_ <= 0) {
			staffMotion_ = StaffMotion::kNone;
		}
	} else {
		// 動きがないときは目標へなめらかに近づける
		rightArmAngle_ += (targetArm - rightArmAngle_) * 0.3f;
		staffTilt_ += (targetTilt - staffTilt_) * 0.3f;
	}
	leftArmAngle_ += (targetLeftArm - leftArmAngle_) * 0.3f;

	// 右腕：肩を軸に回す（X軸回りの回転は + で手が後ろへ行くので、前に上げるときはマイナス）
	Matrix4x4 rightArm = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {-rightArmAngle_, 0.0f, kArmSpreadAngle * 0.5f}, kRightShoulder), worldTransform_.matWorld_);
	rightArmWorldTransform_.matWorld_ = rightArm;
	rightArmWorldTransform_.TransferMatrix();

	// 杖：手の位置に置き、手首を軸に回す。腕の角度を打ち消してから、杖の傾きぶん倒す
	staffWorldTransform_.matWorld_ = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {rightArmAngle_ + staffTilt_, 0.0f, 0.0f}, kHandOffset), rightArm);
	staffWorldTransform_.TransferMatrix();

	// 左腕（体の行列に重ねるので、前転すれば一緒に回る）
	leftArmWorldTransform_.matWorld_ = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {-leftArmAngle_, 0.0f, -kArmSpreadAngle}, kLeftShoulder), worldTransform_.matWorld_);
	leftArmWorldTransform_.TransferMatrix();
}

void Player::StopChanneling() {
	isChanneling_ = false;
	flameJetBlend_ = 0.0f;
	UpdateFlameSound();
}

void Player::UpdateFlameSound() {
	if (isChanneling_ == isFlameSoundPlaying_) {
		return;
	}
	isFlameSoundPlaying_ = isChanneling_;
	SoundManager* sound = SoundManager::GetInstance();
	if (isChanneling_) {
		// 押し始め：ループを鳴らし始める
		sound->StartLoop(Loop::kFlame, 0.05f);
	} else {
		// 離したとき：ループをすぐ消して、炎がしぼむ余韻を鳴らす
		sound->StopLoop(Loop::kFlame, 0.1f);
		sound->PlaySe(Se::kFlameEnd);
	}
}

void Player::UpdateFlameJet() {
	// 火炎放射中は伸び、止めるとすぼまって消える
	float target = isChanneling_ ? 1.0f : 0.0f;
	flameJetBlend_ += (target - flameJetBlend_) * kFlameJetRate;
	if (flameJetBlend_ < 0.01f || !skillModels_.flameJet) {
		return;
	}

	// ゆらめき：長さと太さを少しずつ変え、炎の束を向きを軸に回す
	const float frame = static_cast<float>(idleTimer_);
	const float halfAngle = kFlameHalfAngleDeg * std::numbers::pi_v<float> / 180.0f;
	float length = GetFlameRange() * kFlameJetLength * flameJetBlend_ * (1.0f + 0.06f * std::sin(frame * 0.9f));
	float width = length * std::tan(halfAngle) / kFlameJetModelRadius * (1.0f + 0.08f * std::sin(frame * 1.3f + 1.0f));
	float roll = frame * 0.25f;
	float yaw = std::atan2(aimDirection_.x, aimDirection_.z);

	// 向きを軸に回す → 横に広く平たくする → 狙う向きへ回す → 杖の先へ
	Matrix4x4 matrix = calc::Multiply(calc::MakeRotateZMatrix(roll), calc::MakeScaleMatrix({width, width * kFlameJetFlatten, length}));
	matrix = calc::Multiply(matrix, calc::MakeRotateYMatrix(yaw));
	matrix = calc::Multiply(matrix, calc::MakeTranslateMatrix(GetStaffTipPosition()));
	flameJetTransform_.matWorld_ = matrix;
	flameJetTransform_.TransferMatrix();

	// 明るく光らせ、すぼまるときは薄くする
	float flicker = 1.0f + 0.15f * std::sin(frame * 2.1f);
	flameJetColor_.SetColor({1.5f * flicker, 1.35f * flicker, 1.2f * flicker, flameJetBlend_});
}

void Player::UpdateFlamethrower() {
	static std::mt19937 engine{std::random_device{}()};
	std::uniform_real_distribution<float> spreadDist(-1.0f, 1.0f);
	// 届く距離が伸びたら、炎も遠くまで飛ぶようにする
	const float rangeRate = GetFlameRange() / kFlameRange;
	std::uniform_real_distribution<float> speedDist(0.28f * rangeRate, 0.36f * rangeRate);

	const float kHalfAngle = kFlameHalfAngleDeg * std::numbers::pi_v<float> / 180.0f;
	const float baseAngle = std::atan2(aimDirection_.x, aimDirection_.z);

	// 見た目：前へ突き出した杖の先から扇形に炎を噴き出す（杖も光る）
	staffGlow_ = std::max(staffGlow_, 0.7f);
	Vector3 origin = GetStaffTipPosition();
	if (attackEffects_ && idleTimer_ % 4 == 0) {
		attackEffects_->SpawnFlash(origin, 0.4f, 6, AttackEffects::kFlashColor);
	}
	// 炎の本体はモデル（UpdateFlameJet）。そのまわりに、小さく細かい火の粉をたくさん飛ばす
	if (attackEffects_) {
		std::uniform_real_distribution<float> rateDist(0.0f, 1.0f);
		for (int i = 0; i < kFlameSparkCount; ++i) {
			float angle = baseAngle + spreadDist(engine) * kHalfAngle;
			float speed = speedDist(engine) * (0.6f + 0.5f * rateDist(engine));
			Vector3 velocity = {std::sin(angle) * speed, 0.01f * spreadDist(engine), std::cos(angle) * speed};
			// 少しずつずらして出し、根元で固まらないようにする
			Vector3 start = {origin.x + spreadDist(engine) * 0.08f, origin.y + spreadDist(engine) * 0.05f, origin.z + spreadDist(engine) * 0.08f};
			int32_t life = 12 + static_cast<int32_t>(rateDist(engine) * 10.0f);
			attackEffects_->Emit(start, velocity, life, 0.15f + 0.1f * rateDist(engine), 0.35f + 0.15f * rateDist(engine));
		}
	}

	// 一定間隔で、扇形の範囲内にいる敵にダメージ（自キャラは対象外）
	if (--flameTickTimer_ > 0) {
		return;
	}
	flameTickTimer_ = kFlameTickInterval;

	const float cosHalfAngle = std::cos(kHalfAngle);
	for (Enemy* enemy : *enemies_) {
		if (enemy->IsDead()) {
			continue;
		}
		Vector3 toEnemy = calc::Subtract(enemy->GetWorldPosition(), worldTransform_.translation_);
		toEnemy.y = 0.0f;
		float distance = calc::Length(toEnemy);
		if (distance > GetFlameRange()) {
			continue;
		}
		// 密着している敵は角度に関係なく当てる。それ以外は狙う方向との角度で判定
		if (distance < 0.5f || calc::Dot(calc::Normalize(toEnemy), aimDirection_) >= cosHalfAngle) {
			enemy->TakeDamage(GetFlameDamage());
		}
	}
}

float Player::GetSkillCooldownRatio(SkillId skill) const {
	int32_t cooldown = GetSkillCooldown(skill);
	if (cooldown <= 0) {
		return 0.0f;
	}
	return std::min(1.0f, static_cast<float>(skillCooldownTimers_[skill]) / static_cast<float>(cooldown));
}

bool Player::HasEnoughMp(SkillId skill) const { return mp_ >= GetSkillMpCost(skill); }

// ---- スキル強化 ----

void Player::ApplyUpgrade(UpgradeId id) {
	if (!CanUpgrade(id)) {
		return;
	}
	++upgradeLevels_[id];

	// 最大HP・最大MPが増えたら、増えたぶんだけ回復する
	if (id == kUpgradeMaxHp) {
		Heal(kMaxHpPerLevel);
	} else if (id == kUpgradeMaxMp) {
		mp_ = std::min(GetMaxMp(), mp_ + kMaxMpPerLevel);
	}
}

void Player::Heal(int32_t amount) {
	if (isDead_) {
		return;
	}
	hp_ = std::min(GetMaxHp(), hp_ + amount);
}

int32_t Player::GetMaxHp() const { return kMaxHp + kMaxHpPerLevel * upgradeLevels_[kUpgradeMaxHp]; }

float Player::GetMaxMp() const { return kMaxMp + kMaxMpPerLevel * static_cast<float>(upgradeLevels_[kUpgradeMaxMp]); }

int32_t Player::GetFireInterval() const { return kFireIntervalTable[std::min<size_t>(upgradeLevels_[kUpgradeBulletRapid], kFireIntervalTable.size() - 1)]; }

int32_t Player::GetBulletDamage() const { return kBulletDamage + kBulletDamagePerLevel * upgradeLevels_[kUpgradeBulletPower]; }

int32_t Player::GetBulletCount() const { return 1 + upgradeLevels_[kUpgradeBulletMulti]; }

float Player::GetFlameRange() const { return kFlameRange + kFlameRangePerLevel * static_cast<float>(upgradeLevels_[kUpgradeFlamePower]); }

int32_t Player::GetFlameDamage() const { return kFlameDamage + kFlameDamagePerLevel * upgradeLevels_[kUpgradeFlamePower]; }

float Player::GetSkillMpCost(SkillId skill) const {
	float cost = kSkillMpCost[skill];
	if (skill == kSkillFlamethrower) {
		cost *= 1.0f - kFlameMpCostCutPerLevel * static_cast<float>(upgradeLevels_[kUpgradeFlameEfficiency]);
	}
	return cost;
}

int32_t Player::GetSkillCooldown(SkillId skill) const {
	int32_t cooldown = kSkillCooldown[skill];
	if (skill == kSkillFireRing) {
		float rate = 1.0f - kFireRingCooldownCutPerLevel * static_cast<float>(upgradeLevels_[kUpgradeFireRingQuick]);
		cooldown = static_cast<int32_t>(static_cast<float>(cooldown) * rate);
	}
	return cooldown;
}

float Player::GetMpRegen() const { return kMpRegen * (1.0f + kMpRegenRatePerLevel * static_cast<float>(upgradeLevels_[kUpgradeMaxMp])); }

float Player::GetLimitRunSpeed() const { return kLimitRunSpeed * (1.0f + kMoveSpeedRatePerLevel * static_cast<float>(upgradeLevels_[kUpgradeMoveSpeed])); }

void Player::StartRoll() {
	if (isRolling_ || rollCooldownTimer_ > 0) {
		return;
	}
	if (!Input::GetInstance()->TriggerKey(DIK_SPACE)) {
		return;
	}

	// 移動入力があればその方向、なければマウスカーソルの方向へ転がる
	if (moveDirection_.x != 0.0f || moveDirection_.z != 0.0f) {
		rollDirection_ = moveDirection_;
	} else {
		rollDirection_ = aimDirection_;
	}

	isRolling_ = true;
	rollTimer_ = kRollTime;

	// 前転が終わったら止まった状態から動き出す
	velocity_ = {};

	// 転がる方向を即座に向く（モデルの正面は +Z）
	worldTransform_.rotation_.y = std::atan2(rollDirection_.x, rollDirection_.z);
	targetRotationY_ = worldTransform_.rotation_.y;
}

void Player::UpdateRoll() {
	--rollTimer_;

	// 経過割合 0.0 → 1.0
	float t = 1.0f - static_cast<float>(rollTimer_) / static_cast<float>(kRollTime);

	// X軸回りに1回転させて前転に見せる（+方向で前に倒れる）
	worldTransform_.rotation_.x = 2.0f * std::numbers::pi_v<float> * t;

	// 前転終了
	if (rollTimer_ <= 0) {
		isRolling_ = false;
		worldTransform_.rotation_.x = 0.0f;
		rollCooldownTimer_ = kRollCooldown;
	}
}

void Player::UpdateTarget() {
	Input* input = Input::GetInstance();

	// 狙っていた敵が倒されてリストから消えていたら解除
	if (targetEnemy_ && (!enemies_ || std::find(enemies_->begin(), enemies_->end(), targetEnemy_) == enemies_->end() || targetEnemy_->IsDead())) {
		targetEnemy_ = nullptr;
	}

	// カーソルの下の敵（ハイライト表示用）
	hoveredEnemy_ = FindEnemyUnderCursor();

	// 左クリックした瞬間：敵の上ならその敵を指定、地面なら指定なし
	if (input->IsTriggerMouse(0)) {
		targetEnemy_ = hoveredEnemy_;
	}

	// 左クリックを離したら指定を解除
	if (!input->IsPressMouse(0)) {
		targetEnemy_ = nullptr;
	}
}

void Player::Aim() {
	// 狙う位置：敵を指定していればその敵、いなければマウスカーソルの位置
	Vector3 aimPosition;
	if (targetEnemy_) {
		aimPosition = targetEnemy_->GetWorldPosition();
	} else if (!GetMouseWorldPosition(aimPosition)) {
		return;
	}

	// 自キャラから狙う位置へのベクトル（XZ平面）
	Vector3 toAim = calc::Subtract(aimPosition, worldTransform_.translation_);
	toAim.y = 0.0f;

	// 狙う位置が自キャラにほぼ重なっているときは方向を更新しない
	if (calc::Length(toAim) < 0.01f) {
		return;
	}
	aimDirection_ = calc::Normalize(toAim);

	// カーソル方向を向く（モデルの正面は +Z）
	targetRotationY_ = std::atan2(aimDirection_.x, aimDirection_.z);
}

void Player::GetMouseRay(Vector3& outOrigin, Vector3& outDirection) const {
	// マウス座標（クライアント座標, ピクセル）
	const Vector2& mousePosition = Input::GetInstance()->GetMousePosition();

	// スクリーン座標 → 正規化デバイス座標（-1～+1, Yは上が+）
	float ndcX = mousePosition.x / static_cast<float>(WinApp::kWindowWidth) * 2.0f - 1.0f;
	float ndcY = 1.0f - mousePosition.y / static_cast<float>(WinApp::kWindowHeight) * 2.0f;

	// ビュープロジェクション行列の逆行列で、NDC → ワールド座標に戻す
	Matrix4x4 matViewProjection = calc::Multiply(camera_->matView, camera_->matProjection);
	Matrix4x4 matInverseVP = calc::Inverse(matViewProjection);

	// 近クリップ面(z=0)と遠クリップ面(z=1)上の点を求め、カーソルを通るレイを作る
	Vector3 posNear = calc::Transform({ndcX, ndcY, 0.0f}, matInverseVP);
	Vector3 posFar = calc::Transform({ndcX, ndcY, 1.0f}, matInverseVP);

	outOrigin = posNear;
	outDirection = calc::Subtract(posFar, posNear);
}

bool Player::GetMouseWorldPosition(Vector3& outPosition) const {
	Vector3 posNear;
	Vector3 rayDirection;
	GetMouseRay(posNear, rayDirection);

	// レイが地面と平行なら交点なし
	if (std::abs(rayDirection.y) < 0.0001f) {
		return false;
	}

	// レイと平面 y = 自キャラの高さ の交点を求める
	float t = (worldTransform_.translation_.y - posNear.y) / rayDirection.y;
	if (t < 0.0f) {
		return false;
	}
	outPosition = calc::Add(posNear, calc::Multiply(t, rayDirection));
	return true;
}

Enemy* Player::FindEnemyUnderCursor() const {
	if (!enemies_) {
		return nullptr;
	}

	Vector3 origin;
	Vector3 direction;
	GetMouseRay(origin, direction);

	Enemy* nearestEnemy = nullptr;
	float nearestT = std::numeric_limits<float>::max();

	for (Enemy* enemy : *enemies_) {
		if (enemy->IsDead()) {
			continue;
		}

		// 敵のAABBを少し広げる
		AABB aabb = enemy->GetAABB();
		aabb.min = calc::Subtract(aabb.min, {kPickPadding, kPickPadding, kPickPadding});
		aabb.max = calc::Add(aabb.max, {kPickPadding, kPickPadding, kPickPadding});

		// レイとAABBの交差判定（スラブ法）
		// 各軸で「レイが箱の範囲に入っている区間 [tMin, tMax]」を求め、3軸すべてで重なれば当たり
		float tMin = 0.0f;
		float tMax = std::numeric_limits<float>::max();
		const float origins[3] = {origin.x, origin.y, origin.z};
		const float directions[3] = {direction.x, direction.y, direction.z};
		const float mins[3] = {aabb.min.x, aabb.min.y, aabb.min.z};
		const float maxs[3] = {aabb.max.x, aabb.max.y, aabb.max.z};
		bool hit = true;

		for (int axis = 0; axis < 3; ++axis) {
			if (std::abs(directions[axis]) < 0.00001f) {
				// この軸と平行：始点が範囲外なら当たらない
				if (origins[axis] < mins[axis] || origins[axis] > maxs[axis]) {
					hit = false;
					break;
				}
				continue;
			}
			float t1 = (mins[axis] - origins[axis]) / directions[axis];
			float t2 = (maxs[axis] - origins[axis]) / directions[axis];
			if (t1 > t2) {
				std::swap(t1, t2);
			}
			tMin = std::max(tMin, t1);
			tMax = std::min(tMax, t2);
			if (tMin > tMax) {
				hit = false;
				break;
			}
		}

		// 一番手前（カメラに近い）敵を選ぶ
		if (hit && tMin < nearestT) {
			nearestT = tMin;
			nearestEnemy = enemy;
		}
	}

	return nearestEnemy;
}

Player::~Player() {
	for (PlayerBullet* bullet : bullets_) {
		delete bullet;
	}
	bullets_.clear();
	for (Fireball* fireball : fireballs_) {
		delete fireball;
	}
	fireballs_.clear();
	for (FireField* field : fireFields_) {
		delete field;
	}
	fireFields_.clear();
	delete fireParticles_;
}

void Player::Move() {
	Input* input = Input::GetInstance();

	// 入力方向（XZ平面）
	Vector3 direction = {};
	if (input->PushKey(DIK_RIGHT) || input->PushKey(DIK_D)) {
		direction.x += 1.0f;
	}
	if (input->PushKey(DIK_LEFT) || input->PushKey(DIK_A)) {
		direction.x -= 1.0f;
	}
	if (input->PushKey(DIK_UP) || input->PushKey(DIK_W)) {
		direction.z += 1.0f;
	}
	if (input->PushKey(DIK_DOWN) || input->PushKey(DIK_S)) {
		direction.z -= 1.0f;
	}

	moveDirection_ = {};
	if (direction.x != 0.0f || direction.z != 0.0f) {
		// 斜め移動が速くならないよう正規化
		direction = calc::Normalize(direction);
		moveDirection_ = direction;

		velocity_.x += direction.x * kAcceleration;
		velocity_.z += direction.z * kAcceleration;

		// 速度制限（XZ平面の速さで制限）
		float speed = std::sqrt(velocity_.x * velocity_.x + velocity_.z * velocity_.z);
		// 火炎放射中は遅くなる
		float limitSpeed = isChanneling_ ? GetLimitRunSpeed() * kChannelMoveSpeedRate : GetLimitRunSpeed();
		if (speed > limitSpeed) {
			velocity_.x *= limitSpeed / speed;
			velocity_.z *= limitSpeed / speed;
		}

	} else {
		// 入力がなければ減速
		velocity_.x *= (1.0f - kAttenuation);
		velocity_.z *= (1.0f - kAttenuation);
	}

	// 見下ろし型なので高さ方向には動かない
	velocity_.y = 0.0f;
}

void Player::Turn() {
	const float kPi = std::numbers::pi_v<float>;
	// 最短方向に回るよう角度差を -π ~ +π に収める
	float diff = std::remainder(targetRotationY_ - worldTransform_.rotation_.y, 2.0f * kPi);
	worldTransform_.rotation_.y += diff * kTurnRate;
}

Vector3 Player::CornerPosition(const Vector3& center, Corner corner) {
	Vector3 offsetTable[kNumCorner] = {
	    {+kWidth / 2.0f, 0.0f, -kWidth / 2.0f}, // kRightNear
	    {-kWidth / 2.0f, 0.0f, -kWidth / 2.0f}, // kLeftNear
	    {+kWidth / 2.0f, 0.0f, +kWidth / 2.0f}, // kRightFar
	    {-kWidth / 2.0f, 0.0f, +kWidth / 2.0f}, // kLeftFar
	};

	const Vector3& offset = offsetTable[static_cast<uint32_t>(corner)];
	return {center.x + offset.x, center.y + offset.y, center.z + offset.z};
}

// マップ衝突判定の主処理
void Player::MapCollision(CollisionMapInfo& info) {
	MapCollisionFar(info);
	MapCollisionNear(info);
	MapCollisionRight(info);
	MapCollisionLeft(info);
}

// 奥(+Z)方向の当たり判定
void Player::MapCollisionFar(CollisionMapInfo& info) {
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
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z + kWidth / 2.0f});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z + info.move.z + kWidth / 2.0f});

		if (indexSetNow.y != indexSet.y) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveZ = rect.bottom - pos.z - (kWidth / 2.0f + kBlank);
			info.move.z = std::max(0.0f, moveZ);
			info.hitWallZ = true;
		}
	}
}

// 手前(-Z)方向の当たり判定
void Player::MapCollisionNear(CollisionMapInfo& info) {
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
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z - kWidth / 2.0f});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x, 0.0f, pos.z + info.move.z - kWidth / 2.0f});

		if (indexSetNow.y != indexSet.y) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveZ = rect.top + (kWidth / 2.0f + kBlank) - pos.z;
			info.move.z = std::min(0.0f, moveZ);
			info.hitWallZ = true;
		}
	}
}

// 右(+X)方向の当たり判定
void Player::MapCollisionRight(CollisionMapInfo& info) {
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
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x + kWidth / 2.0f, 0.0f, pos.z});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x + info.move.x + kWidth / 2.0f, 0.0f, pos.z + info.move.z});

		if (indexSetNow.x != indexSet.x) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveX = rect.left - (kWidth / 2.0f) - kBlank - pos.x;
			info.move.x = std::max(0.0f, moveX);
			info.hitWallX = true;
		}
	}
}

// 左(-X)方向の当たり判定
void Player::MapCollisionLeft(CollisionMapInfo& info) {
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
		MapChipField::IndexSet indexSetNow = mapChipField_->GetMapChipIndexByPosition({pos.x - kWidth / 2.0f, 0.0f, pos.z});
		indexSet = mapChipField_->GetMapChipIndexByPosition({pos.x + info.move.x - kWidth / 2.0f, 0.0f, pos.z + info.move.z});

		if (indexSetNow.x != indexSet.x) {
			MapChipField::Rect rect = mapChipField_->GetRectByIndex(indexSet.x, indexSet.y);
			float moveX = rect.right + (kWidth / 2.0f) + kBlank - pos.x;
			info.move.x = std::min(0.0f, moveX);
			info.hitWallX = true;
		}
	}
}

// 判定結果を反映して移動させる
void Player::ApplyMove(const CollisionMapInfo& info) {
	worldTransform_.translation_.x += info.move.x;
	worldTransform_.translation_.z += info.move.z;
}

// 壁に接触している場合の処理
void Player::OnWallCollision(const CollisionMapInfo& info) {
	if (info.hitWallX) {
		velocity_.x *= (1.0f - kAttenuationWall);
	}
	if (info.hitWallZ) {
		velocity_.z *= (1.0f - kAttenuationWall);
	}
}

// --- ワールド座標の取得 ---
Vector3 Player::GetWorldPosition() {
	Vector3 worldPos;
	worldPos.x = worldTransform_.matWorld_.m[3][0];
	worldPos.y = worldTransform_.matWorld_.m[3][1];
	worldPos.z = worldTransform_.matWorld_.m[3][2];
	return worldPos;
}

// --- AABBの計算と取得 ---
AABB Player::GetAABB() {
	Vector3 worldPos = GetWorldPosition();
	AABB aabb;
	aabb.min = {worldPos.x - kWidth / 2.0f, worldPos.y - kHeight / 2.0f, worldPos.z - kWidth / 2.0f};
	aabb.max = {worldPos.x + kWidth / 2.0f, worldPos.y + kHeight / 2.0f, worldPos.z + kWidth / 2.0f};
	return aabb;
}

// --- 衝突応答処理 ---
void Player::OnCollision(const Enemy* enemy) {
	// 敵に触れたら接触ダメージを受ける
	TakeDamage(enemy->GetContactDamage());
}

void Player::TakeDamage(int32_t damage) {
	// 無敵中・前転中・死亡後はダメージを受けない
	if (IsInvincible() || isRolling_ || isDead_) {
		return;
	}

	hp_ -= damage;
	invincibleTimer_ = kInvincibleTime;
	SoundManager::GetInstance()->PlaySe(Se::kPlayerHurt);

	// HPが0になったら死亡
	if (hp_ <= 0) {
		hp_ = 0;
		isDead_ = true;
	}
}

void Player::Draw() {
	// 無敵中は4フレームごとに表示・非表示を切り替えて点滅
	bool isVisible = !IsInvincible() || (invincibleTimer_ / 4) % 2 == 0;
	if (isVisible) {
		model_->Draw(worldTransform_, *camera_);
		// 両腕と杖
		if (modelArm_) {
			modelArm_->Draw(rightArmWorldTransform_, *camera_);
			modelArm_->Draw(leftArmWorldTransform_, *camera_);
		}
		if (modelStaff_) {
			modelStaff_->Draw(staffWorldTransform_, *camera_, &staffColor_);
		}
	}

	// 弾の描画
	for (PlayerBullet* bullet : bullets_) {
		bullet->Draw();
	}

	// 火炎球の描画
	for (Fireball* fireball : fireballs_) {
		fireball->Draw();
	}

	// 火炎放射の炎
	if (flameJetBlend_ >= 0.01f && skillModels_.flameJet) {
		skillModels_.flameJet->Draw(flameJetTransform_, *camera_, &flameJetColor_);
	}

	// 炎の描画
	if (fireParticles_) {
		fireParticles_->Draw();
	}
}
