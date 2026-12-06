#define NOMINMAX
#include "PlayerDeathEffect.h"
#include "CameraController.h"
#include "FireParticles.h"
#include "SoundManager.h"
#include "calc.h"
#include <algorithm>
#include <cmath>
#include <random>

using namespace KamataEngine;

namespace {
std::mt19937& RandomEngine() {
	static std::mt19937 engine{std::random_device{}()};
	return engine;
}
float RandomRange(float min, float max) {
	std::uniform_real_distribution<float> dist(min, max);
	return dist(RandomEngine());
}
// 0→1 をなめらかにつなぐ（始めと終わりがゆっくり）
float SmoothStep(float t) {
	t = std::clamp(t, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}
// start から end までの間で、今どこまで進んだか（0→1）
float Progress(int32_t frame, int32_t start, int32_t end) {
	return std::clamp(static_cast<float>(frame - start) / static_cast<float>(end - start), 0.0f, 1.0f);
}
Vector4 LerpColor(const Vector4& a, const Vector4& b, float t) {
	return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1.0f};
}
} // namespace

PlayerDeathEffect::~PlayerDeathEffect() {
	delete embers_;
	delete spriteFlash_;
	delete spriteVignette_;
	delete spriteDim_;
	delete spriteText_;
	delete spriteSubtext_;
	delete spriteLines_[0];
	delete spriteLines_[1];
}

void PlayerDeathEffect::Initialize(const Setup& setup, Camera* camera, Model* fireModel, MapChipField* mapChipField, CameraController* cameraController) {
	setup_ = setup;
	camera_ = camera;
	cameraController_ = cameraController;
	frame_ = 0;

	forward_ = {std::sin(setup_.rotationY), 0.0f, std::cos(setup_.rotationY)};
	right_ = {forward_.z, 0.0f, -forward_.x};

	// 部品（体・右腕・左腕・杖）
	pieces_.clear();
	auto addPiece = [this](Model* model, const Matrix4x4& matrix, bool isStaff) {
		if (!model) {
			return;
		}
		Piece& piece = pieces_.emplace_back();
		piece.model = model;
		piece.start = matrix;
		piece.isStaff = isStaff;
		piece.worldTransform.Initialize();
		piece.worldTransform.matWorld_ = matrix;
		piece.worldTransform.TransferMatrix();
	};
	addPiece(setup_.bodyModel, setup_.body, false);
	addPiece(setup_.armModel, setup_.rightArm, false);
	addPiece(setup_.armModel, setup_.leftArm, false);
	addPiece(setup_.staffModel, setup_.staff, true);
	bodyMotion_ = calc::MakeIdentity4x4();

	bodyColor_.Initialize();
	bodyColor_.SetColor(kFlashColor);

	// 火の粉
	embers_ = new FireParticles();
	embers_->Initialize(fireModel, camera_, mapChipField);

	// 画面の描画（テクスチャ 0 番は真っ白な画像）
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	const float screenHeight = static_cast<float>(WinApp::kWindowHeight);
	spriteFlash_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteFlash_->SetSize({screenWidth, screenHeight});
	spriteVignette_ = Sprite::Create(TextureManager::Load("death/vignette.png"), {0.0f, 0.0f});
	spriteVignette_->SetSize({screenWidth, screenHeight});
	spriteDim_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteDim_->SetSize({screenWidth, screenHeight});
	spriteText_ = Sprite::Create(TextureManager::Load("death/text.png"), {0.0f, 0.0f});
	spriteSubtext_ = Sprite::Create(TextureManager::Load("death/subtext.png"), {0.0f, 0.0f});
	uint32_t lineTexture = TextureManager::Load("death/line.png");
	for (Sprite*& line : spriteLines_) {
		line = Sprite::Create(lineTexture, {0.0f, 0.0f});
	}
	UpdateSprites();

	// やられた瞬間に画面が揺れる
	if (cameraController_) {
		cameraController_->Shake(0.35f, 20);
	}
}

