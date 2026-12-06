#pragma once
#include "KamataEngine.h"
#include <list>

class Enemy;
class FireParticles;

// 地面に円状に広がる炎（スキル）
// 発動した位置に一定時間残り、範囲内の敵に定期的にダメージ
class FireField {
public:
	void Initialize(const std::list<Enemy*>* enemies, FireParticles* fireParticles, const KamataEngine::Vector3& center);
	void Update();

	bool IsDead() const { return isDead_; }

	// 半径・持続時間・1回のダメージを設定（スキル強化で変わる）
	void SetParams(float radius, int32_t duration, int32_t tickDamage) {
		radius_ = radius;
		duration_ = duration;
		tickDamage_ = tickDamage;
	}

	// 強化前の値
	static inline const float kDefaultRadius = 3.5f;      // 炎の円の半径
	static inline const int32_t kDefaultDuration = 180;   // 持続時間<フレーム>
	static inline const int32_t kDefaultTickDamage = 6;   // 1回のダメージ

private:
	const std::list<Enemy*>* enemies_ = nullptr;
	FireParticles* fireParticles_ = nullptr;
	KamataEngine::Vector3 center_ = {};
	static inline const int32_t kSpreadTime = 15;      // 円が広がりきるまで<フレーム>
	static inline const int32_t kTickInterval = 15;    // ダメージ間隔<フレーム>
	static inline const float kGroundY = -0.3f;        // 炎を出す高さ（床の少し上）

	float radius_ = kDefaultRadius;
	int32_t duration_ = kDefaultDuration;
	int32_t tickDamage_ = kDefaultTickDamage;

	int32_t timer_ = 0;
	int32_t tickTimer_ = 0;
	bool isDead_ = false;
};
