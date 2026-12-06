#define NOMINMAX
#include "LevelHud.h"
#include <algorithm>
#include <string>

using namespace KamataEngine;

LevelHud::~LevelHud() {
	delete spriteBarBack_;
	delete spriteBarFill_;
	delete spriteLabel_;
	for (auto& digitSprites : spriteDigits_) {
		for (Sprite* sprite : digitSprites) {
			delete sprite;
		}
	}
}

void LevelHud::Initialize() {
	spriteBarBack_ = Sprite::Create(0, kBarPosition);
	spriteBarBack_->SetSize(kBarSize);
	spriteBarBack_->SetColor({0.1f, 0.1f, 0.1f, 0.8f});

	spriteBarFill_ = Sprite::Create(0, kBarPosition);
	spriteBarFill_->SetSize({0.0f, kBarSize.y});
	spriteBarFill_->SetColor({1.0f, 0.85f, 0.2f, 1.0f});

	spriteLabel_ = Sprite::Create(TextureManager::Load("upgrade/lv.png"), kLabelPosition);
	spriteLabel_->SetSize(kLabelSize);

	for (uint32_t d = 0; d < kMaxDigits; ++d) {
		Vector2 position = {kLabelPosition.x + kLabelSize.x + kDigitSize.x * static_cast<float>(d), kLabelPosition.y};
		for (uint32_t n = 0; n < 10; ++n) {
			uint32_t texture = TextureManager::Load("upgrade/num_" + std::to_string(n) + ".png");
			spriteDigits_[d][n] = Sprite::Create(texture, position);
			spriteDigits_[d][n]->SetSize(kDigitSize);
		}
	}
	Update(1, 0.0f);
}

void LevelHud::Update(int32_t level, float expRatio) {
	// 経験値バー：増えるときはなめらかに、レベルアップで減るときはすぐに
	expRatio = std::clamp(expRatio, 0.0f, 1.0f);
	if (expRatio < displayRatio_) {
		displayRatio_ = expRatio;
	} else {
		displayRatio_ += (expRatio - displayRatio_) * 0.2f;
	}
	spriteBarFill_->SetSize({kBarSize.x * displayRatio_, kBarSize.y});

	// レベルの数字（1桁なら2桁目は表示しない）
	level = std::clamp(level, 0, 99);
	if (level >= 10) {
		digits_ = {level / 10, level % 10};
	} else {
		digits_ = {level, -1};
	}
}

void LevelHud::Draw() {
	Sprite::PreDraw();
	spriteBarBack_->Draw();
	spriteBarFill_->Draw();
	spriteLabel_->Draw();
	for (uint32_t d = 0; d < kMaxDigits; ++d) {
		if (digits_[d] >= 0) {
			spriteDigits_[d][digits_[d]]->Draw();
		}
	}
	Sprite::PostDraw();
}
