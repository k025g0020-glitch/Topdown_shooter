#define NOMINMAX
#include "DamageNumbers.h"
#include "calc.h"
#include <algorithm>
#include <cmath>
#include <random>
#include <string>

using namespace KamataEngine;

DamageNumbers::~DamageNumbers() {
	for (auto& sprites : digitSprites_) {
		for (Sprite* sprite : sprites) {
			delete sprite;
		}
	}
}

void DamageNumbers::Initialize(Camera* camera) {
	camera_ = camera;
	for (uint32_t digit = 0; digit < 10; ++digit) {
		uint32_t texture = TextureManager::Load("damage/num_" + std::to_string(digit) + ".png");
		for (Sprite*& sprite : digitSprites_[digit]) {
			sprite = Sprite::Create(texture, {0.0f, 0.0f});
		}
	}
	for (Popup& popup : popups_) {
		popup.active = false;
	}
}

void DamageNumbers::Add(const void* key, const Vector3& position, int32_t damage) {
	if (damage <= 0) {
		return;
	}
	// 同じ相手に出たばかりの数字があれば、そこに足す（火炎放射などで数字が大量に出ないように）
	for (Popup& popup : popups_) {
		if (popup.active && popup.key == key && popup.timer < kMergeTime) {
			popup.value += damage;
			popup.position = position;
			popup.timer = std::min(popup.timer, 4);
			popup.popTimer = kPopTime;
			return;
		}
	}

	// 空いている（なければ一番古い）枠を使う
	Popup& popup = popups_[nextIndex_];
	nextIndex_ = (nextIndex_ + 1) % kMaxPopups;
	static std::mt19937 engine{std::random_device{}()};
	std::uniform_real_distribution<float> offsetDist(-18.0f, 18.0f);
	popup.active = true;
	popup.key = key;
	popup.position = position;
	popup.offsetX = offsetDist(engine);
	popup.value = damage;
	popup.timer = 0;
	popup.popTimer = kPopTime;
}

void DamageNumbers::Update() {
	for (Popup& popup : popups_) {
		if (!popup.active) {
			continue;
		}
		if (popup.popTimer > 0) {
			--popup.popTimer;
		}
		if (++popup.timer >= kLifeTime) {
			popup.active = false;
		}
	}
}

void DamageNumbers::GetStyle(int32_t value, Vector4& color, float& scale) const {
	if (value >= kBigDamage) {
		color = {1.0f, 0.85f, 0.25f, 1.0f};
		scale = 1.35f;
	} else if (value < kSmallDamage) {
		color = {1.0f, 0.7f, 0.45f, 1.0f};
		scale = 0.75f;
	} else {
		color = {1.0f, 1.0f, 1.0f, 1.0f};
		scale = 1.0f;
	}
}

bool DamageNumbers::WorldToScreen(const Vector3& world, Vector2& screen) const {
	// ビュー座標でカメラの後ろなら描かない
	Vector3 view = calc::Transform(world, camera_->matView);
	if (view.z <= 0.0f) {
		return false;
	}
	Vector3 ndc = calc::Transform(view, camera_->matProjection);
	screen.x = (ndc.x + 1.0f) * 0.5f * static_cast<float>(WinApp::kWindowWidth);
	screen.y = (1.0f - ndc.y) * 0.5f * static_cast<float>(WinApp::kWindowHeight);
	return true;
}

void DamageNumbers::Draw() {
	usedSprites_.fill(0);
	Sprite::PreDraw();
	for (Popup& popup : popups_) {
		if (!popup.active) {
			continue;
		}
		const float t = static_cast<float>(popup.timer) / static_cast<float>(kLifeTime);
		// 浮かび上がる（始めは速く、だんだんゆっくり）
		Vector3 world = popup.position;
		world.y += kRiseHeight * (1.0f - (1.0f - t) * (1.0f - t));
		Vector2 screen;
		if (!WorldToScreen(world, screen)) {
			continue;
		}

		Vector4 color;
		float scale = 1.0f;
		GetStyle(popup.value, color, scale);
		// 出た瞬間（増えた瞬間）は大きく、すぐ元の大きさに戻る
		scale *= 1.0f + 0.6f * static_cast<float>(popup.popTimer) / static_cast<float>(kPopTime);
		// 最後は薄れて消える
		int32_t remaining = kLifeTime - popup.timer;
		if (remaining < kFadeTime) {
			color.w = static_cast<float>(remaining) / static_cast<float>(kFadeTime);
		}

		std::string text = std::to_string(std::min(popup.value, 99999));
		Vector2 size = {kDigitSize.x * scale, kDigitSize.y * scale};
		float step = size.x * kDigitSpacing;
		float totalWidth = step * static_cast<float>(text.size() - 1) + size.x;
		float x = screen.x + popup.offsetX - totalWidth / 2.0f;
		float y = screen.y - size.y / 2.0f;
		for (char c : text) {
			size_t digit = static_cast<size_t>(c - '0');
			if (usedSprites_[digit] >= kSpritesPerDigit) {
				continue;
			}
			Sprite* sprite = digitSprites_[digit][usedSprites_[digit]++];
			sprite->SetSize(size);
			sprite->SetPosition({x, y});
			sprite->SetColor(color);
			sprite->Draw();
			x += step;
		}
	}
	Sprite::PostDraw();
}
