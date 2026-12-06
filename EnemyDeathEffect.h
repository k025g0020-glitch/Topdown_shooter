#pragma once
#include "KamataEngine.h"
#include <array>

// 敵が倒れたときに出るパーティクル（敵の種類ごとに見た目と動きが違う）
//   土煙    （ボス）      ：足元から床をはうように広がり、ふくらみながら立ちのぼって透明になって消える
//   骨のかけら（骸骨の戦士）：はじけ飛んで床ではね、転がって止まってから消える
//   魔法の光（闇の魔術師）  ：紫に光る粒が、うずを巻きながら立ちのぼって小さくなって消える
//   しずく  （スライム）    ：放物線を描いて飛び散り、床に落ちると平たい水たまりになって消える
class EnemyDeathEffect {
public:
	enum class Style {
		kDust,
		kBone,
		kMagic,
		kSlime,
	};

	// 使うモデル（GameScene で読み込んで渡す）
	struct Models {
		KamataEngine::Model* dust = nullptr; // 土煙のかたまり
		KamataEngine::Model* bone = nullptr; // 骨のかけら
		KamataEngine::Model* drop = nullptr; // 光の粒・しずく（丸い玉）
	};

	// color: 色（土煙は土の色に少し混ぜる）, size: 大きさの倍率, speed: 飛び散る速さの倍率
	void Initialize(Style style, const Models& models, KamataEngine::Camera* camera, const KamataEngine::Vector3& position,
	    const KamataEngine::Vector4& color, float size = 1.0f, float speed = 1.0f);
	void Update();
	void Draw();

	bool IsFinished() const { return isFinished_; }

private:
	// 粒1つ分の情報
	struct Particle {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor; // 粒ごとに消える速さが違うので1つずつ持つ
		KamataEngine::Vector3 velocity;        // 速度
		KamataEngine::Vector3 angularSpeed;    // 回転の速さ
		float startScale = 0.0f;               // 出たときの大きさ
		float endScale = 0.0f;                 // 消えるときの大きさ
		float life = 1.0f;                     // 寿命（全体の長さに対する割合）
		float alpha = 1.0f;                    // 出たときの濃さ
		bool landed = false;                   // 床に落ちたか（しずく）
	};
	static inline const uint32_t kMaxParticles = 14;

	void InitializeDust(Particle& p, uint32_t index, const KamataEngine::Vector3& position, float size, float speed);
	void InitializeBone(Particle& p, uint32_t index, const KamataEngine::Vector3& position, float size, float speed);
	void InitializeMagic(Particle& p, uint32_t index, const KamataEngine::Vector3& position, float size, float speed);
	void InitializeSlime(Particle& p, uint32_t index, const KamataEngine::Vector3& position, float size, float speed);
	// 1粒分の動き。t: その粒の経過割合 0 → 1。戻り値は今の濃さ
	float UpdateDust(Particle& p, float t);
	float UpdateBone(Particle& p, float t);
	float UpdateMagic(Particle& p, float t);
	float UpdateSlime(Particle& p, float t);

	Style style_ = Style::kDust;
	std::array<Particle, kMaxParticles> particles_;
	uint32_t numParticles_ = 0;
	KamataEngine::Model* model_ = nullptr;
	KamataEngine::Camera* camera_ = nullptr;
	KamataEngine::Vector3 center_ = {}; // 出た場所（魔法の光がうずを巻く中心）
	KamataEngine::Vector4 color_ = {};
	float duration_ = 1.0f; // 全体の長さ<秒>
	float counter_ = 0.0f;
	bool isFinished_ = false;

	static inline const float kFloorY = -0.4f; // 床の高さ

	// ---- 土煙 ----
	static inline const uint32_t kDustCount = 12;
	static inline const float kDustDuration = 1.4f;
	static inline const float kDustSpreadSpeedMin = 0.03f; // 床をはうように広がる速さ
	static inline const float kDustSpreadSpeedMax = 0.09f;
	static inline const float kDustDrag = 0.92f;           // 広がる勢いの減り方（毎フレーム掛ける）
	static inline const float kDustRiseSpeedMin = 0.004f;  // 立ちのぼる速さ
	static inline const float kDustRiseSpeedMax = 0.014f;
	static inline const float kDustRiseDrag = 0.97f;
	static inline const uint32_t kDustCenterInterval = 4;  // 何個に1個を中心に残すか（真ん中が空かないように）
	static inline const float kDustCenterSpreadRate = 0.25f;
	static inline const float kDustCenterRiseRate = 1.8f;
	static inline const float kDustSpawnRadius = 0.25f;
	static inline const float kDustStartScaleMin = 0.35f;  // ふくらむ前の大きさ
	static inline const float kDustStartScaleMax = 0.6f;
	static inline const float kDustEndScaleMin = 1.3f;     // ふくらんだ後の大きさ
	static inline const float kDustEndScaleMax = 2.0f;
	static inline const float kDustAlphaMin = 0.35f;       // 出たときの濃さ（ここから薄くなるだけ）
	static inline const float kDustAlphaMax = 0.55f;
	// 土の色（暗い洞窟になじむ、くすんだ茶色）と、敵の色を混ぜる割合
	static inline const KamataEngine::Vector4 kDustColor = {0.42f, 0.37f, 0.31f, 1.0f};
	static inline const float kDustTintRate = 0.2f;

	// ---- 骨のかけら ----
	static inline const uint32_t kBoneCount = 10;
	static inline const float kBoneDuration = 1.3f;
	static inline const float kBoneSpeedMin = 0.05f; // 横へ飛ぶ速さ
	static inline const float kBoneSpeedMax = 0.12f;
	static inline const float kBoneJumpMin = 0.10f;  // 上へはね上がる速さ
	static inline const float kBoneJumpMax = 0.18f;
	static inline const float kBoneGravity = 0.012f;
	static inline const float kBoneBounce = 0.35f;   // 床ではねる強さ（落ちる速さに掛ける）
	static inline const float kBoneFriction = 0.6f;  // 床に当たったときの横の勢いの減り方
	static inline const float kBoneRestY = 0.05f;    // 床に転がったときの中心の高さ
	static inline const float kBoneFadeStart = 0.65f; // 消え始める（寿命に対する割合）

	// ---- 魔法の光 ----
	static inline const uint32_t kMagicCount = 14;
	static inline const float kMagicDuration = 1.1f;
	static inline const float kMagicSpawnRadius = 0.35f;
	static inline const float kMagicRiseMin = 0.015f; // 立ちのぼる速さ
	static inline const float kMagicRiseMax = 0.035f;
	static inline const float kMagicSwirl = 0.08f;    // うずを巻く速さ<ラジアン/フレーム>
	static inline const float kMagicOutSpeed = 0.006f; // うずが外へ広がる速さ
	static inline const float kMagicGlow = 1.8f;      // 1 より大きい色で光って見せる

	// ---- しずく ----
	static inline const uint32_t kSlimeCount = 14;
	static inline const float kSlimeDuration = 1.2f;
	static inline const float kSlimeSpeedMin = 0.04f; // 横へ飛ぶ速さ
	static inline const float kSlimeSpeedMax = 0.11f;
	static inline const float kSlimeJumpMin = 0.10f;  // 上へ飛ぶ速さ
	static inline const float kSlimeJumpMax = 0.20f;
	static inline const float kSlimeGravity = 0.014f;
	static inline const float kSlimeFadeStart = 0.5f; // 消え始める（寿命に対する割合）
	static inline const float kSlimeAlpha = 0.85f;    // 少し透ける
};
