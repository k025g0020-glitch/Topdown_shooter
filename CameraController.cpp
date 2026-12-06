#include "CameraController.h"
#include <algorithm>
#include <cmath>
#include <random>

using namespace KamataEngine;

void CameraController::Initialize(KamataEngine::Camera* camera) {
	camera_ = camera;
	camera_->Initialize();
	// 高さと距離から自キャラを見下ろす X軸回転角を求める
	camera_->rotation_ = {std::atan2(targetOffset_.y, -targetOffset_.z), 0.0f, 0.0f};
}

void CameraController::Reset() {
	const WorldTransform& targetWorldTransform = target_->GetWorldTransform();

	camera_->translation_ = calc::Add(targetWorldTransform.translation_, targetOffset_);
	camera_->UpdateMatrix();
	shakeTimer_ = 0;
	shakeOffset_ = {};
	zoom_ = 1.0f;
	zoomTarget_ = 1.0f;
	isFocused_ = false;
}

void CameraController::Shake(float power, int32_t frames) {
	// 今の揺れより弱い揺れは無視する（強い揺れが小さい揺れで上書きされないように）
	float currentPower = (shakeTimer_ > 0) ? shakePower_ * static_cast<float>(shakeTimer_) / static_cast<float>(shakeDuration_) : 0.0f;
	if (power < currentPower || frames <= 0) {
		return;
	}
	shakePower_ = power;
	shakeTimer_ = frames;
	shakeDuration_ = frames;
}

void CameraController::Update() {
	const WorldTransform& targetWorldTransform = target_->GetWorldTransform();

	// 前のフレームの揺れを取り除いてから追従の計算をする
	camera_->translation_ = calc::Subtract(camera_->translation_, shakeOffset_);
	shakeOffset_ = {};

	// 追従目標 = 自キャラ位置 + オフセット + 移動方向への先読み（XZ平面）
	// 先読みには「実際に動いた量」を使う。入力しているだけで壁に止められているときは先読みしない
	// 寄っているときは先読みしない
	Vector3 lookAhead = isFocused_ ? Vector3{} : calc::Multiply(kVelocityBias, target_->GetMoveAmount());
	lookAhead.y = 0.0f;
	float lookAheadLength = calc::Length(lookAhead);
	if (lookAheadLength > kMaxLookAhead) {
		lookAhead = calc::Multiply(kMaxLookAhead / lookAheadLength, lookAhead);
	}
	// 寄る演出：見下ろす角度はそのままで、距離だけ縮める
	zoom_ += (zoomTarget_ - zoom_) * kZoomRate;
	Vector3 offset = calc::Multiply(zoom_, targetOffset_);
	targetPosition_ = calc::Add(targetWorldTransform.translation_, offset);
	targetPosition_.x += lookAhead.x;
	targetPosition_.z += lookAhead.z;

	// 補間して滑らかに追従
	camera_->translation_ = calc::Lerp(camera_->translation_, targetPosition_, kInterpolationRate);

	// 自キャラが画面外に出ないようマージンで制限（X・Z）
	camera_->translation_.x = std::clamp(camera_->translation_.x, targetWorldTransform.translation_.x + offset.x + kMargin.left, targetWorldTransform.translation_.x + offset.x + kMargin.right);
	camera_->translation_.z = std::clamp(camera_->translation_.z, targetWorldTransform.translation_.z + offset.z + kMargin.bottom, targetWorldTransform.translation_.z + offset.z + kMargin.top);

	// 移動可能範囲で制限（X・Z）
	camera_->translation_.x = std::clamp(camera_->translation_.x, movableArea_.left, movableArea_.right);
	camera_->translation_.z = std::clamp(camera_->translation_.z, movableArea_.bottom, movableArea_.top);

	// 画面の揺れ（時間とともに弱まる）
	if (shakeTimer_ > 0) {
		static std::mt19937 engine{std::random_device{}()};
		float power = shakePower_ * static_cast<float>(shakeTimer_) / static_cast<float>(shakeDuration_);
		std::uniform_real_distribution<float> dist(-power, power);
		shakeOffset_ = {dist(engine), dist(engine) * 0.5f, dist(engine)};
		camera_->translation_ = calc::Add(camera_->translation_, shakeOffset_);
		--shakeTimer_;
	}

	camera_->UpdateMatrix();
}
