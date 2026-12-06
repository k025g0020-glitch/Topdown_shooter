#define NOMINMAX
#include "NumberSprite.h"
#include <algorithm>

using namespace KamataEngine;

NumberSprite::~NumberSprite() {
	for (auto& digitSprites : sprites_) {
		for (Sprite* sprite : digitSprites) {
			delete sprite;
		}
	}
}

void NumberSprite::Initialize(const std::string& texturePrefix, uint32_t maxDigits, const Vector2& digitSize) {
	digitSize_ = digitSize;
	std::array<uint32_t, 10> textures = {};
	for (uint32_t n = 0; n < 10; ++n) {
		textures[n] = TextureManager::Load(texturePrefix + std::to_string(n) + ".png");
	}
	sprites_.resize(maxDigits);
	for (auto& digitSprites : sprites_) {
		for (uint32_t n = 0; n < 10; ++n) {
			digitSprites[n] = Sprite::Create(textures[n], {0.0f, 0.0f});
			digitSprites[n]->SetSize(digitSize_);
		}
	}
	digits_.assign(maxDigits, 0);
	SetNumber(0);
}

void NumberSprite::SetNumber(int32_t value, uint32_t minDigits) {
	const uint32_t maxDigits = static_cast<uint32_t>(sprites_.size());
	// 表示できる最大値で止める（3桁なら 999）
	int32_t maxValue = 1;
	for (uint32_t i = 0; i < maxDigits; ++i) {
		maxValue *= 10;
	}
	value = std::clamp(value, 0, maxValue - 1);

	// 下の桁から取り出す
	std::vector<int32_t> reversed;
	do {
		reversed.push_back(value % 10);
		value /= 10;
	} while (value > 0);
	while (reversed.size() < minDigits && reversed.size() < maxDigits) {
		reversed.push_back(0);
	}

	numDigits_ = static_cast<uint32_t>(reversed.size());
	for (uint32_t i = 0; i < numDigits_; ++i) {
		digits_[i] = reversed[numDigits_ - 1 - i];
	}
	UpdateLayout();
}

void NumberSprite::SetRightPosition(const Vector2& rightTop) {
	rightTop_ = rightTop;
	UpdateLayout();
}

void NumberSprite::SetColor(const Vector4& color) {
	for (auto& digitSprites : sprites_) {
		for (Sprite* sprite : digitSprites) {
			sprite->SetColor(color);
		}
	}
}

void NumberSprite::UpdateLayout() {
	// 左端 = 右端 - 桁数ぶんの幅
	float left = rightTop_.x - GetWidth();
	for (uint32_t i = 0; i < numDigits_; ++i) {
		sprites_[i][digits_[i]]->SetPosition({left + digitSize_.x * static_cast<float>(i), rightTop_.y});
	}
}

void NumberSprite::Draw() {
	for (uint32_t i = 0; i < numDigits_; ++i) {
		sprites_[i][digits_[i]]->Draw();
	}
}
