#pragma once
#define NOMINMAX

#include "KamataEngine.h"
#include "Player.h"
#include "calc.h"
#include <algorithm>

class Player;

struct Rect {
	float left = 0.0f;
	float right = 1.0f;
	float bottom = 0.0f;
	float top = 1.0f;
};

class CameraController {
public:
	void Initialize(KamataEngine::Camera* camera);
	void Update();
	void Reset();
	void SetTarget(Player* target) { target_ = target; }
	void SetMovableArea(const Rect& area) { movableArea_ = area; }
	// 画面を揺らす（power: 揺れの大きさ, frames: 揺れる時間<フレーム>）。だんだん弱まる
	void Shake(float power, int32_t frames);
	// 追従している相手に寄る（zoom: 1 = 通常, 小さいほど近づく）。先読みもやめて相手を画面の中央にとらえる
	void FocusOnTarget(float zoom) {
		zoomTarget_ = zoom;
		isFocused_ = true;
	}

private:
	KamataEngine::Camera* camera_ = nullptr;
	Player* target_ = nullptr;

	// 斜め見下ろし用のオフセット（上に14、手前に10.5。見下ろす角度は前と同じ）
	KamataEngine::Vector3 targetOffset_ = {0.0f, 14.0f, -10.5f};

	Rect movableArea_ = {0.0f, 100.0f, 0.0f, 100.0f};

	KamataEngine::Vector3 targetPosition_;

	static inline const float kInterpolationRate = 0.1f;

	static inline const float kVelocityBias = 10.0f;
	// 先読みの最大距離（前転などで一気に動いたときにカメラが飛び出さないように）
	static inline const float kMaxLookAhead = 2.0f;

	static inline const Rect kMargin = {-3.0f, 3.0f, -2.0f, 2.0f};

	// 寄る演出（zoom_ を zoomTarget_ へ少しずつ近づける）
	float zoom_ = 1.0f;
	float zoomTarget_ = 1.0f;
	bool isFocused_ = false;
	static inline const float kZoomRate = 0.03f;

	// 画面の揺れ
	float shakePower_ = 0.0f;
	int32_t shakeTimer_ = 0;
	int32_t shakeDuration_ = 1;
	// 前のフレームで加えた揺れの分（次のフレームで元に戻してから追従させる）
	KamataEngine::Vector3 shakeOffset_ = {};
};
