#pragma once
#include "KamataEngine.h"
#include "VolumeMenu.h"
#include <array>

// ポーズ画面（ゲーム中に ESC で開く。開いている間はゲームを止める）
// 「ゲームに戻る」「音量設定」「ゲーム終了」から選ぶ
class PauseMenu {
public:
	// 選ばれた結果
	enum class Result {
		kNone,   // まだ開いている
		kResume, // ゲームに戻る
		kExit,   // ゲーム終了
	};

	~PauseMenu();
	void Initialize();
	void Open();
	// 更新。閉じたとき・ゲーム終了が選ばれたときに結果を返す
	Result Update();
	// 描画（Sprite::PreDraw() ～ PostDraw() はこの中で行う）
	void Draw();

	bool IsOpen() const { return isOpen_; }

private:
	enum MenuItem {
		kMenuResume, // ゲームに戻る
		kMenuVolume, // 音量設定
		kMenuExit,   // ゲーム終了
		kNumMenuItems,
	};

	// カーソルが乗っている項目（なければ -1）
	int32_t GetHoveredItem(const KamataEngine::Vector2& mouse) const;
	float GetItemY(int32_t item) const { return kMenuY + kMenuSpacing * static_cast<float>(item); }
	// 項目を決定したときの処理
	Result Decide(int32_t item);
	void UpdateSprites();

	// ---- 画面の配置 ----
	static inline const KamataEngine::Vector2 kPanelSize = {520.0f, 380.0f};
	static inline const float kPanelTop = 150.0f;
	static inline const KamataEngine::Vector2 kMenuSize = {360.0f, 56.0f};
	static inline const float kMenuY = 260.0f;      // 1つ目の項目の上端
	static inline const float kMenuSpacing = 70.0f; // 項目の間隔
	static inline const KamataEngine::Vector2 kHintSize = {640.0f, 30.0f};
	static inline const float kCursorSize = 32.0f;

	bool isOpen_ = false;
	int32_t selected_ = kMenuResume;
	int32_t timer_ = 0; // 開いてからのフレーム数（カーソルを揺らす）
	KamataEngine::Vector2 lastMousePosition_ = {};

	// 音量設定画面（ポーズ画面の上に開く）
	VolumeMenu* volumeMenu_ = nullptr;

	KamataEngine::Sprite* spriteBackground_ = nullptr; // 画面全体を暗くする
	KamataEngine::Sprite* spritePanel_ = nullptr;      // 枠と見出し「ポーズ」
	KamataEngine::Sprite* spriteMenuBar_ = nullptr;    // 選んでいる項目の下地
	KamataEngine::Sprite* spriteCursor_ = nullptr;     // 選んでいる項目の左の ▶
	KamataEngine::Sprite* spriteHint_ = nullptr;       // 操作の案内
	std::array<KamataEngine::Sprite*, kNumMenuItems> spriteMenuItems_ = {};
};
