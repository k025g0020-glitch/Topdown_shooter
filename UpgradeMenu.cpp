#define NOMINMAX
#include "UpgradeMenu.h"
#include "Player.h"
#include "SoundManager.h"
#include <algorithm>

using namespace KamataEngine;

UpgradeMenu::~UpgradeMenu() {
	delete spriteBackground_;
	delete spriteHeader_;
	for (Sprite* sprite : spriteCards_) {
		delete sprite;
	}
	for (uint32_t i = 0; i < kMaxChoices; ++i) {
		delete spriteFrames_[i];
		delete spriteKeys_[i];
		for (Sprite* pip : spritePips_[i]) {
			delete pip;
		}
	}
}

void UpgradeMenu::Initialize() {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	const float screenHeight = static_cast<float>(WinApp::kWindowHeight);

	// 画面全体を暗くする（テクスチャ0 = 白1x1を黒く塗って使う）
	spriteBackground_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteBackground_->SetSize({screenWidth, screenHeight});
	spriteBackground_->SetColor({0.0f, 0.0f, 0.0f, 0.6f});

	// 見出し（画像の大きさ 640x100 を画面中央に）
	uint32_t headerTexture = TextureManager::Load("upgrade/levelup.png");
	spriteHeader_ = Sprite::Create(headerTexture, {(screenWidth - 640.0f) / 2.0f, kHeaderY});
	spriteHeader_->SetSize({640.0f, 100.0f});

	// 強化ごとのカード（位置は開くときに決める）
	for (uint32_t i = 0; i < kNumUpgrades; ++i) {
		uint32_t texture = TextureManager::Load(GetUpgradeInfo(static_cast<UpgradeId>(i)).textureName);
		spriteCards_[i] = Sprite::Create(texture, {0.0f, 0.0f});
		spriteCards_[i]->SetSize({kCardWidth, kCardHeight});
	}

	const char* keyTextures[kMaxChoices] = {"upgrade/key_1.png", "upgrade/key_2.png", "upgrade/key_3.png"};
	for (uint32_t i = 0; i < kMaxChoices; ++i) {
		spriteFrames_[i] = Sprite::Create(0, {0.0f, 0.0f});
		spriteFrames_[i]->SetSize({kCardWidth + kFrameBorder * 2.0f, kCardHeight + kFrameBorder * 2.0f});

		spriteKeys_[i] = Sprite::Create(TextureManager::Load(keyTextures[i]), {0.0f, 0.0f});
		spriteKeys_[i]->SetSize({kKeySize, kKeySize});

		for (uint32_t j = 0; j < kMaxPips; ++j) {
			spritePips_[i][j] = Sprite::Create(0, {0.0f, 0.0f});
			spritePips_[i][j]->SetSize({kPipWidth, kPipHeight});
		}
	}
}

void UpgradeMenu::Open(const std::vector<UpgradeId>& choices, const Player& player) {
	if (choices.empty()) {
		return;
	}
	choices_ = choices;
	if (choices_.size() > kMaxChoices) {
		choices_.resize(kMaxChoices);
	}
	for (size_t i = 0; i < choices_.size(); ++i) {
		currentLevels_[i] = player.GetUpgradeLevel(choices_[i]);
	}

	// 候補の数に合わせて中央にそろえて並べる
	const float count = static_cast<float>(choices_.size());
	const float totalWidth = kCardWidth * count + kCardSpacing * (count - 1.0f);
	const float startX = (static_cast<float>(WinApp::kWindowWidth) - totalWidth) / 2.0f;
	for (size_t i = 0; i < choices_.size(); ++i) {
		cardPositions_[i] = {startX + (kCardWidth + kCardSpacing) * static_cast<float>(i), kCardY};
	}

	isOpen_ = true;
	timer_ = 0;
	hovered_ = -1;
	UpdateLayout();
}