void PlayerDeathEffect::Update() {
	bodyMotion_ = MakeBodyMotion();

	for (Piece& piece : pieces_) {
		if (piece.isStaff) {
			// 杖：ひざをつくころに手から離れ、床に転がる
			if (!piece.released && frame_ >= kStaffRelease) {
				ReleaseStaff(piece, bodyMotion_);
			}
			if (piece.released) {
				UpdateStaff(piece);
				piece.worldTransform.matWorld_ = calc::Multiply(piece.orientation, calc::MakeTranslateMatrix(piece.position));
				piece.worldTransform.TransferMatrix();
				continue;
			}
		}
		piece.worldTransform.matWorld_ = calc::Multiply(piece.start, bodyMotion_);
		piece.worldTransform.TransferMatrix();
	}

	// 時間が動き出したら、カメラがゆっくり寄っていく
	if (frame_ == kHitStopTime && cameraController_) {
		cameraController_->FocusOnTarget(kCameraZoom);
	}
	// 床に倒れた瞬間：揺れと火の粉
	if (frame_ == kCollapseEnd) {
		if (cameraController_) {
			cameraController_->Shake(0.25f, 15);
		}
		EmitEmbers(30);
	}

	// 火の粉：倒れ込む間は少し、倒れた後は燃え上がるように多く、燃え尽きるにつれて減る
	if (frame_ >= kStaggerEnd && frame_ < kCollapseEnd) {
		if (frame_ % 2 == 0) {
			EmitEmbers(1);
		}
	} else if (frame_ >= kCollapseEnd && frame_ < kDissolveStart) {
		EmitEmbers(3);
	} else if (frame_ >= kDissolveStart && frame_ < kDissolveEnd) {
		float k = Progress(frame_, kDissolveStart, kDissolveEnd);
		EmitEmbers(k < 0.5f ? 2 : 1);
	}
	embers_->Update();

	UpdateColor();
	UpdateSprites();

	// 「力尽きた…」の文字が浮かび始めたら、恐怖の音と、やられた後の BGM
	if (frame_ == kTextStart) {
		SoundManager::GetInstance()->PlaySe(Se::kDread);
		SoundManager::GetInstance()->PlayBgm(Bgm::kGameOver, 2.0f);
	}

	// 最後まで進んだら止める（フェードアウト中も文字を出したままにする）
	if (frame_ < kDuration) {
		++frame_;
	}
}

Matrix4x4 PlayerDeathEffect::MakeBodyMotion() const {
	float tilt = 0.0f;   // 前への傾き（負で後ろへ）
	float sink = 0.0f;   // 下がる高さ
	float squashY = 1.0f; // 燃え尽きてつぶれる割合

	if (frame_ < kHitStopTime) {
		// 時間が止まっている
	} else if (frame_ < kStaggerEnd) {
		// 後ろへのけぞる
		tilt = -kStaggerAngle * SmoothStep(Progress(frame_, kHitStopTime, kStaggerEnd));
	} else if (frame_ < kKneelEnd) {
		// ひざをつき、前かがみになる
		float t = SmoothStep(Progress(frame_, kStaggerEnd, kKneelEnd));
		tilt = -kStaggerAngle + (kKneelAngle + kStaggerAngle) * t;
		sink = kKneelSink * t;
	} else if (frame_ < kCollapseEnd) {
		// 前へ倒れ込む（だんだん速く）
		float t = Progress(frame_, kKneelEnd, kCollapseEnd);
		float e = t * t;
		tilt = kKneelAngle + (kFallAngle - kKneelAngle) * e;
		sink = kKneelSink * (1.0f - e);
	} else {
		tilt = kFallAngle;
	}
	// 燃え尽きて床に消えていく
	if (frame_ >= kDissolveStart) {
		float k = Progress(frame_, kDissolveStart, kDissolveEnd);
		squashY = 1.0f - 0.95f * SmoothStep(k);
		sink += 0.15f * k;
	}

	// 前へ倒れるときは前のふち、後ろへのけぞるときは後ろのふちを支点にする
	float edge = (tilt >= 0.0f) ? kEdge : -kEdge;
	Vector3 pivot = {setup_.position.x + forward_.x * edge, kFloorY, setup_.position.z + forward_.z * edge};
	// ワールドの回転を自キャラの向きに合わせて戻し → X軸で傾け → また向きを戻す
	const float yaw = setup_.rotationY;
	Matrix4x4 rotate = calc::Multiply(calc::Multiply(calc::MakeRotateYMatrix(-yaw), calc::MakeRotateXMatrix(tilt)), calc::MakeRotateYMatrix(yaw));
	Matrix4x4 motion = calc::Multiply(calc::Multiply(calc::MakeTranslateMatrix({-pivot.x, -pivot.y, -pivot.z}), rotate), calc::MakeTranslateMatrix(pivot));
	motion = calc::Multiply(motion, calc::MakeTranslateMatrix({0.0f, -sink, 0.0f}));
	// 床を基準に縦につぶす
	Matrix4x4 squash = calc::Multiply(calc::Multiply(calc::MakeTranslateMatrix({0.0f, -kFloorY, 0.0f}), calc::MakeScaleMatrix({1.0f, squashY, 1.0f})), calc::MakeTranslateMatrix({0.0f, kFloorY, 0.0f}));
	return calc::Multiply(motion, squash);
}

