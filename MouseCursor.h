#pragma once
#include "KamataEngine.h"

// ゲーム内のマウスカーソル
// Windows のカーソルを画面の中だけ消し、かわりに画像のカーソルを描く（タイトルバーの上では普通のカーソル）
//   矢印  ：タイトル・メニュー
//   照準  ：戦闘中（狙う方向を示す）。敵の上では赤い照準になる
class MouseCursor {
public:
	enum class Mode {
		kPointer,   // 矢印
		kAim,       // 照準
		kAimTarget, // 敵の上の照準（赤）
	};

	static MouseCursor* GetInstance();

	// 画像の読み込みと、Windows のカーソルを消す準備（エンジンの初期化の後に1回だけ呼ぶ）
	void Initialize();
	// 位置と動きの更新（毎フレーム、シーンの更新の後に呼ぶ）
	void Update();
	// 一番手前に描く（シーンの描画の後に呼ぶ）
	void Draw();

	// カーソルの種類（各シーンが毎フレーム決める）
	void SetMode(Mode mode) { mode_ = mode; }

private:
	MouseCursor() = default;
	~MouseCursor();
	MouseCursor(const MouseCursor&) = delete;
	MouseCursor& operator=(const MouseCursor&) = delete;

	// マウスがこのウィンドウの画面の中にあるか（ほかのウィンドウが手前のときは false）
	bool IsInsideWindow() const;
	// Windows のカーソルを出す／消す（変わったときだけ切り替える）
	void SetSystemCursorVisible(bool visible);

	static inline const KamataEngine::Vector2 kPointerSize = {48.0f, 48.0f};
	static inline const KamataEngine::Vector2 kPointerHotspot = {3.0f, 3.0f}; // 矢印の先端（画像の左上から）
	static inline const KamataEngine::Vector2 kAimSize = {64.0f, 64.0f};
	static inline const float kAimSpinSpeed = 0.01f;        // 照準がゆっくり回る速さ<ラジアン/フレーム>
	static inline const float kAimTargetSpinSpeed = 0.04f;  // 敵の上では速く回る
	static inline const float kClickShrink = 0.75f;         // クリックした瞬間に縮む大きさ
	static inline const float kScaleReturnRate = 0.2f;      // 元の大きさへ戻る速さ

	KamataEngine::Sprite* spritePointer_ = nullptr;
	KamataEngine::Sprite* spriteAim_ = nullptr;
	KamataEngine::Sprite* spriteAimTarget_ = nullptr;

	bool isInitialized_ = false;
	bool isVisible_ = false;
	bool isSystemCursorHidden_ = false; // Windows のカーソルを消しているか
	Mode mode_ = Mode::kPointer;
	KamataEngine::Vector2 position_ = {};
	float rotation_ = 0.0f;
	float scale_ = 1.0f;
};
