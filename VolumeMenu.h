#pragma once
#include "KamataEngine.h"
#include "NumberSprite.h"
#include "SoundManager.h"
#include <array>

// 音量設定画面（タイトルの「音量設定」と、ポーズ画面の「音量設定」で開く）
// 全体・BGM・効果音の音量を 0～100%（10% きざみ）で変える。閉じると設定をファイルに保存する
class VolumeMenu {
public:
	~VolumeMenu();
	void Initialize();
	void Open();
	// 更新（「戻る」か ESC で閉じる）
	void Update();
	// Sprite::PreDraw() ～ PostDraw() の間で呼ぶ
	void Draw();

	bool IsOpen() const { return isOpen_; }

private:
	// 項目（音量3つと「戻る」）
	enum Row {
		kRowMaster,
		kRowBgm,
		kRowSe,
		kRowBack,
		kNumRows,
	};
	static inline const int32_t kNumSliders = 3;

	// 項目に対応する音量の種類
	static VolumeType GetVolumeType(int32_t row) { return static_cast<VolumeType>(row); }
	// 音量を変える（変わったら確認の音を鳴らす）
	void ChangeLevel(int32_t row, int32_t level);
	// カーソルが乗っている項目（なければ -1）
	int32_t GetHoveredRow(const KamataEngine::Vector2& mouse) const;
	// スライダーのつまみの位置 → 音量の段階
	int32_t GetLevelFromMouseX(float x) const;
	// 項目の上端の Y 座標
	float GetRowY(int32_t row) const;
	void UpdateSprites();
	void Close();

	// ---- 画面の配置 ----
	static inline const KamataEngine::Vector2 kPanelSize = {680.0f, 400.0f};
	static inline const float kPanelTop = 120.0f;
	static inline const float kRowTop = 220.0f;     // 1つ目の項目の上端
	static inline const float kRowSpacing = 70.0f;  // 項目の間隔
	static inline const float kRowHeight = 44.0f;
	static inline const KamataEngine::Vector2 kLabelSize = {160.0f, 44.0f};
	static inline const float kLabelX = 330.0f;
	static inline const float kTrackX = 520.0f;      // スライダーの左端
	static inline const float kTrackWidth = 300.0f;
	static inline const float kTrackHeight = 10.0f;
	static inline const KamataEngine::Vector2 kKnobSize = {24.0f, 36.0f};
	static inline const KamataEngine::Vector2 kDigitSize = {24.0f, 36.0f};
	static inline const float kNumberRight = 920.0f; // 数字の右端（この右に % を置く）
	static inline const float kBackY = 450.0f;       // 「戻る」の上端
	static inline const KamataEngine::Vector2 kHintSize = {640.0f, 30.0f};

	bool isOpen_ = false;
	int32_t selected_ = kRowMaster; // 選んでいる項目
	int32_t dragging_ = -1;         // ドラッグしているスライダー（していなければ -1）
	KamataEngine::Vector2 lastMousePosition_ = {};

	KamataEngine::Sprite* spriteBackground_ = nullptr; // 画面全体を暗くする
	KamataEngine::Sprite* spritePanel_ = nullptr;      // 枠と見出し
	KamataEngine::Sprite* spriteSelect_ = nullptr;     // 選んでいる項目の下地
	KamataEngine::Sprite* spriteHint_ = nullptr;       // 操作の案内
	KamataEngine::Sprite* spriteBack_ = nullptr;       // 「戻る」
	std::array<KamataEngine::Sprite*, kNumSliders> spriteLabels_ = {};
	std::array<KamataEngine::Sprite*, kNumSliders> spriteTracks_ = {}; // スライダーの溝
	std::array<KamataEngine::Sprite*, kNumSliders> spriteFills_ = {};  // 溝のうち音量ぶん
	std::array<KamataEngine::Sprite*, kNumSliders> spriteKnobs_ = {};  // つまみ
	std::array<KamataEngine::Sprite*, kNumSliders> spritePercents_ = {};
	std::array<NumberSprite, kNumSliders> numbers_;
};
