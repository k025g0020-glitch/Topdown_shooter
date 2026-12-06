#pragma once
#include "KamataEngine.h"
#include <array>
#include <cstdint>

// 敵に与えたダメージの数字を、当たった場所から浮かび上がらせる
//   小さいダメージ（火炎放射・炎の円）：小さめの薄いオレンジ
//   ふつうのダメージ（通常攻撃）　　　：白
//   大きいダメージ（火炎球の爆発など）：大きめの黄色
// 同じ敵に続けて小さなダメージが入ったときは、1つの数字にまとめて足していく
class DamageNumbers {
public:
	~DamageNumbers();
	void Initialize(KamataEngine::Camera* camera);
	// key: ダメージを受けたもの（敵のアドレス。数字をまとめるのに使う）, position: 出す位置（ワールド座標）
	void Add(const void* key, const KamataEngine::Vector3& position, int32_t damage);
	void Update();
	// 画面に描く（Sprite::PreDraw ～ PostDraw も中で行う）
	void Draw();

private:
	struct Popup {
		bool active = false;
		const void* key = nullptr;
		KamataEngine::Vector3 position = {};
		float offsetX = 0.0f; // 重ならないよう左右に少しずらす<ピクセル>
		int32_t value = 0;
		int32_t timer = 0;
		int32_t popTimer = 0; // 数字が増えたときに一瞬大きくする
	};

	// ダメージの大きさごとの見た目
	void GetStyle(int32_t value, KamataEngine::Vector4& color, float& scale) const;
	// ワールド座標 → 画面の座標。カメラの後ろなら false
	bool WorldToScreen(const KamataEngine::Vector3& world, KamataEngine::Vector2& screen) const;

	KamataEngine::Camera* camera_ = nullptr;

	static inline const size_t kMaxPopups = 48;
	std::array<Popup, kMaxPopups> popups_;
	size_t nextIndex_ = 0;

	// 数字の絵：同じ数字を同じフレームに何か所も描けるよう、数字ごとに何枚か用意して使い回す
	static inline const size_t kSpritesPerDigit = 40;
	std::array<std::array<KamataEngine::Sprite*, kSpritesPerDigit>, 10> digitSprites_ = {};
	std::array<size_t, 10> usedSprites_ = {};

	static inline const int32_t kLifeTime = 45;      // 表示する時間<フレーム>
	static inline const int32_t kFadeTime = 15;      // 消えていく時間<フレーム>
	static inline const int32_t kMergeTime = 20;     // この時間内に同じ敵へのダメージが来たらまとめる<フレーム>
	static inline const int32_t kPopTime = 6;        // 出た瞬間・増えた瞬間に大きくなる時間<フレーム>
	static inline const float kRiseHeight = 0.9f;    // 浮かび上がる高さ（ワールド座標）
	static inline const KamataEngine::Vector2 kDigitSize = {28.0f, 39.0f}; // 数字1文字の大きさ<ピクセル>
	static inline const float kDigitSpacing = 0.78f; // 数字の間隔（数字の幅に対する割合）
	static inline const int32_t kSmallDamage = 5;    // これより小さいと「小さいダメージ」
	static inline const int32_t kBigDamage = 30;     // これ以上で「大きいダメージ」
};
