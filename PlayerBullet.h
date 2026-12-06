#pragma once
#include "KamataEngine.h"
#include "CollisionMapInfo.h"

class MapChipField;
class AttackEffects;

// 自キャラの弾：火の魔法弾
// 飛ぶ方向へ向け、炎がゆらめくように大きさと明るさを変える（火の粉の尾は Player が出す）
class PlayerBullet {
public:
	void Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, MapChipField* mapChipField, const KamataEngine::Vector3& position, const KamataEngine::Vector3& velocity);
	void Update();
	void Draw();

	bool IsDead() const { return isDead_; }
	int32_t GetDamage() const { return damage_; }
	// ダメージを設定（スキル強化で変わる）
	void SetDamage(int32_t damage) { damage_ = damage; }

	KamataEngine::Vector3 GetWorldPosition() const;
	AABB GetAABB() const;

	// 敵に当たったときの処理
	void OnCollision();
	// 当たったときの演出（火花と小さな閃光）を出す先
	void SetEffects(AttackEffects* effects) { effects_ = effects; }

private:
	KamataEngine::WorldTransform worldTransform_;
	KamataEngine::ObjectColor objectColor_;
	KamataEngine::Model* model_ = nullptr;
	KamataEngine::Camera* camera_ = nullptr;
	MapChipField* mapChipField_ = nullptr;

	// 速度（XZ平面）
	KamataEngine::Vector3 velocity_ = {};

	// 寿命<フレーム>
	static inline const int32_t kLifeTime = 60 * 2;
	int32_t deathTimer_ = kLifeTime;

	// 与えるダメージ
	int32_t damage_ = 10;

	// 見た目の大きさ（モデルは長さ 約0.5）
	static inline const float kScale = 1.0f;
	// ゆらめきの経過フレーム
	int32_t frameCount_ = 0;
	AttackEffects* effects_ = nullptr;
	// 当たったときの演出を出す（hitEnemy: 敵に当たったか。壁なら火花を少なめに）
	void SpawnHitEffect(bool hitEnemy);

	// 当たり判定サイズ
	static inline const float kSize = 0.4f;

	bool isDead_ = false;
};
