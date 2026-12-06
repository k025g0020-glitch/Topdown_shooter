#define NOMINMAX
#include "VolumeMenu.h"
#include <algorithm>
#include <cmath>

using namespace KamataEngine;

VolumeMenu::~VolumeMenu() {
	delete spriteBackground_;
	delete spritePanel_;
	delete spriteSelect_;
	delete spriteHint_;
	delete spriteBack_;
	for (int32_t i = 0; i < kNumSliders; ++i) {
		delete spriteLabels_[i];
		delete spriteTracks_[i];
		delete spriteFills_[i];
		delete spriteKnobs_[i];
		delete spritePercents_[i];
	}
}

void VolumeMenu::Initialize() {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	const float screenHeight = static_cast<float>(WinApp::kWindowHeight);

	// 画面全体を暗くする（テクスチャ0 = 白1x1を黒く塗って使う）
	spriteBackground_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteBackground_->SetSize({screenWidth, screenHeight});
	spriteBackground_->SetColor({0.0f, 0.0f, 0.0f, 0.6f});

	spritePanel_ = Sprite::Create(TextureManager::Load("volume/panel.png"), {(screenWidth - kPanelSize.x) / 2.0f, kPanelTop});
	spritePanel_->SetSize(kPanelSize);

	spriteSelect_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteSelect_->SetSize({kPanelSize.x - 60.0f, kRowHeight + 8.0f});
	spriteSelect_->SetColor({0.9f, 0.4f, 0.1f, 0.35f});

	spriteHint_ = Sprite::Create(TextureManager::Load("volume/hint.png"), {(screenWidth - kHintSize.x) / 2.0f, kPanelTop + kPanelSize.y + 12.0f});
	spriteHint_->SetSize(kHintSize);

	spriteBack_ = Sprite::Create(TextureManager::Load("volume/back.png"), {(screenWidth - kLabelSize.x) / 2.0f, kBackY});
	spriteBack_->SetSize(kLabelSize);

	const char* labelTextures[kNumSliders] = {"volume/label_master.png", "volume/label_bgm.png", "volume/label_se.png"};
	uint32_t knobTexture = TextureManager::Load("volume/knob.png");
	uint32_t percentTexture = TextureManager::Load("volume/percent.png");
	for (int32_t i = 0; i < kNumSliders; ++i) {
		float y = GetRowY(i);
		spriteLabels_[i] = Sprite::Create(TextureManager::Load(labelTextures[i]), {kLabelX, y});
		spriteLabels_[i]->SetSize(kLabelSize);

		float trackY = y + (kRowHeight - kTrackHeight) / 2.0f;
		spriteTracks_[i] = Sprite::Create(0, {kTrackX, trackY});
		spriteTracks_[i]->SetSize({kTrackWidth, kTrackHeight});
		spriteTracks_[i]->SetColor({0.15f, 0.12f, 0.1f, 1.0f});
		spriteFills_[i] = Sprite::Create(0, {kTrackX, trackY});
		spriteFills_[i]->SetColor({1.0f, 0.55f, 0.15f, 1.0f});

		spriteKnobs_[i] = Sprite::Create(knobTexture, {0.0f, y + (kRowHeight - kKnobSize.y) / 2.0f});
		spriteKnobs_[i]->SetSize(kKnobSize);

		numbers_[i].Initialize("volume/num_", 3, kDigitSize);
		numbers_[i].SetRightPosition({kNumberRight, y + (kRowHeight - kDigitSize.y) / 2.0f});
		spritePercents_[i] = Sprite::Create(percentTexture, {kNumberRight, y + (kRowHeight - kDigitSize.y) / 2.0f});
		spritePercents_[i]->SetSize(kDigitSize);
	}
	UpdateSprites();
}

void VolumeMenu::Open() {
	isOpen_ = true;
	selected_ = kRowMaster;
	dragging_ = -1;
	lastMousePosition_ = Input::GetInstance()->GetMousePosition();
	UpdateSprites();
}

void VolumeMenu::Close() {
	isOpen_ = false;
	dragging_ = -1;
	SoundManager::GetInstance()->SaveSettings();
	SoundManager::GetInstance()->PlaySe(Se::kDecide);
}

float VolumeMenu::GetRowY(int32_t row) const {
	if (row == kRowBack) {
		return kBackY;
	}
	return kRowTop + kRowSpacing * static_cast<float>(row);
}

int32_t VolumeMenu::GetHoveredRow(const Vector2& mouse) const {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	const float left = (screenWidth - kPanelSize.x) / 2.0f + 30.0f;
	const float right = left + kPanelSize.x - 60.0f;
	for (int32_t row = 0; row < kNumRows; ++row) {
		float top = GetRowY(row);
		float rowLeft = left;
		float rowRight = right;
		// 「戻る」はボタンの幅だけ
		if (row == kRowBack) {
			rowLeft = (screenWidth - kLabelSize.x) / 2.0f;
			rowRight = rowLeft + kLabelSize.x;
		}
		if (mouse.x >= rowLeft && mouse.x <= rowRight && mouse.y >= top - 4.0f && mouse.y <= top + kRowHeight + 4.0f) {
			return row;
		}
	}
	return -1;
}

int32_t VolumeMenu::GetLevelFromMouseX(float x) const {
	float t = std::clamp((x - kTrackX) / kTrackWidth, 0.0f, 1.0f);
	return static_cast<int32_t>(std::round(t * static_cast<float>(SoundManager::kMaxVolumeLevel)));
}

