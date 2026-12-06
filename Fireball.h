#pragma once
#include "KamataEngine.h"
#include "CollisionMapInfo.h"
#include <list>

class MapChipField;
class Enemy;
class AttackEffects;

// 火炎球（スキル）
// 飛んでいき、敵か壁に当たる（または射程切れ）と爆発して周りの敵にダメージ
// 見た目：火炎球の本体だけモデル（skillFireball）。尾と爆発の炎は攻撃演出のふつうの火の粉（パーティクル）
class Fireball {
public:
	void Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, MapChipField* mapChipField, const std::list<Enemy*>* enemies, const KamataEngine::Vector3& position,
	                const KamataEngine::Vector3& direction);
	void Update();
	void Draw();

	bool IsDead() const { return isDead_; }
	// 尾と爆発の演出（火の粉・閃光・画面の揺れ）を出す先
	void SetEffects(AttackEffects* effects) { effects_ = effects; }

	// 爆発の半径とダメージを設定（スキル強化で変わる）
	void SetExplosion(float radius, int32_t damage) {
		explosionRadius_ = radius;
		explosionDamage_ = damage;
	}

	// 強化前の爆発の半径とダメージ
	static inline const float kDefaultExplosionRadius = 2.5f;
	static inline const int32_t kDefaultExplosionDamage = 35;

private:
	// 爆発させる
	void Explode();

	KamataEngine::WorldTransform worldTransform_;
	KamataEngine::ObjectColor objectColor_;
	KamataEngine::Model* model_ = nullptr;
	KamataEngine::Camera* camera_ = nullptr;
	MapChipField* mapChipField_ = nullptr;
	const std::list<Enemy*>* enemies_ = nullptr;
	AttackEffects* effects_ = nullptr;
	int32_t frameCount_ = 0;

	KamataEngine::Vector3 velocity_ = {};

	static inline const float kSpeed = 0.3f;
	static inline const float kScale = 0.85f;          // 見た目の大きさ（skillFireball モデルは半径 約0.55）
	static inline const float kSize = 1.0f;            // 当たり判定の大きさ
	static inline const int32_t kLifeTime = 90;        // 射程切れまで<フレーム>
	static inline const int32_t kTrailCount = 10;               // 尾の火の粉を1フレームに出す数
	static inline const int32_t kExplosionParticleCount = 160;  // 爆発の火の粉の数（爆発範囲が広いほど増える）
	float explosionRadius_ = kDefaultExplosionRadius;   // 爆発の半径
	int32_t explosionDamage_ = kDefaultExplosionDamage; // 爆発のダメージ

	int32_t lifeTimer_ = kLifeTime;
	bool isDead_ = false;
};
