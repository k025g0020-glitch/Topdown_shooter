#pragma once
#include "KamataEngine.h"
#include <array>

// レベルと経験値バーの表示（HP・MPバーの近く）
class LevelHud {
public:
	~LevelHud();
	void Initialize();
	// level: 今のレベル, expRatio: 次のレベルまでの経験値の割合（0～1）
	void Update(int32_t level, float expRatio);
	void Draw();

private:
	static inline const uint32_t kMaxDigits = 2; // 99 まで表示
	static inline const KamataEngine::Vector2 kBarPosition = {40.0f, 92.0f};
	static inline const KamataEngine::Vector2 kBarSize = {300.0f, 8.0f};
	static inline const KamataEngine::Vector2 kLabelPosition = {352.0f, 34.0f}; // 「Lv」の位置（HPバーの右）
	static inline const KamataEngine::Vector2 kLabelSize = {40.0f, 32.0f};
	static inline const KamataEngine::Vector2 kDigitSize = {22.0f, 32.0f};

	KamataEngine::Sprite* spriteBarBack_ = nullptr; // 経験値バーの背景
	KamataEngine::Sprite* spriteBarFill_ = nullptr; // 経験値バー（黄色）
	KamataEngine::Sprite* spriteLabel_ = nullptr;   // 「Lv」
	// 数字：桁ごとに 0～9 の10枚を用意し、表示する数字の1枚だけ描く
	std::array<std::array<KamataEngine::Sprite*, 10>, kMaxDigits> spriteDigits_ = {};
	std::array<int32_t, kMaxDigits> digits_ = {}; // 桁ごとの数字（-1 = 表示しない）

	float displayRatio_ = 0.0f; // 表示中の割合（なめらかに増やす）
};