UpgradeId UpgradeMenu::Update() {
	if (!isOpen_) {
		return kNumUpgrades;
	}
	++timer_;

	Input* input = Input::GetInstance();

	// カーソルが乗っているカード
	const Vector2& mouse = input->GetMousePosition();
	const int32_t prevHovered = hovered_;
	hovered_ = -1;
	for (size_t i = 0; i < choices_.size(); ++i) {
		const Vector2& pos = cardPositions_[i];
		if (mouse.x >= pos.x && mouse.x <= pos.x + kCardWidth && mouse.y >= pos.y && mouse.y <= pos.y + kCardHeight) {
			hovered_ = static_cast<int32_t>(i);
		}
	}

	// 別のカードにカーソルが乗ったら音を鳴らす
	if (hovered_ >= 0 && hovered_ != prevHovered) {
		SoundManager::GetInstance()->PlaySe(Se::kCursor);
	}

	UpdateLayout();

	// 開いた直後は選べない
	if (timer_ < kInputDelay) {
		return kNumUpgrades;
	}

	// クリック、または数字キーで選ぶ
	int32_t selected = -1;
	if (hovered_ >= 0 && input->IsTriggerMouse(0)) {
		selected = hovered_;
	}
	const BYTE keys[kMaxChoices] = {DIK_1, DIK_2, DIK_3};
	for (size_t i = 0; i < choices_.size(); ++i) {
		if (input->TriggerKey(keys[i])) {
			selected = static_cast<int32_t>(i);
		}
	}

	if (selected < 0) {
		return kNumUpgrades;
	}
	isOpen_ = false;
	return choices_[selected];
}

void UpgradeMenu::UpdateLayout() {
	// フェードイン（0 → 1）
	float alpha = std::min(1.0f, static_cast<float>(timer_) / static_cast<float>(kFadeInTime));
	// 選べるようになるまでは少し暗く表示
	float brightness = timer_ < kInputDelay ? 0.6f : 1.0f;

	spriteBackground_->SetColor({0.0f, 0.0f, 0.0f, 0.6f * alpha});
	spriteHeader_->SetColor({1.0f, 1.0f, 1.0f, alpha});

	for (size_t i = 0; i < choices_.size(); ++i) {
		const Vector2& pos = cardPositions_[i];
		bool isHovered = static_cast<int32_t>(i) == hovered_;
		// カーソルが乗っているカードは少し上に浮かせる
		float lift = isHovered ? -8.0f : 0.0f;

		spriteFrames_[i]->SetPosition({pos.x - kFrameBorder, pos.y - kFrameBorder + lift});
		Vector4 frameColor = isHovered ? Vector4{1.0f, 0.75f, 0.2f, alpha} : Vector4{0.35f, 0.3f, 0.28f, alpha};
		spriteFrames_[i]->SetColor(frameColor);

		Sprite* card = spriteCards_[choices_[i]];
		card->SetPosition({pos.x, pos.y + lift});
		float cardBrightness = (isHovered ? 1.0f : 0.85f) * brightness;
		card->SetColor({cardBrightness, cardBrightness, cardBrightness, alpha});

		spriteKeys_[i]->SetPosition({pos.x + (kCardWidth - kKeySize) / 2.0f, pos.y + kCardHeight + 14.0f});
		spriteKeys_[i]->SetColor({1.0f, 1.0f, 1.0f, alpha});

		// 強化段階：済み = 橙、今回上がる段階 = 点滅、未到達 = 灰色。最大段階ぶんだけ表示
		int32_t maxLevel = GetUpgradeInfo(choices_[i]).maxLevel;
		float pipsWidth = kPipWidth * static_cast<float>(maxLevel) + kPipSpacing * static_cast<float>(maxLevel - 1);
		float pipX = pos.x + (kCardWidth - pipsWidth) / 2.0f;
		bool blinkOn = (timer_ / 15) % 2 == 0;
		for (int32_t j = 0; j < static_cast<int32_t>(kMaxPips); ++j) {
			Sprite* pip = spritePips_[i][j];
			pip->SetPosition({pipX + (kPipWidth + kPipSpacing) * static_cast<float>(j), pos.y + kPipOffsetY + lift});
			Vector4 color;
			if (j < currentLevels_[i]) {
				color = {1.0f, 0.55f, 0.1f, alpha};
			} else if (j == currentLevels_[i]) {
				color = blinkOn ? Vector4{1.0f, 0.95f, 0.5f, alpha} : Vector4{0.6f, 0.45f, 0.2f, alpha};
			} else {
				color = {0.3f, 0.3f, 0.3f, alpha};
			}
			pip->SetColor(color);
		}
	}
}

void UpgradeMenu::Draw() {
	if (!isOpen_) {
		return;
	}
	Sprite::PreDraw();
	spriteBackground_->Draw();
	spriteHeader_->Draw();
	for (size_t i = 0; i < choices_.size(); ++i) {
		spriteFrames_[i]->Draw();
		spriteCards_[choices_[i]]->Draw();
		spriteKeys_[i]->Draw();
		int32_t maxLevel = GetUpgradeInfo(choices_[i]).maxLevel;
		for (int32_t j = 0; j < maxLevel && j < static_cast<int32_t>(kMaxPips); ++j) {
			spritePips_[i][j]->Draw();
		}
	}
	Sprite::PostDraw();
}
