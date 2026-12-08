#pragma once
#include "KamataEngine.h"
#include "CollisionMapInfo.h"
#include "PlayerBullet.h"
#include "SkillUpgrade.h"
#include <array>
#include <cassert>
#include <list>

class MapChipField;
class Enemy;
class Fireball;
class FireField;
class AttackEffects;
class FireParticles;

class Player {
public:
	// スキルの種類
	enum SkillId {
		kSkillFlamethrower, // Q: 火炎放射（押している間）
		kSkillFireball,     // E: 火炎球
		kSkillFireRing,     // R: 炎の円
		kNumSkills
	};

	void Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, MapChipField* mapChipField, const KamataEngine::Vector3& position);
	void Update();
	void Draw();

	// 杖と腕のモデルを設定。体とは別に描き、攻撃のときに右腕（肩）と杖（手首）を回して杖を振る
	// armModel は左右の腕に同じものを使う
	void SetArmModels(KamataEngine::Model* staffModel, KamataEngine::Model* armModel) {
		modelStaff_ = staffModel;
		modelArm_ = armModel;
	}

	// 弾のモデルを設定
	void SetBulletModel(KamataEngine::Model* model) { modelBullet_ = model; }
	// 攻撃の演出（閃光・火花・画面の揺れ）を出す先
	void SetAttackEffects(AttackEffects* effects) { attackEffects_ = effects; }
	// スキルに使うモデル
	struct SkillModels {
		KamataEngine::Model* flame = nullptr;    // 炎の舌（炎のパーティクル）
		KamataEngine::Model* fireball = nullptr; // 火炎球
		KamataEngine::Model* flameJet = nullptr; // 火炎放射の炎
	};
	// スキルの初期化（スキルのモデルを渡す）
	void InitializeSkills(const SkillModels& models);
	// 狙える敵のリストを設定（GameScene が持つリストを参照する）
	void SetEnemies(const std::list<Enemy*>* enemies) { enemies_ = enemies; }
	// 狙っている敵（いなければ nullptr）
	const Enemy* GetTargetEnemy() const { return targetEnemy_; }
	// カーソルが乗っている敵（いなければ nullptr）
	const Enemy* GetHoveredEnemy() const { return hoveredEnemy_; }

	// 弾リストを取得
	const std::list<PlayerBullet*>& GetBullets() const { return bullets_; }

	~Player();

	const KamataEngine::Vector3& GetTranslation() const { return worldTransform_.translation_; }
	void SetTranslation(const KamataEngine::Vector3& translation) { worldTransform_.translation_ = translation; }
	const KamataEngine::WorldTransform& GetWorldTransform() const { return worldTransform_; }
	const KamataEngine::Vector3& GetVelocity() const { return velocity_; }
	// 前のフレームで実際に動いた量（壁に当たって止まっていれば 0）
	const KamataEngine::Vector3& GetMoveAmount() const { return moveAmount_; }

	void SetMapChipField(MapChipField* mapChipField) { mapChipField_ = mapChipField; }

	KamataEngine::Vector3 GetWorldPosition();
	AABB GetAABB();

	void OnCollision(const Enemy* enemy);

	bool IsDead() const { return isDead_; }

	// やられる演出用：今の姿の部品（体・両腕・杖）のモデルと行列
	KamataEngine::Model* GetBodyModel() const { return model_; }
	KamataEngine::Model* GetArmModel() const { return modelArm_; }
	KamataEngine::Model* GetStaffModel() const { return modelStaff_; }
	const KamataEngine::WorldTransform& GetRightArmWorldTransform() const { return rightArmWorldTransform_; }
	const KamataEngine::WorldTransform& GetLeftArmWorldTransform() const { return leftArmWorldTransform_; }
	const KamataEngine::WorldTransform& GetStaffWorldTransform() const { return staffWorldTransform_; }

	// ダメージを受ける
	void TakeDamage(int32_t damage);

	int32_t GetHp() const { return hp_; }
	int32_t GetMaxHp() const;
	// HPを回復する（最大HPを超えない）
	void Heal(int32_t amount);
	bool IsInvincible() const { return invincibleTimer_ > 0; }
	bool IsRolling() const { return isRolling_; }

	// MP
	float GetMp() const { return mp_; }
	float GetMaxMp() const;

	// ---- スキル強化（ステージ中のみ） ----
	// 強化する（段階を1つ上げる）
	void ApplyUpgrade(UpgradeId id);
	// 今の強化段階（0 = 未強化）
	int32_t GetUpgradeLevel(UpgradeId id) const { return upgradeLevels_[id]; }
	// まだ強化できるか（最大段階に達していないか）
	bool CanUpgrade(UpgradeId id) const { return upgradeLevels_[id] < GetUpgradeInfo(id).maxLevel; }

	// スキルの状態（UI表示用）
	// クールダウンの残り割合（1.0 = 使った直後, 0.0 = 使える）
	float GetSkillCooldownRatio(SkillId skill) const;
	// クールダウンの残り<フレーム>（0 = 使える）
	int32_t GetSkillCooldownRemaining(SkillId skill) const { return skillCooldownTimers_[skill]; }
	// スキルを使うのに十分なMPがあるか
	bool HasEnoughMp(SkillId skill) const;
	// 火炎放射中か
	bool IsChanneling() const { return isChanneling_; }
	// 火炎放射を止め、炎のモデルもすぐ消す（強化選択画面・クリア画面でゲームが止まるとき用。
	// 止まっている間は Update が呼ばれないので、炎が出たまま固まらないようにする）
	void StopChanneling();

