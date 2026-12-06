#pragma once
#include "KamataEngine.h"
#include "NumberSprite.h"
#include <array>

// クリア画面（ボス撃破後にゲーム画面の上に重ねて表示）
// 「STAGE CLEAR」と成績（クリアタイム・到達レベル・倒した敵の数）を順に表示し、
// クリックか SPACE でタイトルへ戻る
class ClearScreen {
public:
	~ClearScreen();
	void Initialize();
	// 成績を渡して表示を始める
	// playFrames: プレイ時間<フレーム>（60フレーム = 1秒）
	void Open(int32_t playFrames, int32_t level, int32_t defeatCount);
	void Update();
	void Draw();

	bool IsOpen() const { return isOpen_; }
	// タイトルへ戻る操作をしたか
	bool IsConfirmed() const { return isConfirmed_; }

private:
	// 成績の行
	enum Row {
		kRowTime,  // クリアタイム
		kRowLevel, // 到達レベル
		kRowKills, // 倒した敵
		kNumRows
	};

	// 演出のタイミング<フレーム>（開いてからの経過時間）
	static inline const int32_t kBackgroundFadeTime = 30; // 画面が暗くなりきるまで
	static inline const int32_t kTitleStart = 15;          // 「STAGE CLEAR」が出始める
	static inline const int32_t kTitleTime = 25;           // 「STAGE CLEAR」が降りてくる時間
	static inline const int32_t kRowStart = 60;            // 1行目の成績が出る
	static inline const int32_t kRowInterval = 20;         // 成績の行どうしの間隔
	static inline const int32_t kRowFadeTime = 12;         // 1行がフェードインする時間
	static inline const int32_t kPromptStart = 140;        // 「クリックでタイトルへ」が出て、操作を受け付ける

	// 配置
	static inline const float kTitleY = 90.0f;
	static inline const float kTitleDropY = -40.0f; // 降りてくる前の位置（kTitleY からのずれ）
	static inline const float kSubtitleY = 225.0f;
	static inline const KamataEngine::Vector2 kPanelPosition = {330.0f, 280.0f};
	static inline const KamataEngine::Vector2 kPanelSize = {620.0f, 250.0f};
	static inline const float kRowY = 305.0f;      // 1行目の上端
	static inline const float kRowSpacing = 72.0f; // 行の間隔
	static inline const float kLabelX = 380.0f;    // 項目名の左端
	static inline const float kValueRight = 900.0f; // 数字の右端
	static inline const float kPromptY = 600.0f;
	static inline const KamataEngine::Vector2 kDigitSize = {36.0f, 52.0f};
	static inline const KamataEngine::Vector2 kColonSize = {20.0f, 52.0f};
	static inline const KamataEngine::Vector2 kUnitSize = {40.0f, 52.0f};

	// 成績の行の上端のY座標
	float RowY(uint32_t row) const;
	// 経過時間 → 0～1 の割合
	float Progress(int32_t start, int32_t duration) const;

	bool isOpen_ = false;
	bool isConfirmed_ = false;
	int32_t timer_ = 0;

	KamataEngine::Sprite* spriteBackground_ = nullptr;
	KamataEngine::Sprite* spriteTitle_ = nullptr;
	KamataEngine::Sprite* spriteSubtitle_ = nullptr;
	KamataEngine::Sprite* spritePanel_ = nullptr;
	KamataEngine::Sprite* spritePrompt_ = nullptr;
	std::array<KamataEngine::Sprite*, kNumRows> spriteLabels_ = {};
	KamataEngine::Sprite* spriteColon_ = nullptr; // クリアタイムの「:」
	KamataEngine::Sprite* spriteUnit_ = nullptr;  // 倒した敵の「体」

	NumberSprite minutes_; // クリアタイムの分
	NumberSprite seconds_; // クリアタイムの秒（2桁）
	NumberSprite level_;
	NumberSprite kills_;
};
