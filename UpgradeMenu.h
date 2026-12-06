#pragma once
#include "KamataEngine.h"
#include "SkillUpgrade.h"
#include <array>
#include <vector>

class Player;

// レベルアップ時の強化選択画面
// 開いている間はゲームを止め、候補のカードから1つをクリック（または 1/2/3 キー）で選ぶ
class UpgradeMenu {
public:
	~UpgradeMenu();
	void Initialize();
	// 候補（最大3つ）を並べて開く。player は今の強化段階の表示に使う
	void Open(const std::vector<UpgradeId>& choices, const Player& player);
	// 更新。選ばれたら閉じて、その強化を返す（まだ選ばれていなければ kNumUpgrades）
	UpgradeId Update();
	void Draw();

	bool IsOpen() const { return isOpen_; }

private:
	static inline const uint32_t kMaxChoices = 3;
	static inline const uint32_t kMaxPips = 3; // 強化段階の表示（最大段階ぶんの小さな四角）

	static inline const float kCardWidth = 280.0f;
	static inline const float kCardHeight = 340.0f;
	static inline const float kCardSpacing = 40.0f;
	static inline const float kCardY = 220.0f;
	static inline const float kFrameBorder = 4.0f;
	static inline const float kHeaderY = 90.0f;
	static inline const float kKeySize = 40.0f;
	static inline const float kPipWidth = 28.0f;
	static inline const float kPipHeight = 10.0f;
	static inline const float kPipSpacing = 10.0f;
	static inline const float kPipOffsetY = 300.0f; // カード上端から段階表示までの距離

	// 開いた直後は入力を受け付けない<フレーム>（攻撃のクリックで誤って選ばないように）
	static inline const int32_t kInputDelay = 20;
	// フェードインにかける時間<フレーム>
	static inline const int32_t kFadeInTime = 10;

	// 位置と見た目を更新する
	void UpdateLayout();

	bool isOpen_ = false;
	int32_t timer_ = 0;
	int32_t hovered_ = -1; // カーソルが乗っているカード（-1 = なし）

	std::vector<UpgradeId> choices_;
	std::array<int32_t, kMaxChoices> currentLevels_ = {};
	std::array<KamataEngine::Vector2, kMaxChoices> cardPositions_ = {};

	KamataEngine::Sprite* spriteBackground_ = nullptr; // 画面を暗くする
	KamataEngine::Sprite* spriteHeader_ = nullptr;     // 「LEVEL UP!」
	std::array<KamataEngine::Sprite*, kNumUpgrades> spriteCards_ = {}; // 強化ごとのカード
	std::array<KamataEngine::Sprite*, kMaxChoices> spriteFrames_ = {}; // カードの枠（選択中は光る）
	std::array<KamataEngine::Sprite*, kMaxChoices> spriteKeys_ = {};   // 「1」「2」「3」
	std::array<std::array<KamataEngine::Sprite*, kMaxPips>, kMaxChoices> spritePips_ = {};
};