void PlayerDeathEffect::ReleaseStaff(Piece& staff, const Matrix4x4& bodyMotion) {
	Matrix4x4 current = calc::Multiply(staff.start, bodyMotion);
	staff.orientation = current;
	staff.orientation.m[3][0] = 0.0f;
	staff.orientation.m[3][1] = 0.0f;
	staff.orientation.m[3][2] = 0.0f;
	staff.position = {current.m[3][0], current.m[3][1], current.m[3][2]};
	// 手から離れて、少し前と右へ跳ねる
	staff.velocity = calc::Add(calc::Multiply(0.012f, forward_), calc::Multiply(0.025f, right_));
	staff.velocity.y = 0.04f;
	// 正面の向きを軸にして横へ倒れる
	staff.tipAxis = forward_;
	staff.tipRemaining = kStaffTipAngle;
	staff.released = true;
}

void PlayerDeathEffect::UpdateStaff(Piece& staff) {
	// 倒れる（床に着いても倒れきるまで回す）
	if (staff.tipRemaining > 0.0f) {
		float angle = std::min(kStaffTipSpeed, staff.tipRemaining);
		staff.tipRemaining -= angle;
		staff.orientation = calc::Multiply(staff.orientation, calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, calc::Multiply(angle, staff.tipAxis), {0.0f, 0.0f, 0.0f}));
	}
	// 燃え尽きるときは、体と一緒に床に沈む
	if (frame_ >= kDissolveStart) {
		staff.position.y -= 0.004f;
	}
	if (staff.resting) {
		return;
	}
	staff.velocity.y -= kStaffGravity;
	staff.position = calc::Add(staff.position, staff.velocity);
	const float floorY = kFloorY + 0.03f;
	if (staff.position.y < floorY) {
		staff.position.y = floorY;
		if (staff.velocity.y < -0.03f) {
			// カランと弾む
			staff.velocity = {staff.velocity.x * 0.5f, -staff.velocity.y * 0.3f, staff.velocity.z * 0.5f};
		} else {
			staff.velocity = {};
			staff.resting = true;
		}
	}
}

void PlayerDeathEffect::EmitEmbers(int32_t count) {
	if (pieces_.empty()) {
		return;
	}
	// 体のモデルの中の適当な点（モデルの座標）を、今の体の行列で動かして出す位置にする
	const Matrix4x4& bodyMatrix = pieces_.front().worldTransform.matWorld_;
	for (int32_t i = 0; i < count; ++i) {
		Vector3 local = {RandomRange(-0.15f, 0.15f), RandomRange(-0.35f, 0.45f), RandomRange(-0.12f, 0.12f)};
		Vector3 position = calc::Transform(local, bodyMatrix);
		Vector3 velocity = {RandomRange(-0.01f, 0.01f), RandomRange(0.02f, 0.05f), RandomRange(-0.01f, 0.01f)};
		embers_->Emit(position, velocity, static_cast<int32_t>(RandomRange(30.0f, 55.0f)), RandomRange(0.15f, 0.3f), 0.02f);
	}
}

