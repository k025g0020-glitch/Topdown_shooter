#define NOMINMAX
#include "PauseMenu.h"
#include "SoundManager.h"
#include <algorithm>
#include <cmath>

using namespace KamataEngine;

PauseMenu::~PauseMenu() {
	delete volumeMenu_;
	delete spriteBackground_;
	delete spritePanel_;
	delete spriteMenuBar_;
	delete spriteCursor_;
	delete spriteHint_;
	for (Sprite* sprite : spriteMenuItems_) {
		delete sprite;
	}
}

void PauseMenu::Initialize() {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	const float screenHeight = static_cast<float>(WinApp::kWindowHeight);

	volumeMenu_ = new VolumeMenu();
	volumeMenu_->Initialize();

	// 画面全体を暗くする（テクスチャ0 = 白1x1を黒く塗って使う）
	spriteBackground_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteBackground_->SetSize({screenWidth, screenHeight});
	spriteBackground_->SetColor({0.0f, 0.0f, 0.0f, 0.6f});

	spritePanel_ = Sprite::Create(TextureManager::Load("pause/panel.png"), {(screenWidth - kPanelSize.x) / 2.0f, kPanelTop});
	spritePanel_->SetSize(kPanelSize);

	spriteMenuBar_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteMenuBar_->SetSize({kMenuSize.x + 40.0f, kMenuSize.y - 4.0f});
	spriteMenuBar_->SetColor({0.9f, 0.4f, 0.1f, 0.35f});

	spriteCursor_ = Sprite::Create(TextureManager::Load("titleui/cursor.png"), {0.0f, 0.0f});
	spriteCursor_->SetSize({kCursorSize, kCursorSize});

	spriteHint_ = Sprite::Create(TextureManager::Load("pause/hint.png"), {(screenWidth - kHintSize.x) / 2.0f, kPanelTop + kPanelSize.y + 12.0f});
	spriteHint_->SetSize(kHintSize);

	const char* menuTextures[kNumMenuItems] = {"pause/menu_resume.png", "pause/menu_volume.png", "pause/menu_exit.png"};
	for (int32_t i = 0; i < kNumMenuItems; ++i) {
		spriteMenuItems_[i] = Sprite::Create(TextureManager::Load(menuTextures[i]), {(screenWidth - kMenuSize.x) / 2.0f, GetItemY(i)});
		spriteMenuItems_[i]->SetSize(kMenuSize);
	}
	UpdateSprites();
}

void PauseMenu::Open() {
	isOpen_ = true;
	selected_ = kMenuResume;
	timer_ = 0;
	lastMousePosition_ = Input::GetInstance()->GetMousePosition();
	SoundManager::GetInstance()->PlaySe(Se::kDecide);
	UpdateSprites();
}

int32_t PauseMenu::GetHoveredItem(const Vector2& mouse) const {
	const float left = (static_cast<float>(WinApp::kWindowWidth) - kMenuSize.x) / 2.0f;
	for (int32_t i = 0; i < kNumMenuItems; ++i) {
		float top = GetItemY(i);
		if (mouse.x >= left && mouse.x <= left + kMenuSize.x && mouse.y >= top && mouse.y <= top + kMenuSize.y) {
			return i;
		}
	}
	return -1;
}

PauseMenu::Result PauseMenu::Decide(int32_t item) {
	SoundManager::GetInstance()->PlaySe(Se::kDecide);
	switch (item) {
	case kMenuResume:
		isOpen_ = false;
		return Result::kResume;
	case kMenuVolume:
		volumeMenu_->Open();
		return Result::kNone;
	case kMenuExit:
		isOpen_ = false;
		return Result::kExit;
	default:
		return Result::kNone;
	}
}

PauseMenu::Result PauseMenu::Update() {
	if (!isOpen_) {
		return Result::kNone;
	}
	++timer_;

	// 音量設定を開いている間は、そちらだけ動かす（ESC で音量設定だけ閉じる）
	if (volumeMenu_->IsOpen()) {
		volumeMenu_->Update();
		// 閉じた後にマウスの位置で選び直さないよう、今の位置を覚えておく
		lastMousePosition_ = Input::GetInstance()->GetMousePosition();
		return Result::kNone;
	}

	Input* input = Input::GetInstance();

	// ESC でゲームに戻る
	if (input->TriggerKey(DIK_ESCAPE)) {
		SoundManager::GetInstance()->PlaySe(Se::kDecide);
		isOpen_ = false;
		return Result::kResume;
	}

	const int32_t prevSelected = selected_;
	// キーで上下に選ぶ（端まで行ったら反対側へ）
	if (input->TriggerKey(DIK_W) || input->TriggerKey(DIK_UP)) {
		selected_ = (selected_ + kNumMenuItems - 1) % kNumMenuItems;
	}
	if (input->TriggerKey(DIK_S) || input->TriggerKey(DIK_DOWN)) {
		selected_ = (selected_ + 1) % kNumMenuItems;
	}
	// マウスを動かして項目に乗せたら、その項目を選ぶ
	const Vector2& mouse = input->GetMousePosition();
	int32_t hovered = GetHoveredItem(mouse);
	if (hovered >= 0 && (mouse.x != lastMousePosition_.x || mouse.y != lastMousePosition_.y)) {
		selected_ = hovered;
	}
	lastMousePosition_ = mouse;
	if (selected_ != prevSelected) {
		SoundManager::GetInstance()->PlaySe(Se::kCursor);
	}

	Result result = Result::kNone;
	// 決定：SPACE / ENTER、または項目の上でクリック
	if (input->TriggerKey(DIK_SPACE) || input->TriggerKey(DIK_RETURN)) {
		result = Decide(selected_);
	} else if (hovered >= 0 && input->IsTriggerMouse(0)) {
		selected_ = hovered;
		result = Decide(hovered);
	}

	UpdateSprites();
	return result;
}

void PauseMenu::UpdateSprites() {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	for (int32_t i = 0; i < kNumMenuItems; ++i) {
		Vector4 color = i == selected_ ? Vector4{1.0f, 0.85f, 0.35f, 1.0f} : Vector4{0.75f, 0.72f, 0.68f, 1.0f};
		spriteMenuItems_[i]->SetColor(color);
	}
	float selectedY = GetItemY(selected_);
	float barLeft = (screenWidth - kMenuSize.x) / 2.0f - 20.0f;
	spriteMenuBar_->SetPosition({barLeft, selectedY + 2.0f});
	// ▶ を左右に小さく揺らす
	float cursorOffset = std::sin(static_cast<float>(timer_) * 0.15f) * 4.0f;
	spriteCursor_->SetPosition({barLeft + 10.0f + cursorOffset, selectedY + (kMenuSize.y - kCursorSize) / 2.0f});
}

void PauseMenu::Draw() {
	if (!isOpen_) {
		return;
	}
	Sprite::PreDraw();
	spriteBackground_->Draw();
	spritePanel_->Draw();
	spriteMenuBar_->Draw();
	for (Sprite* item : spriteMenuItems_) {
		item->Draw();
	}
	spriteCursor_->Draw();
	spriteHint_->Draw();
	// 音量設定はポーズ画面の上に重ねる
	volumeMenu_->Draw();
	Sprite::PostDraw();
}
