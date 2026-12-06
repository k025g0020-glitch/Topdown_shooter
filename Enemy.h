#pragma once
#include "KamataEngine.h"
#include "CollisionMapInfo.h"
#include "EnemyCorpse.h"
#include <array>
#include <cassert>
#include <functional>
#include <list>

class MapChipField;
class Player;
class EnemyBullet;
class FireParticles;

class Enemy {
public:
	// 敵の種類
	enum class Type {
		kChaser,  // 近接型：自キャラに近づいてきて体当たり
		kShooter, // 遠距離型：距離をとりながら弾を撃ってくる
		kSwarm,   // 群れ型：体力は少ないが、大量に固まって襲ってくる
		kBoss,    // ボス：ボス部屋で待ち構え、複数の攻撃パターンを使う
	};

	void Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, MapChipField* mapChipField, const KamataEngine::Vector3& position, Type type);

	// 自キャラ（追いかける・狙う相手）を設定
	void SetPlayer(const Player* player) { player_ = player; }
	// 敵リスト（仲間と重ならないようにするため）を設定
	void SetEnemies(const std::list<Enemy*>* enemies) { enemies_ = enemies; }
	// 遠距離型が撃つ弾の追加先とモデルを設定
	void SetBulletList(std::list<EnemyBullet*>* bullets, KamataEngine::Model* bulletModel) {
		enemyBullets_ = bullets;
		modelBullet_ = bulletModel;
	}

	// 二足歩行の敵（骸骨の戦士・ボス）の手足のモデル
	// 歩くときに脚と腕を動かすため、胴体とは別のモデルになっている
	struct LimbModels {
		KamataEngine::Model* thigh = nullptr; // 太もも（付け根が原点）
		KamataEngine::Model* shin = nullptr;  // すねと足（ひざが原点）
		KamataEngine::Model* arm = nullptr;   // 腕（肩が原点）
	};
	void SetLimbModels(const LimbModels& limbModels) { limbModels_ = limbModels; }

	// 闇の魔術師の部品のモデル（ローブの裾・両腕・魔法の玉を動かすため、胴体とは別のモデル）
	struct MageModels {
		KamataEngine::Model* hem = nullptr;  // ローブの裾（腰が原点）
		KamataEngine::Model* arms = nullptr; // 両腕（肩の高さが原点）
		KamataEngine::Model* orb = nullptr;  // 魔法の玉（中心が原点）
	};
	void SetMageModels(const MageModels& mageModels) { mageModels_ = mageModels; }

	// ボスの攻撃演出に使うもの（火の粉、画面の揺れ）
	struct BossFx {
		FireParticles* particles = nullptr;         // 火の粉（GameScene が更新・描画する）
		std::function<void(float, int32_t)> shake;  // 画面を揺らす（強さ, フレーム数）
	};
	void SetBossFx(const BossFx& bossFx) { bossFx_ = bossFx; }

	Type GetType() const { return type_; }
	// 効果音の音量の倍率（自キャラから遠いほど小さい。画面外ではほぼ聞こえない）
	float GetSoundVolume() const;

	// 倒れる演出の設定を作る（倒された瞬間の姿の部品・位置・向き）
	// knockDirection: 吹き飛ぶ向き（XZ平面の単位ベクトル）
	EnemyCorpse::Setup MakeCorpseSetup(const KamataEngine::Vector3& knockDirection) const;

	// ---- ボス用 ----
	// ボス戦を開始する（眠っているボスが目を覚ます）
	void StartBossBattle();
	// 目を覚ましているか（眠っている間は攻撃してこず、ダメージも受けない）
	bool IsBossAwake() const { return type_ == Type::kBoss && bossState_ != BossState::kSleep; }
	int32_t GetMaxHp() const { return param_.maxHp; }
	// 倒したときにもらえる経験値
	int32_t GetExperience() const { return param_.experience; }
	// 手下を呼び出すときの生成処理を設定（GameScene が敵を生成する）
	void SetSpawnCallback(std::function<void(Type, const KamataEngine::Vector3&)> callback) { spawnCallback_ = callback; }

	// 所属する集団の番号を設定（-1 なら集団に属さない）
	void SetGroupId(int32_t groupId) { groupId_ = groupId; }
	int32_t GetGroupId() const { return groupId_; }

	// 自キャラに気づく。同じ集団の仲間にも知らせて、全員で向かってくる
	void BecomeAggro();
	void Update();
	void Draw();

	const KamataEngine::Vector3& GetTranslation() const { return worldTransform_.translation_; }
	void SetTranslation(const KamataEngine::Vector3& translation) { worldTransform_.translation_ = translation; }
	const KamataEngine::WorldTransform& GetWorldTransform() const { return worldTransform_; }
	const KamataEngine::Vector3& GetVelocity() const { return velocity_; }

	void SetMapChipField(MapChipField* mapChipField) { mapChipField_ = mapChipField; }

	KamataEngine::Vector3 GetWorldPosition() const;
	AABB GetAABB();

	void OnCollision(const Player* player);
	// ダメージを受ける（弾・スキル共通）
	void TakeDamage(int32_t damage);

	bool IsDead() const { return isDead_; }

	// カーソルが乗っている・狙われているときに明るく表示する
	void SetHighlighted(bool highlighted) { isHighlighted_ = highlighted; }
	int32_t GetHp() const { return hp_; }
	// 接触したときに自キャラに与えるダメージ
	int32_t GetContactDamage() const { return param_.contactDamage; }

