#pragma once
#include "KamataEngine.h"
#include <list>

class CameraController;
class FireParticles;
class MapChipField;

// プレイヤー（魔法使い）がやられたときの演出
//   1. 時間が止まり、赤と白に点滅する（ヒットストップ）。画面のふちが赤く暗くなる
//   2. よろめいて後ろへのけぞり、ひざをつき、前へ倒れ込む。杖が手から離れて床に転がる
//   3. 倒れた体が残り火のように光り、火の粉を散らしながら燃え尽きて床に消えていく
//   4. カメラが寄っていき、画面が暗くなって「力尽きた…」の文字が浮かび上がる
class PlayerDeathEffect {
public:
	// 倒された瞬間の魔法使いの姿
	struct Setup {
		KamataEngine::Model* bodyModel = nullptr;
		KamataEngine::Model* armModel = nullptr;
		KamataEngine::Model* staffModel = nullptr;
		KamataEngine::Matrix4x4 body;
		KamataEngine::Matrix4x4 rightArm;
		KamataEngine::Matrix4x4 leftArm;
		KamataEngine::Matrix4x4 staff;
		KamataEngine::Vector3 position = {}; // 自キャラの位置
		float rotationY = 0.0f;              // 自キャラの向き
	};

	~PlayerDeathEffect();

	void Initialize(const Setup& setup, KamataEngine::Camera* camera, KamataEngine::Model* fireModel, MapChipField* mapChipField, CameraController* cameraController);
	void Update();
	// 3Dの描画（倒れる魔法使いと火の粉）
	void Draw();
	// 画面の描画（画面のふちの暗さ・文字）
	void DrawSprite();

	// ヒットストップ中か（この間はまわりの時間も止める）
	bool IsHitStop() const { return frame_ < kHitStopTime; }
	bool IsFinished() const { return frame_ >= kDuration; }

private:
	// 部品1つ分
	struct Piece {
		KamataEngine::Model* model = nullptr;
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::Matrix4x4 start; // 倒された瞬間の行列
		bool isStaff = false;
		// 手から離れた後の杖の動き
		bool released = false;
		KamataEngine::Matrix4x4 orientation;
		KamataEngine::Vector3 position = {};
		KamataEngine::Vector3 velocity = {};
		KamataEngine::Vector3 tipAxis = {};
		float tipRemaining = 0.0f;
		bool resting = false;
	};

	// 体全体の動き（のけぞる・ひざをつく・倒れる・燃え尽きる）の行列
	KamataEngine::Matrix4x4 MakeBodyMotion() const;
	// 杖を手から離す
	void ReleaseStaff(Piece& staff, const KamataEngine::Matrix4x4& bodyMotion);
	// 手から離れた杖を落とす
	void UpdateStaff(Piece& staff);
	// 体のあちこちから火の粉を出す（count: 数）
	void EmitEmbers(int32_t count);
	// 体の色を決める
	void UpdateColor();
	// 画面の描画の色と大きさを決める
	void UpdateSprites();

	Setup setup_;
	std::list<Piece> pieces_; // WorldTransform をコピーしないよう、その場で作る list にする
	KamataEngine::Camera* camera_ = nullptr;
	CameraController* cameraController_ = nullptr;
	FireParticles* embers_ = nullptr;
	KamataEngine::ObjectColor bodyColor_;
	KamataEngine::Vector3 forward_ = {}; // 自キャラの正面の向き
	KamataEngine::Vector3 right_ = {};   // 自キャラの右の向き
	KamataEngine::Matrix4x4 bodyMotion_; // 今のフレームの体全体の動き
	int32_t frame_ = 0;

	// 画面の描画
	KamataEngine::Sprite* spriteFlash_ = nullptr;    // 一瞬赤く光る（画面全体）
	KamataEngine::Sprite* spriteVignette_ = nullptr; // 画面のふちを暗くする
	KamataEngine::Sprite* spriteDim_ = nullptr;      // 画面全体を暗くする
	KamataEngine::Sprite* spriteText_ = nullptr;     // 「力尽きた…」
	KamataEngine::Sprite* spriteSubtext_ = nullptr;  // その下の小さな文字
	KamataEngine::Sprite* spriteLines_[2] = {};      // 文字の上下の飾りの線

	// ---- 時間<フレーム> ----
	static inline const int32_t kHitStopTime = 24;   // 時間が止まる
	static inline const int32_t kStaggerEnd = 38;    // 後ろへのけぞる
	static inline const int32_t kKneelEnd = 54;      // ひざをつく
	static inline const int32_t kCollapseEnd = 70;   // 前へ倒れ込む（ここで床に倒れる）
	static inline const int32_t kStaffRelease = 42;  // 杖が手から離れる
	static inline const int32_t kDissolveStart = 125; // 燃え尽きて床に消え始める
	static inline const int32_t kDissolveEnd = 180;   // 消え終わる
	static inline const int32_t kTextStart = 110;    // 文字が浮かび始める
	static inline const int32_t kTextFadeTime = 50;  // 文字が浮かび上がるのにかかる時間
	static inline const int32_t kDuration = 280;     // 全体の長さ（この後フェードアウトする）

	// ---- 体の動き ----
	static inline const float kFloorY = -0.4f;       // 足元の高さ
	static inline const float kEdge = 0.22f;         // 倒れるときの支点（体の中心から前後のふちまで）
	static inline const float kStaggerAngle = 0.25f; // のけぞる角度<ラジアン>
	static inline const float kKneelAngle = 0.3f;    // ひざをついて前かがみになる角度<ラジアン>
	static inline const float kKneelSink = 0.16f;    // ひざをついて低くなる高さ
	static inline const float kFallAngle = 1.45f;    // 倒れ込む角度<ラジアン>
	static inline const float kCameraZoom = 0.55f;   // カメラが寄る割合

	// ---- 杖 ----
	static inline const float kStaffGravity = 0.01f;
	static inline const float kStaffTipAngle = 1.4f;  // 杖が倒れる角度<ラジアン>
	static inline const float kStaffTipSpeed = 0.07f;

	// ---- 色 ----
	static inline const KamataEngine::Vector4 kFlashColor = {2.5f, 2.5f, 2.5f, 1.0f};
	static inline const KamataEngine::Vector4 kRedColor = {2.2f, 0.4f, 0.3f, 1.0f};
	static inline const KamataEngine::Vector4 kEmberColor = {1.9f, 0.85f, 0.45f, 1.0f}; // 残り火の光
	static inline const KamataEngine::Vector4 kAshColor = {0.25f, 0.22f, 0.22f, 1.0f};  // 燃え尽きた灰の色

	// ---- 画面の描画の配置 ----
	static inline const KamataEngine::Vector2 kTextSize = {900.0f, 200.0f};
	static inline const KamataEngine::Vector2 kSubtextSize = {900.0f, 60.0f};
	static inline const KamataEngine::Vector2 kLineSize = {800.0f, 12.0f};
	static inline const float kTextCenterY = 300.0f;
	static inline const float kSubtextCenterY = 425.0f;
	static inline const float kLineOffsetY = 100.0f; // 文字の中心から上下の線までの距離
};