void VolumeMenu::ChangeLevel(int32_t row, int32_t level) {
	SoundManager* sound = SoundManager::GetInstance();
	VolumeType type = GetVolumeType(row);
	level = std::clamp(level, 0, SoundManager::kMaxVolumeLevel);
	if (level == sound->GetVolumeLevel(type)) {
		return;
	}
	sound->SetVolumeLevel(type, level);
	// 効果音の大きさが分かるように、変えるたびに音を鳴らす（BGM は流れている曲で分かる）
	if (type != VolumeType::kBgm) {
		sound->PlaySe(Se::kCursor);
	}
}

void VolumeMenu::Update() {
	if (!isOpen_) {
		return;
	}
	Input* input = Input::GetInstance();
	SoundManager* sound = SoundManager::GetInstance();
	const int32_t prevSelected = selected_;

	// ESC でいつでも閉じる
	if (input->TriggerKey(DIK_ESCAPE)) {
		Close();
		return;
	}

	// キーで上下に選ぶ（端まで行ったら反対側へ）
	if (input->TriggerKey(DIK_W) || input->TriggerKey(DIK_UP)) {
		selected_ = (selected_ + kNumRows - 1) % kNumRows;
	}
	if (input->TriggerKey(DIK_S) || input->TriggerKey(DIK_DOWN)) {
		selected_ = (selected_ + 1) % kNumRows;
	}

	// マウスを動かして項目に乗せたら、その項目を選ぶ
	const Vector2& mouse = input->GetMousePosition();
	int32_t hovered = GetHoveredRow(mouse);
	if (hovered >= 0 && dragging_ < 0 && (mouse.x != lastMousePosition_.x || mouse.y != lastMousePosition_.y)) {
		selected_ = hovered;
	}
	lastMousePosition_ = mouse;

	if (selected_ != prevSelected) {
		sound->PlaySe(Se::kCursor);
	}

	if (selected_ < kNumSliders) {
		// A・D で音量を1段階ずつ変える
		int32_t level = sound->GetVolumeLevel(GetVolumeType(selected_));
		if (input->TriggerKey(DIK_A) || input->TriggerKey(DIK_LEFT)) {
			ChangeLevel(selected_, level - 1);
		}
		if (input->TriggerKey(DIK_D) || input->TriggerKey(DIK_RIGHT)) {
			ChangeLevel(selected_, level + 1);
		}
	} else if (input->TriggerKey(DIK_SPACE) || input->TriggerKey(DIK_RETURN)) {
		// 「戻る」で決定
		Close();
		return;
	}

	// クリック：スライダーの行ならドラッグ開始、「戻る」なら閉じる
	if (input->IsTriggerMouse(0) && hovered >= 0) {
		if (hovered == kRowBack) {
			Close();
			return;
		}
		dragging_ = hovered;
		selected_ = hovered;
	}
	// ドラッグ中はつまみをマウスの位置へ
	if (dragging_ >= 0) {
		if (input->IsPressMouse(0)) {
			ChangeLevel(dragging_, GetLevelFromMouseX(mouse.x));
		} else {
			dragging_ = -1;
		}
	}

	UpdateSprites();
}

void VolumeMenu::UpdateSprites() {
	SoundManager* sound = SoundManager::GetInstance();
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);

	// 選んでいる項目の下地
	if (selected_ == kRowBack) {
		spriteSelect_->SetSize({kLabelSize.x + 40.0f, kRowHeight + 8.0f});
		spriteSelect_->SetPosition({(screenWidth - kLabelSize.x) / 2.0f - 20.0f, kBackY - 4.0f});
	} else {
		spriteSelect_->SetSize({kPanelSize.x - 60.0f, kRowHeight + 8.0f});
		spriteSelect_->SetPosition({(screenWidth - kPanelSize.x) / 2.0f + 30.0f, GetRowY(selected_) - 4.0f});
	}

	for (int32_t i = 0; i < kNumSliders; ++i) {
		int32_t level = sound->GetVolumeLevel(GetVolumeType(i));
		float t = static_cast<float>(level) / static_cast<float>(SoundManager::kMaxVolumeLevel);
		spriteFills_[i]->SetSize({kTrackWidth * t, kTrackHeight});
		float y = GetRowY(i);
		spriteKnobs_[i]->SetPosition({kTrackX + kTrackWidth * t - kKnobSize.x / 2.0f, y + (kRowHeight - kKnobSize.y) / 2.0f});
		// 選んでいる項目は文字を明るく
		Vector4 color = i == selected_ ? Vector4{1.0f, 0.85f, 0.35f, 1.0f} : Vector4{0.8f, 0.77f, 0.72f, 1.0f};
		spriteLabels_[i]->SetColor(color);
		numbers_[i].SetNumber(level * 100 / SoundManager::kMaxVolumeLevel);
		numbers_[i].SetRightPosition({kNumberRight, y + (kRowHeight - kDigitSize.y) / 2.0f});
	}
	spriteBack_->SetColor(selected_ == kRowBack ? Vector4{1.0f, 0.85f, 0.35f, 1.0f} : Vector4{0.8f, 0.77f, 0.72f, 1.0f});
}

void VolumeMenu::Draw() {
	if (!isOpen_) {
		return;
	}
	spriteBackground_->Draw();
	spritePanel_->Draw();
	spriteSelect_->Draw();
	for (int32_t i = 0; i < kNumSliders; ++i) {
		spriteLabels_[i]->Draw();
		spriteTracks_[i]->Draw();
		spriteFills_[i]->Draw();
		spriteKnobs_[i]->Draw();
		numbers_[i].Draw();
		spritePercents_[i]->Draw();
	}
	spriteBack_->Draw();
	spriteHint_->Draw();
}