private:
	// 上から見たときの4つの角（Far = 奥(+Z), Near = 手前(-Z)）
	enum Corner {
		kRightNear, // 右手前
		kLeftNear,  // 左手前
		kRightFar,  // 右奥
		kLeftFar,   // 左奥
		kNumCorner  // 要素数
	};

	void Move();

	// 攻撃（弾の発射）
	void Attack();

	// スキルの更新（入力・発動・MP回復）
	void UpdateSkills();
	// 火炎放射（押している間、毎フレーム呼ばれる）
	void UpdateFlamethrower();
	// 火炎放射の炎のモデル（杖の先から噴き出す。止めるとすぼまって消える）
	void UpdateFlameJet();

	// 前転の開始判定
	void StartRoll();
	// 前転中の更新（回転演出と終了判定）
	void UpdateRoll();

	// マウスカーソルの方向を狙う
	void Aim();

	// マウスカーソルを通るレイ（始点と方向）を求める
	void GetMouseRay(KamataEngine::Vector3& outOrigin, KamataEngine::Vector3& outDirection) const;

	// マウスカーソルが指している地面（自キャラと同じ高さの平面）上の座標を求める
	bool GetMouseWorldPosition(KamataEngine::Vector3& outPosition) const;

	// マウスカーソルの下にいる敵を探す（いなければ nullptr）
	Enemy* FindEnemyUnderCursor() const;

	// 狙う敵の更新（敵の上で左クリックしたら、その敵を狙い続ける）
	void UpdateTarget();

	// 進行方向へ向きを補間する
	void Turn();

	// ---- 杖を振る動き ----
	// 杖の動きの種類
	enum class StaffMotion {
		kNone,     // 動きなし（構え）
		kSwing,    // 通常攻撃：前へ素早く振る
		kBigSwing, // 火炎球：大きく振りかぶってから振り下ろす
		kRaise,    // 炎の円：高く掲げてから地面へ突き下ろす
	};
	// 杖の動きを始める
	void StartStaffMotion(StaffMotion motion);
	// 杖・左腕の角度を更新し、行列を計算する（体の行列が決まった後に呼ぶ）
	void UpdateArms();
	// 振りかぶりの途中で放つスキル（火炎球・炎の円）を、振り下ろしたときに発動する
	void UpdatePendingSkill();
	// 火炎球を発射する
	void LaunchFireball();
	// 炎の円を出す
	void LaunchFireRing();

	// ---- 強化を反映した能力値 ----
	int32_t GetFireInterval() const;      // 通常攻撃の発射間隔<フレーム>
	int32_t GetBulletDamage() const;      // 通常攻撃のダメージ
	int32_t GetBulletCount() const;       // 通常攻撃で一度に撃つ弾の数
	float GetFlameRange() const;          // 火炎放射の届く距離
	int32_t GetFlameDamage() const;       // 火炎放射の1回のダメージ
	float GetSkillMpCost(SkillId skill) const;    // スキルのMP消費（火炎放射は1フレームあたり）
	int32_t GetSkillCooldown(SkillId skill) const; // スキルのクールダウン<フレーム>
	float GetMpRegen() const;             // MP回復量（1フレームあたり）
	float GetLimitRunSpeed() const;       // 移動の最高速度

	// 判定結果を反映して移動
	void ApplyMove(const CollisionMapInfo& info);

	// 壁に接触している場合の処理
	void OnWallCollision(const CollisionMapInfo& info);

	// 角の座標計算関数
	KamataEngine::Vector3 CornerPosition(const KamataEngine::Vector3& center, Corner corner);

	// マップ衝突判定の主関数
	void MapCollision(CollisionMapInfo& info);

	// 各方向の衝突判定小分け関数
	void MapCollisionFar(CollisionMapInfo& info);   // 奥 (+Z)
	void MapCollisionNear(CollisionMapInfo& info);  // 手前 (-Z)
	void MapCollisionRight(CollisionMapInfo& info); // 右 (+X)
	void MapCollisionLeft(CollisionMapInfo& info);  // 左 (-X)

	KamataEngine::WorldTransform worldTransform_;
	KamataEngine::Model* model_ = nullptr;
	KamataEngine::Camera* camera_ = nullptr;

	KamataEngine::Vector3 velocity_ = {};
	// 実際に動いた量（壁との当たり判定の後の移動量）
	KamataEngine::Vector3 moveAmount_ = {};

	MapChipField* mapChipField_ = nullptr;

	// 向きたい角度（Y軸回転）
	float targetRotationY_ = 0.0f;
	// 旋回の補間率（1フレームあたり）
	static inline const float kTurnRate = 0.3f;

	static inline const float kAcceleration = 0.035f; // 加速（4フレームほどで最高速度になる）
	static inline const float kAttenuation = 0.2f;
	// 移動の最高速度<マス/フレーム>（一番速い群れ型のスライム 0.11 より速く、走れば逃げられる）
	static inline const float kLimitRunSpeed = 0.14f;

	// キャラクターの当たり判定サイズ（X幅・Z奥行き・Y高さ）
	static inline const float kWidth = 0.8f;
	static inline const float kHeight = 0.8f;

	static inline const float kBlank = 0.005f;

	// 壁接触時の速度減衰率
	static inline const float kAttenuationWall = 0.2f;

	bool isDead_ = false;

	// HP
	static inline const int32_t kMaxHp = 100;
	int32_t hp_ = kMaxHp;

	// 被弾後の無敵時間<フレーム>（この間は点滅し、ダメージを受けない）
	static inline const int32_t kInvincibleTime = 45;
	int32_t invincibleTimer_ = 0;

	// MP
	static inline const float kMaxMp = 100.0f;
	static inline const float kMpRegen = 0.12f; // 1フレームあたりの回復量（火炎放射中は回復しない）
	float mp_ = kMaxMp;

	// スキルごとの設定
	// 火炎放射: 押している間MPを消費、クールダウンなし
	// 火炎球・炎の円: 使うときにMPを消費し、クールダウンが始まる
	static inline const std::array<float, kNumSkills> kSkillMpCost = {0.6f, 25.0f, 40.0f}; // 火炎放射は1フレームあたり
	static inline const std::array<int32_t, kNumSkills> kSkillCooldown = {0, 90, 360};      // <フレーム>
	std::array<int32_t, kNumSkills> skillCooldownTimers_ = {};

	// スキル強化の段階（UpgradeId ごと）
	std::array<int32_t, kNumUpgrades> upgradeLevels_ = {};

	// ---- 強化1段階あたりの効果 ----
	static inline const std::array<int32_t, 4> kFireIntervalTable = {10, 9, 8, 7}; // 連射速度アップの段階ごとの発射間隔
	static inline const int32_t kBulletDamage = 10;            // 通常攻撃のダメージ（強化前）
	static inline const int32_t kBulletDamagePerLevel = 3;
	static inline const float kBulletSpreadDeg = 15.0f;        // 弾数アップ時の弾どうしの角度<度>
	static inline const float kFlameRangePerLevel = 1.0f;
	static inline const int32_t kFlameDamagePerLevel = 1;
	static inline const float kFlameMpCostCutPerLevel = 0.2f;  // MP消費 -20%
	static inline const float kFireballRadiusPerLevel = 0.7f;
	static inline const int32_t kFireballDamagePerLevel = 12;
	static inline const float kFireballMultiSpreadDeg = 20.0f;  // 三連火炎球の角度<度>
	static inline const float kFireRingRadiusPerLevel = 1.0f;
	static inline const int32_t kFireRingDamagePerLevel = 3;
	static inline const float kFireRingCooldownCutPerLevel = 0.25f; // クールダウン -25%
	static inline const int32_t kFireRingDurationPerLevel = 60;     // 持続 +1秒
	static inline const int32_t kMaxHpPerLevel = 25;
	static inline const float kMaxMpPerLevel = 25.0f;
	static inline const float kMpRegenRatePerLevel = 0.3f;     // MP回復速度 +30%
	static inline const float kMoveSpeedRatePerLevel = 0.1f;   // 移動速度 +10%

	// 火炎放射
	bool isChanneling_ = false;
	// 火炎放射の音を鳴らしているか（押し始め・離したときに音を切り替える）
	bool isFlameSoundPlaying_ = false;
	// 火炎放射の音を、火炎放射しているかどうかに合わせる
	void UpdateFlameSound();
	int32_t flameTickTimer_ = 0;
	static inline const float kFlameRange = 4.0f;           // 届く距離
	static inline const float kFlameHalfAngleDeg = 25.0f;   // 扇形の半分の角度<度>
	static inline const int32_t kFlameTickInterval = 6;     // ダメージ間隔<フレーム>
	static inline const int32_t kFlameDamage = 2;           // 1回のダメージ
	static inline const float kChannelMoveSpeedRate = 0.5f; // 火炎放射中の移動速度の倍率
	static inline const int32_t kFlameSparkCount = 12;      // 火炎放射で1フレームに出す火の粉の数

	// 火炎球・炎の円・炎の見た目
	SkillModels skillModels_;
	FireParticles* fireParticles_ = nullptr;
	// 火炎放射の炎のモデル
	KamataEngine::WorldTransform flameJetTransform_;
	KamataEngine::ObjectColor flameJetColor_;
	float flameJetBlend_ = 0.0f; // 炎の伸び具合（0 = 消えている → 1 = 伸びきった）
	static inline const float kFlameJetRate = 0.35f;     // 伸び縮みの速さ
	static inline const float kFlameJetLength = 0.9f;    // 届く距離に対する炎の長さの割合
	static inline const float kFlameJetModelRadius = 0.42f; // モデルの先の半径（長さ 1 のとき）
	static inline const float kFlameJetFlatten = 0.6f;   // 縦の太さの割合（扇形に横へ広がって見えるように）
	std::list<Fireball*> fireballs_;
	std::list<FireField*> fireFields_;

	// 移動の入力方向（XZ平面の単位ベクトル。入力なしなら0）
	KamataEngine::Vector3 moveDirection_ = {};

	// 前転
	bool isRolling_ = false;
	KamataEngine::Vector3 rollDirection_ = {}; // 転がる方向
	int32_t rollTimer_ = 0;                    // 前転の残り時間<フレーム>
	int32_t rollCooldownTimer_ = 0;            // 次に前転できるまでの時間<フレーム>
	static inline const int32_t kRollTime = 18;        // 前転にかかる時間<フレーム>
	static inline const float kRollSpeed = 0.35f;      // 前転中の移動速度（18フレームで約6マス）
	static inline const int32_t kRollCooldown = 20;    // 前転後の再使用待ち<フレーム>

	// ---- 杖と腕 ----
	KamataEngine::Model* modelStaff_ = nullptr; // 杖（握る位置が原点）
	KamataEngine::Model* modelArm_ = nullptr;   // 腕（肩が原点）。左右で共通
	KamataEngine::WorldTransform staffWorldTransform_;
	KamataEngine::WorldTransform rightArmWorldTransform_;
	KamataEngine::WorldTransform leftArmWorldTransform_;
	// 肩の位置（体の中心から）と、肩から見た手の位置（モデルを作ったときの値と同じ）
	static inline const KamataEngine::Vector3 kRightShoulder = {0.16f, 0.12f, 0.0f};
	static inline const KamataEngine::Vector3 kLeftShoulder = {-0.16f, 0.12f, 0.0f};
	static inline const KamataEngine::Vector3 kHandOffset = {0.0f, -0.20f, 0.07f};
	// 角度<ラジアン>
	//   腕の角度：+ で腕を前に上げる（0 = 真下、約1.57 = 真正面、約3.1 = 真上）
	//   杖の傾き：+ で杖の先が前に倒れる（0 = まっすぐ立てる、約1.57 = 真正面を指す）
	static inline const float kArmRestAngle = 0.2f;       // 構え（右腕）
	static inline const float kStaffRestTilt = 0.1f;      // 構え（杖）
	static inline const float kArmChannelAngle = 1.3f;    // 火炎放射中：腕を前に出す
	static inline const float kStaffChannelTilt = 1.5f;   // 火炎放射中：杖を前に向ける
	static inline const float kLeftArmRestAngle = 0.2f;   // 左腕の構え
	static inline const float kLeftArmChannelAngle = 1.0f; // 火炎放射中は左手も前に出す
	static inline const float kArmSpreadAngle = 0.15f;    // 腕を体から少し外に開く角度（Z軸回り）
	// 動きごとの時間<フレーム>
	static inline const int32_t kSwingTime = 9;
	static inline const int32_t kBigSwingTime = 22;
	static inline const int32_t kRaiseTime = 26;
	StaffMotion staffMotion_ = StaffMotion::kNone;
	int32_t staffMotionTimer_ = 0;
	int32_t staffMotionTime_ = 1;
	float rightArmAngle_ = kArmRestAngle;
	float staffTilt_ = kStaffRestTilt;
	float leftArmAngle_ = kLeftArmRestAngle;
	int32_t idleTimer_ = 0; // 構えの揺れ用

	// 振り下ろしたときに発動するスキル
	enum class PendingSkill { kNone, kFireball, kFireRing };
	PendingSkill pendingSkill_ = PendingSkill::kNone;
	int32_t pendingSkillTimer_ = 0;
	// ---- 攻撃の演出 ----
	AttackEffects* attackEffects_ = nullptr;
	// 杖の先の宝石の位置（ワールド座標）
	KamataEngine::Vector3 GetStaffTipPosition() const;
	// 振りかぶっている間、杖の先に炎が集まる
	void UpdateCastGather();
	KamataEngine::ObjectColor staffColor_; // 杖の色（魔法を使うと光る）
	float staffGlow_ = 0.0f;               // 杖の光の強さ（0 = 光らない → 1 = 最大）
	static inline const KamataEngine::Vector3 kStaffTipOffset = {0.0f, 0.33f, 0.0f}; // 杖のモデルの宝石の位置
	static inline const float kStaffGlowDecay = 0.88f; // 杖の光が弱まる割合（1フレームごと）

	static inline const int32_t kFireballCastDelay = 7;  // 火炎球：振りかぶってから振り下ろすまで<フレーム>
	static inline const int32_t kFireRingCastDelay = 12; // 炎の円：掲げてから突き下ろすまで<フレーム>

	// 弾
	KamataEngine::Model* modelBullet_ = nullptr;
	std::list<PlayerBullet*> bullets_;
	// 敵の指定
	const std::list<Enemy*>* enemies_ = nullptr;
	Enemy* targetEnemy_ = nullptr;  // 左クリックで指定した敵
	Enemy* hoveredEnemy_ = nullptr; // カーソルが乗っている敵
	// クリック判定を敵の当たり判定より少し大きくして選びやすくする
	static inline const float kPickPadding = 0.3f;

	// 狙っている方向（XZ平面の単位ベクトル）
	KamataEngine::Vector3 aimDirection_ = {0.0f, 0.0f, 1.0f};
	// 弾の速さ
	static inline const float kBulletSpeed = 0.5f;
	// 発射間隔<フレーム>
	static inline const int32_t kFireInterval = 10;
	int32_t fireTimer_ = 0;
};