void PlayerDeathEffect::UpdateColor() {
	Vector4 color = {1.0f, 1.0f, 1.0f, 1.0f};
	if (frame_ < kHitStopTime) {
		// 時間が止まっている間は、白と赤に点滅する
		color = ((frame_ / 3) % 2 == 0) ? kFlashColor : kRedColor;
	} else if (frame_ < kCollapseEnd) {
		color = {1.0f, 1.0f, 1.0f, 1.0f};
	} else if (frame_ < kDissolveStart) {
		// 倒れた体が残り火のように光り、ゆらめく
		float t = SmoothStep(Progress(frame_, kCollapseEnd, kCollapseEnd + 25));
		float flicker = 1.0f + 0.15f * std::sin(static_cast<float>(frame_) * 0.3f);
		Vector4 ember = LerpColor({1.0f, 1.0f, 1.0f, 1.0f}, kEmberColor, t);
		color = {ember.x * flicker, ember.y * flicker, ember.z * flicker, 1.0f};
	} else {
		// 燃え尽きて灰の色になる
		color = LerpColor(kEmberColor, kAshColor, SmoothStep(Progress(frame_, kDissolveStart, kDissolveStart + 35)));
	}
	bodyColor_.SetColor(color);
	// 体の部品は、すべてこの色で描く
}

void PlayerDeathEffect::UpdateSprites() {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);

	// 一瞬、画面全体が赤く光る
	float flash = (frame_ < kHitStopTime) ? 0.45f * (1.0f - static_cast<float>(frame_) / static_cast<float>(kHitStopTime)) : 0.0f;
	spriteFlash_->SetColor({1.0f, 0.15f, 0.1f, flash});

	// 画面のふち：はじめは暗い赤、文字が出るころには黒くなる
	float textT = Progress(frame_, kTextStart, kTextStart + kTextFadeTime);
	float vignetteAlpha = 0.85f * Progress(frame_, 0, 40) + 0.1f * textT;
	spriteVignette_->SetColor({0.5f * (1.0f - textT), 0.02f * (1.0f - textT), 0.0f, vignetteAlpha});

	// 画面全体を暗くする
	spriteDim_->SetColor({0.0f, 0.0f, 0.0f, 0.5f * textT});

	// 「力尽きた…」：少し大きいところから、元の大きさに縮みながら浮かび上がる
	float textScale = 1.1f - 0.1f * SmoothStep(textT);
	Vector2 textSize = {kTextSize.x * textScale, kTextSize.y * textScale};
	spriteText_->SetSize(textSize);
	spriteText_->SetPosition({(screenWidth - textSize.x) / 2.0f, kTextCenterY - textSize.y / 2.0f});
	spriteText_->SetColor({1.0f, 1.0f, 1.0f, textT});

	// 下の小さな文字は少し遅れて出る
	float subT = Progress(frame_, kTextStart + 25, kTextStart + 25 + kTextFadeTime);
	spriteSubtext_->SetSize(kSubtextSize);
	spriteSubtext_->SetPosition({(screenWidth - kSubtextSize.x) / 2.0f, kSubtextCenterY - kSubtextSize.y / 2.0f});
	spriteSubtext_->SetColor({1.0f, 1.0f, 1.0f, subT});

	// 飾りの線：中央から左右へのびる
	float lineWidth = kLineSize.x * (0.2f + 0.8f * SmoothStep(textT));
	for (int32_t i = 0; i < 2; ++i) {
		float centerY = kTextCenterY + (i == 0 ? -kLineOffsetY : kLineOffsetY);
		spriteLines_[i]->SetSize({lineWidth, kLineSize.y});
		spriteLines_[i]->SetPosition({(screenWidth - lineWidth) / 2.0f, centerY - kLineSize.y / 2.0f});
		spriteLines_[i]->SetColor({1.0f, 1.0f, 1.0f, textT});
	}
}

void PlayerDeathEffect::Draw() {
	// 燃え尽きるまで体と杖を描く
	if (frame_ < kDissolveEnd) {
		for (Piece& piece : pieces_) {
			piece.model->Draw(piece.worldTransform, *camera_, &bodyColor_);
		}
	}
	embers_->Draw();
}

void PlayerDeathEffect::DrawSprite() {
	Sprite::PreDraw();
	spriteVignette_->Draw();
	spriteFlash_->Draw();
	spriteDim_->Draw();
	spriteLines_[0]->Draw();
	spriteLines_[1]->Draw();
	spriteText_->Draw();
	spriteSubtext_->Draw();
	Sprite::PostDraw();
}
