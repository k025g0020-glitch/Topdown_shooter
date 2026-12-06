#pragma once
#include "KamataEngine.h"
#include <functional>
#include <list>

class FireParticles;

// 攻撃が当たったとき・発動したときの演出をまとめて出す
//   閃光（一瞬ふくらんで消える光の玉）・火花・画面の揺れ
// GameScene が1つ作り、自キャラ・弾・スキルに渡して使う
class AttackEffects {
public:
	// flashModel: 閃光の玉, particles: 火花を出すパーティクル
	void Initialize(KamataEngine::Model* flashModel, KamataEngine::Camera* camera, FireParticles* particles, std::function<void(float, int32_t)> shake);
	void Update();
	void Draw();

	// 閃光：center で maxScale までふくらんで消える
	void SpawnFlash(const KamataEngine::Vector3& center, float maxScale, int32_t life, const KamataEngine::Vector4& color);
	// 火花：center から周りへ飛び散る（speed: 横への速さ, upSpeed: 上への速さ）
	// 細かく見せるため、実際には count の kBurstDensity 倍の数を、size の kBurstFineness 倍の大きさで出す
	void Burst(const KamataEngine::Vector3& center, int32_t count, float speed, float upSpeed, int32_t life, float size);
	// 火花を1つ出す
	void Emit(const KamataEngine::Vector3& position, const KamataEngine::Vector3& velocity, int32_t life, float startScale, float endScale);
	// 画面を揺らす
	void Shake(float power, int32_t frames);

	// 火花を小さく細かく、たくさん出すための倍率
	static inline const float kBurstDensity = 3.0f;   // 数
	static inline const float kBurstFineness = 0.5f;  // 大きさ

	// よく使う色（1 より大きいと明るく光って見える）
	static inline const KamataEngine::Vector4 kFlashColor = {2.6f, 1.6f, 0.7f, 1.0f}; // 閃光（オレンジ）
	static inline const KamataEngine::Vector4 kSparkColor = {3.0f, 2.6f, 1.6f, 1.0f}; // 小さな閃光（白っぽい黄色）

private:
	// ふくらむ演出1つ分
	struct Effect {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor color;
		KamataEngine::Vector3 center = {};
		KamataEngine::Vector4 baseColor = {};
		float maxSize = 1.0f;
		int32_t timer = 0;
		int32_t life = 1;
	};
	// 共通の初期化
	Effect& AddEffect(std::list<Effect>& list, const KamataEngine::Vector3& center, float maxSize, int32_t life, const KamataEngine::Vector4& color);

	KamataEngine::Model* flashModel_ = nullptr;
	KamataEngine::Camera* camera_ = nullptr;
	FireParticles* particles_ = nullptr;
	std::function<void(float, int32_t)> shake_;

	std::list<Effect> flashes_; // WorldTransform をコピーしないよう、その場で作る list にする
};
