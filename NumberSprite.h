#pragma once
#include "KamataEngine.h"
#include <array>
#include <string>
#include <vector>

// 数字の画像（0～9）を並べて整数を表示する
// 桁ごとに 0～9 の10枚のスプライトを用意し、表示する数字の1枚だけを描く
class NumberSprite {
public:
	~NumberSprite();
	// texturePrefix: 数字画像の名前の先頭（"clear/num_" なら clear/num_0.png ～ clear/num_9.png を使う）
	void Initialize(const std::string& texturePrefix, uint32_t maxDigits, const KamataEngine::Vector2& digitSize);
	// 表示する数字。minDigits 桁に満たなければ先頭を 0 で埋める（例：秒を "05" と表示）
	void SetNumber(int32_t value, uint32_t minDigits = 1);
	// 右端の位置（右上の座標）を指定して右寄せで並べる
	void SetRightPosition(const KamataEngine::Vector2& rightTop);
	void SetColor(const KamataEngine::Vector4& color);
	// 今の数字の表示幅
	float GetWidth() const { return digitSize_.x * static_cast<float>(numDigits_); }
	// Sprite::PreDraw() ～ PostDraw() の間で呼ぶ
	void Draw();

private:
	void UpdateLayout();

	std::vector<std::array<KamataEngine::Sprite*, 10>> sprites_; // [桁][数字]
	std::vector<int32_t> digits_;                                // 左から順の数字
	uint32_t numDigits_ = 0;                                     // 表示する桁数
	KamataEngine::Vector2 digitSize_ = {};
	KamataEngine::Vector2 rightTop_ = {};
};