private:
	// 上から見たときの4つの角（Far = 奥(+Z), Near = 手前(-Z)）
	enum Corner {
		kRightNear, // 右手前
		kLeftNear,  // 左手前
		kRightFar,  // 右奥
		kLeftFar,   // 左奥
		kNumCorner  // 要素数
	};

	// 種類ごとの行動（移動の目標速度を決める）
	void Think();
	// 弾を1発撃つ（direction: XZ平面の単位ベクトル）
	void FireBullet(const KamataEngine::Vector3& direction, float speed);
	// 攻撃の溜め中なら溜めの進み具合（0→1）、溜め中でなければ -1
	float GetChargeRatio() const;

	// ---- ボスの行動（EnemyBoss.cpp） ----
	void ThinkBoss();
	// 次の攻撃を選んで溜めを始める
	void StartNextBossAction();
	// 攻撃を終えて追いかけ状態に戻る
	void EndBossAction();
	// HPが半分以下になったら第2段階（攻撃が激しくなる）
	bool IsBossPhase2() const { return hp_ <= param_.maxHp / 2; }
	// 遠距離型の攻撃（溜めてから弾を撃つ）
	void UpdateShoot(float distanceToPlayer);
	// 仲間と重ならないよう離れる力
	KamataEngine::Vector3 CalcSeparation() const;

	// 判定結果を反映して移動
	void ApplyMove(const CollisionMapInfo& info);

	// ---- 二足歩行のアニメーション ----
	// 手足を動かして歩く種類か
	bool IsBiped() const { return type_ == Type::kChaser || type_ == Type::kBoss; }
	// 歩く周期を進める（speed: 今の移動の速さ）
	void UpdateWalkCycle(float speed);
	// 胴体と手足の行列を計算する（scale, translation: 見た目の大きさと位置）
	void UpdateBipedMatrices(const KamataEngine::Vector3& scale, const KamataEngine::Vector3& translation);

	// ---- 闇の魔術師のアニメーション ----
	bool HasMageParts() const { return type_ == Type::kShooter && mageModels_.hem && mageModels_.arms && mageModels_.orb; }
	// 体の傾き・腕の持ち上げ・玉の回転を進める
	void UpdateMagePose();
	// 胴体・裾・腕・玉の行列を計算する
	void UpdateMageMatrices(const KamataEngine::Vector3& scale, const KamataEngine::Vector3& translation);

	// ---- スライムのアニメーション ----
	// 跳ねる周期を進める
	void UpdateSlimeHop(float speed);
	// 跳ねる周期のどこにいるかで、移動の速さを変える（空中で進み、地面では止まり気味）
	float GetSlimeMoveFactor() const;
	// 跳ねる高さ・つぶれ具合（正でつぶれる、負でのびる）・前への傾きを計算する
	void CalcSlimePose(float& height, float& squash, float& lean) const;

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
	MapChipField* mapChipField_ = nullptr;

	// 種類ごとのパラメータ
	struct Param {
		int32_t maxHp;          // 最大HP
		int32_t contactDamage;  // 接触ダメージ
		float speed;            // 最高速度
		float detectRange;      // 自キャラに気づく距離
		float scale;            // 見た目の大きさ
		float width;            // 当たり判定の幅・奥行き
		KamataEngine::Vector4 color; // 色
		int32_t experience;     // 倒したときの経験値
	};
	static Param GetParam(Type type);

	Type type_ = Type::kChaser;
	Param param_ = {};

	const Player* player_ = nullptr;
	const std::list<Enemy*>* enemies_ = nullptr;

	// 自キャラに気づいたか（一度気づいたら追い続ける。攻撃を受けても気づく）
	bool isAggro_ = false;
	// 所属する集団の番号
	int32_t groupId_ = -1;

	// 向きたい角度（Y軸回転）と旋回の補間率
	float targetRotationY_ = 0.0f;
	static inline const float kTurnRate = 0.2f;

	// 目標速度へ近づける割合（加速のなめらかさ）
	static inline const float kAccelRate = 0.15f;

	// 仲間と離れる処理の距離と強さ
	static inline const float kSeparationRadius = 0.9f;
	static inline const float kSeparationPower = 0.08f;

	// 遠距離型の攻撃
	std::list<EnemyBullet*>* enemyBullets_ = nullptr;
	KamataEngine::Model* modelBullet_ = nullptr;
	static inline const float kShooterNearDistance = 5.0f; // これより近いと離れる
	static inline const float kShooterFarDistance = 8.0f;  // これより遠いと近づく
	// 光らせる色（モデルの色に掛け算するので、1 より大きいと明るくなる）
	static inline const KamataEngine::Vector4 kHighlightColor = {1.6f, 1.6f, 0.7f, 1.0f};  // カーソルが乗っている・狙っている
	static inline const KamataEngine::Vector4 kChargeFlashColor = {2.5f, 2.5f, 2.5f, 1.0f}; // 攻撃の溜め（白く光る）
	static inline const KamataEngine::Vector4 kHitFlashColor = {2.2f, 0.5f, 0.4f, 1.0f};   // 被弾（赤く光る）
	// 種類ごとの見た目の動き
	static inline const float kFloatHeight = 0.08f;      // 闇の魔術師が浮く高さ
	static inline const float kFloatAmplitude = 0.04f;   // 上下に揺れる幅
	static inline const float kSlimeSquashIdle = 0.04f;   // スライムの弾み（止まっているとき）

	static inline const int32_t kShootInterval = 80;       // 撃つ間隔<フレーム>
	static inline const int32_t kShootChargeTime = 30;     // 撃つ前の溜め<フレーム>（この間は止まって光る）
	static inline const float kEnemyBulletSpeed = 0.18f;
	int32_t shootTimer_ = kShootInterval;

	// ---- ボス ----
	enum class BossState {
		kSleep,  // 眠っている（ボス戦開始まで）
		kWake,   // 目を覚ます演出
		kChase,  // ゆっくり追いかける
		kCharge, // 攻撃前の溜め（白く点滅）
		kRadial, // 全方位に弾をばらまく
		kFan,    // 自キャラに向けて扇状に弾を撃つ
		kDash,   // 自キャラに向かって突進
		kStun,   // 突進後のすき（攻撃のチャンス）
		kSummon, // 手下（群れ型）を呼び出す
	};
	BossState bossState_ = BossState::kSleep;
	BossState bossPendingAction_ = BossState::kRadial; // 溜めの後に行う攻撃
	int32_t bossTimer_ = 0;
	int32_t bossChargeDuration_ = 1; // 今回の溜めの長さ
	int32_t bossVolleyCount_ = 0;    // 何回目の発射か
	uint32_t bossActionIndex_ = 0;   // 攻撃の順番
	KamataEngine::Vector3 bossDashDirection_ = {};
	std::function<void(Type, const KamataEngine::Vector3&)> spawnCallback_;

	static inline const int32_t kBossWakeTime = 60;          // 目を覚ます演出<フレーム>
	static inline const int32_t kBossChaseTime = 90;         // 攻撃の間に追いかける時間<フレーム>
	static inline const int32_t kBossChaseTimePhase2 = 50;   // 第2段階
	static inline const int32_t kBossChargeTime = 45;        // 攻撃前の溜め<フレーム>
	static inline const int32_t kBossChargeTimePhase2 = 30;  // 第2段階
	static inline const int32_t kBossRadialBullets = 16;     // 全方位弾の数
	static inline const int32_t kBossRadialBulletsPhase2 = 24;
	static inline const int32_t kBossRadialVolleys = 3;      // 全方位弾を撃つ回数
	static inline const int32_t kBossRadialInterval = 20;    // 全方位弾の間隔<フレーム>
	static inline const int32_t kBossFanBullets = 5;         // 扇状弾の数
	static inline const float kBossFanSpread = 0.5f;         // 扇状弾の広がり（片側）<ラジアン>
	static inline const int32_t kBossFanVolleys = 3;         // 扇状弾を撃つ回数
	static inline const int32_t kBossFanInterval = 15;       // 扇状弾の間隔<フレーム>
	static inline const float kBossBulletSpeed = 0.14f;
	static inline const float kBossDashSpeed = 0.45f;        // 突進の速さ
	static inline const int32_t kBossDashTime = 30;          // 突進の最大時間<フレーム>
	static inline const int32_t kBossStunTime = 45;          // 突進後のすき<フレーム>
	static inline const int32_t kBossSummonCount = 6;        // 呼び出す手下の数
	static inline const float kBossSummonRadius = 2.5f;      // 手下を出す距離
	static inline const float kBossHitScale = 1.05f;         // 被弾時の膨らみ（大きいので控えめに）

	// ---- ボスの攻撃演出（EnemyBoss.cpp） ----
	// ボスの身ぶり（歩く動きに足す）
	struct BossPose {
		float armX[2] = {};  // 腕を前後に振る角度 [0]右 [1]左（負で前・上へ上がる）
		float armZ[2] = {};  // 腕を横に開く角度（正で外へ）
		float lean = 0.0f;   // 前への傾き（負でのけぞる）
		float crouch = 0.0f; // 身をかがめる（ひざを曲げる）角度
	};
	// 今の行動に合った身ぶりへ少しずつ近づける
	void UpdateBossPose();
	// 攻撃の溜め・すきの火の粉を出す
	void UpdateBossFx();
	// 火の粉を周りへ飛び散らせる（speed: 横への速さ, upSpeed: 上への速さ）
	void EmitBossBurst(const KamataEngine::Vector3& center, int32_t count, float speed, float upSpeed, int32_t life, float size);
	void BossShake(float power, int32_t frames);
	// 足元から heightRatio（等倍のときの高さ）だけ上の点
	KamataEngine::Vector3 GetBossPoint(float heightRatio) const;
	// こぶしの位置 [0]右 [1]左
	KamataEngine::Vector3 GetBossHandPosition(size_t index) const;
	// 正面の向き（XZ平面の単位ベクトル）
	KamataEngine::Vector3 GetFacingDirection() const;

	BossFx bossFx_;
	BossPose bossPose_;

	static inline const float kBossPoseRate = 0.15f; // 身ぶりの変わる速さ

	// 前のフレームで壁に当たったか（突進の停止に使う）
	bool lastHitWall_ = false;
	// 点滅などのアニメーション用カウンタ
	int32_t animFrame_ = 0;

	// ---- 二足歩行 ----
	// 種類ごとの手足のつなぎ目（モデルを作るスクリプトと合わせてある。等倍のときの座標）
	struct LimbLayout {
		float hipX;         // 脚の付け根の左右の位置
		float hipY;         // 脚の付け根の高さ
		float thighLength;  // 付け根からひざまでの長さ
		float legLength;    // 付け根から足の裏までの長さ
		bool hasArm[2];               // 腕を動かすか [0]右 [1]左
		KamataEngine::Vector3 shoulder[2]; // 肩の位置 [0]右 [1]左
		bool armMirror[2];            // 腕のモデルを左右反転して使うか
	};
	static const LimbLayout& GetLimbLayout(Type type);

	LimbModels limbModels_;
	// [0]右 [1]左
	std::array<KamataEngine::WorldTransform, 2> thighTransforms_;
	std::array<KamataEngine::WorldTransform, 2> shinTransforms_;
	std::array<KamataEngine::WorldTransform, 2> armTransforms_;
	// 歩く動きの強さ（0 = 立ち止まる → 1 = 歩く）。急に止まらないよう少しずつ変える
	float walkBlend_ = 0.0f;

	static inline const float kHipSwing = 0.55f;      // 脚を前後に振る角度<ラジアン>
	static inline const float kKneeBend = 0.9f;       // 脚を前に出すときにひざを曲げる角度<ラジアン>
	static inline const float kArmSwing = 0.45f;      // 腕を前後に振る角度<ラジアン>
	static inline const float kBodyRoll = 0.06f;      // 体重を乗せる側へ体を傾ける角度<ラジアン>
	static inline const float kWalkLean = 0.12f;      // 歩くときの前かがみの角度<ラジアン>
	static inline const float kWalkCadence = 0.13f;   // 歩く速さに対する足の運びの速さ
	static inline const float kWalkCadenceMax = 0.06f; // 足の運びの上限<周期/フレーム>
	static inline const float kWalkBlendRate = 0.15f; // 歩き ⇔ 立ち止まりの切り替えの速さ

	// ---- 闇の魔術師 ----
	MageModels mageModels_;
	KamataEngine::WorldTransform mageHemTransform_;
	KamataEngine::WorldTransform mageArmsTransform_;
	KamataEngine::WorldTransform mageOrbTransform_;
	KamataEngine::ObjectColor orbColor_; // 魔法の玉は体より明るく光らせる
	float mageLean_ = 0.0f;     // 前後の傾き（進む方向へ傾く）
	float mageRoll_ = 0.0f;     // 左右の傾き
	float mageArmRaise_ = 0.0f; // 腕の持ち上げ（0 = 下ろす → 1 = 攻撃の溜めで持ち上げる）
	float orbSpin_ = 0.0f;      // 玉の回転角
	int32_t mageCastTimer_ = 0; // 弾を撃った直後の演出の残り時間<フレーム>

	static inline const float kMageShoulderY = 0.12f;      // 腕の付け根の高さ（モデルと合わせる）
	static inline const float kMageWaistY = -0.1f;         // 裾の付け根の高さ（モデルと合わせる）
	static inline const KamataEngine::Vector3 kMageOrbOffset = {0.0f, -0.06f, 0.27f}; // 腕の付け根から見た玉の位置
	static inline const float kMageLean = 0.25f;           // 進む方向へ傾く角度<ラジアン>
	static inline const float kMageRoll = 0.18f;           // 横へ動くときに傾く角度<ラジアン>
	static inline const float kMageTiltRate = 0.08f;       // 傾きの変わる速さ
	static inline const float kMageHemTrail = 0.9f;        // 裾が体の傾きより遅れてなびく割合
	static inline const float kMageArmRaiseAngle = 0.8f;   // 溜めで腕を持ち上げる角度<ラジアン>
	static inline const float kMageOrbChargeScale = 0.9f;  // 溜めで玉が大きくなる割合
	static inline const int32_t kMageCastTime = 14;        // 撃った直後の演出の長さ<フレーム>
	static inline const float kMageCastKick = 0.3f;        // 撃った反動で体がのけぞる角度<ラジアン>

	// ---- スライム ----
	bool slimeHopping_ = false; // 跳ねている途中か
	float slimeHopPhase_ = 0.0f; // 1回の跳ねの進み具合（0→1）
	static inline const float kSlimeCrouchEnd = 0.2f;   // ここまで：しゃがんで力をためる
	static inline const float kSlimeLandStart = 0.75f;  // ここから：着地してぷるんと揺れる（間は空中）
	// 効果音が聞こえる距離<マス>
	static inline const float kSoundNear = 8.0f;  // ここまでは最大の音量
	static inline const float kSoundFar = 18.0f;  // ここで聞こえなくなる
	static inline const float kSlimeHopRate = 1.0f / 22.0f;    // 全速力のときの跳ねの速さ<周期/フレーム>
	static inline const float kSlimeHopRateMin = 1.0f / 40.0f; // ゆっくり動くときの跳ねの速さ
	static inline const float kSlimeHopHeight = 0.6f;   // 跳ねる高さ（等倍のとき）
	static inline const float kSlimeGroundMove = 0.3f;  // 地面にいる間の移動の割合
	static inline const float kSlimeAirMove = 1.6f;     // 空中にいる間の移動の割合（平均するとほぼ等速）

	// 当たり判定サイズ
	float width_ = 0.8f;
	static inline const float kHeight = 0.8f; // 等倍のときの高さ
	float height_ = kHeight;
	static inline const float kBlank = 0.005f;

	// 壁接触時の速度減衰率
	static inline const float kAttenuationWall = 0.2f;

	// アニメーション（歩く・浮く・跳ねる周期。敵ごとに開始をずらす）
	float walkTimer_ = 0.0f;

	bool isDead_ = false;

	// HP
	int32_t hp_ = 0;

	// 被弾演出（赤く点滅して少し膨らむ）
	static inline const int32_t kHitFlashTime = 10; // <フレーム>
	static inline const float kHitScale = 1.3f;     // 被弾した瞬間の拡大率
	int32_t hitTimer_ = 0;
	KamataEngine::ObjectColor objectColor_;

	// ハイライト表示
	bool isHighlighted_ = false;
};
