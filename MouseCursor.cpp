#define NOMINMAX
#include "MouseCursor.h"
#include <Windows.h>
#include <algorithm>

using namespace KamataEngine;

MouseCursor* MouseCursor::GetInstance() {
	static MouseCursor instance;
	return &instance;
}

MouseCursor::~MouseCursor() {
	// 消したままにしないよう、Windows のカーソルを戻す
	SetSystemCursorVisible(true);
	delete spritePointer_;
	delete spriteAim_;
	delete spriteAimTarget_;
}

void MouseCursor::Initialize() {
	if (isInitialized_) {
		return;
	}
	isInitialized_ = true;

	spritePointer_ = Sprite::Create(TextureManager::Load("cursor/pointer.png"), {0.0f, 0.0f});
	spritePointer_->SetSize(kPointerSize);
	// 照準は中心をマウスの位置に合わせ、中心で回す
	spriteAim_ = Sprite::Create(TextureManager::Load("cursor/aim.png"), {0.0f, 0.0f});
	spriteAim_->SetSize(kAimSize);
	spriteAim_->SetAnchorPoint({0.5f, 0.5f});
	spriteAimTarget_ = Sprite::Create(TextureManager::Load("cursor/aim_target.png"), {0.0f, 0.0f});
	spriteAimTarget_->SetSize(kAimSize);
	spriteAimTarget_->SetAnchorPoint({0.5f, 0.5f});

	// ウィンドウの種類（クラス）のカーソルをなしにする
	// こうすると、画面の中で一度カーソルを消せば Windows が矢印に戻さなくなる（タイトルバーの上では普通に出る）
	HWND hwnd = WinApp::GetInstance()->GetHwnd();
	SetClassLongPtr(hwnd, GCLP_HCURSOR, 0);
}

bool MouseCursor::IsInsideWindow() const {
	HWND hwnd = WinApp::GetInstance()->GetHwnd();
	if (GetForegroundWindow() != hwnd) {
		return false;
	}
	POINT point;
	if (!GetCursorPos(&point) || !ScreenToClient(hwnd, &point)) {
		return false;
	}
	RECT rect;
	GetClientRect(hwnd, &rect);
	return point.x >= rect.left && point.x < rect.right && point.y >= rect.top && point.y < rect.bottom;
}

void MouseCursor::SetSystemCursorVisible(bool visible) {
	if (isSystemCursorHidden_ == !visible) {
		return;
	}
	isSystemCursorHidden_ = !visible;
	// ShowCursor は「表示の回数」を数えていて、0 以上で表示・負で非表示になる
	// SetCursor だけだと、エンジンや ImGui がカーソルを矢印に戻して一瞬見えることがあるので、こちらで確実に消す
	if (visible) {
		while (ShowCursor(TRUE) < 0) {
		}
	} else {
		while (ShowCursor(FALSE) >= 0) {
		}
	}
}

void MouseCursor::Update() {
	if (!isInitialized_) {
		return;
	}
	Input* input = Input::GetInstance();
	position_ = input->GetMousePosition();

	// 画面の中にあるときだけ、Windows のカーソルを消して画像のカーソルを出す
	isVisible_ = IsInsideWindow();
	SetSystemCursorVisible(!isVisible_);
	if (isVisible_) {
		SetCursor(nullptr);
	}

	// 照準はゆっくり回り、敵の上では速く回る
	rotation_ += mode_ == Mode::kAimTarget ? kAimTargetSpinSpeed : kAimSpinSpeed;
	// クリックした瞬間に縮み、すぐ元に戻る
	if (input->IsTriggerMouse(0)) {
		scale_ = kClickShrink;
	}
	scale_ += (1.0f - scale_) * kScaleReturnRate;

	if (mode_ == Mode::kPointer) {
		spritePointer_->SetPosition({position_.x - kPointerHotspot.x, position_.y - kPointerHotspot.y});
	} else {
		Sprite* sprite = mode_ == Mode::kAimTarget ? spriteAimTarget_ : spriteAim_;
		sprite->SetPosition(position_);
		sprite->SetRotation(rotation_);
		sprite->SetSize({kAimSize.x * scale_, kAimSize.y * scale_});
	}
}

void MouseCursor::Draw() {
	if (!isInitialized_ || !isVisible_) {
		return;
	}
	Sprite::PreDraw();
	switch (mode_) {
	case Mode::kPointer:
		spritePointer_->Draw();
		break;
	case Mode::kAim:
		spriteAim_->Draw();
		break;
	case Mode::kAimTarget:
		spriteAimTarget_->Draw();
		break;
	}
	Sprite::PostDraw();
}
