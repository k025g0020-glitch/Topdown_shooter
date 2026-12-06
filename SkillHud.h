#pragma once
#include "KamataEngine.h"
#include "NumberSprite.h"
#include <array>

class Player;

// スキルアイコン（画面下中央）
// どのスキルか一目でわかるよう、スキルの絵・キー（Q/E/R）・スキル名を並べ、枠をスキルの色にする
//   クールダウン中：上から暗く覆い、残り秒数を大きく出す。使えるようになった瞬間に枠が光る
//   MP不足      ：絵を暗くし、枠を青くする
//   火炎放射中  ：枠と絵を明るく光らせる
class SkillHud {
public:
	~SkillHud();
	void Initialize();
	void Update(const Player& player);
	void Draw();

private:
	static inline const uint32_t kNumIcons = 3;
	static inline const float kIconSize = 80.0f;     // 絵の大きさ
	static inline const float kIconSpacing = 40.0f;  // アイコンどうしの間（スキル名が入る幅）
	static inline const float kBorder = 4.0f;        // 枠の太さ
	static inline const float kKeySize = 30.0f;      // キーの札の大きさ（左上の角に重ねる）
	static inline const KamataEngine::Vector2 kNameSize = {120.0f, 25.0f}; // スキル名
	static inline const float kNameGap = 6.0f;       // 絵とスキル名の間
	static inline const float kBottomMargin = 10.0f; // スキル名と画面下の間
	static inline const KamataEngine::Vector2 kDigitSize = {30.0f, 40.0f}; // 残り秒数の数字1つ分
	static inline const int32_t kReadyFlashTime = 18; // 使えるようになったときに枠が光る時間<フレーム>

	struct Icon {
		KamataEngine::Sprite* frame = nullptr;    // 枠（スキルの色）
		KamataEngine::Sprite* picture = nullptr;  // スキルの絵
		KamataEngine::Sprite* cooldown = nullptr; // クールダウンの覆い
		KamataEngine::Sprite* key = nullptr;      // キーの札
		KamataEngine::Sprite* name = nullptr;     // スキル名
		NumberSprite* seconds = nullptr;          // クールダウンの残り秒数
		KamataEngine::Vector2 position = {};      // 絵の左上
		KamataEngine::Vector4 color = {};         // スキルの色
		bool showSeconds = false;
		bool wasCoolingDown = false;
		int32_t readyFlashTimer = 0;
	};
	std::array<Icon, kNumIcons> icons_;
};
