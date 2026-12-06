#pragma once
#include "CaveTiles.h"
#include "Fade.h"
#include "KamataEngine.h"
#include "VolumeMenu.h"
#include <array>
#include <vector>

class MapChipField;
class FireParticles;
class Skydome;

// タイトル画面
// 背景：スタート地点の洞窟と自キャラを、カメラがゆっくり回りながら映す（足元に炎の魔法陣）
// 手前：タイトルロゴとメニュー（ゲームスタート / 操作説明 / ゲーム終了）
class TitleScene {
public:
	enum class Phase {
		kFadeIn,  // フェードイン
		kMain,    // メイン部
		kFadeOut, // フェードアウト
	};

	~TitleScene();

	void Initialize();
	void Update();
	void Draw();

	// 終了フラグ（ゲームを始める）
	bool IsFinished() const { return finished_; }
	// 「ゲーム終了」が選ばれたか（main.cpp でループを抜ける）
	bool IsExitRequested() const { return exitRequested_; }

private:
	// メニューの項目
	enum MenuItem {
		kMenuStart,    // ゲームスタート
		kMenuControls, // 操作説明
		kMenuVolume,   // 音量設定
		kMenuExit,     // ゲーム終了
		kNumMenuItems
	};

	// メニューの操作（選択・決定）
	void UpdateMenu();
	// 操作説明を開いているときの操作（閉じるだけ）
	void UpdateControls();
	// 項目を決定したとき
	void Decide(MenuItem item);
	// 背景（カメラ・自キャラ・炎）の更新
	void UpdateBackground();
	// スプライトの位置・色の更新
	void UpdateSprites();
	// マウスカーソルが乗っているメニュー項目（なければ -1）
	int32_t GetHoveredMenuItem() const;
	// 背景のステージ（スタート地点の周りの床・壁）を並べる
	void CreateStageTiles();

	// フェード時間（秒）
	static inline const float kFadeDuration = 1.0f;

	// ---- 背景 ----
	static inline const float kTileRadius = 20.0f;        // 床・壁を並べる範囲（スタート地点からの距離<マス>）
	static inline const float kCameraDistance = 8.0f;     // カメラと自キャラの水平距離
	static inline const float kCameraHeight = 7.0f;       // カメラの高さ
	static inline const float kCameraRotateSpeed = 0.002f; // カメラが回る速さ<ラジアン/フレーム>
	static inline const float kMagicCircleRadius = 2.2f;  // 足元の炎の魔法陣の半径
	static inline const float kEmberArea = 10.0f;         // 舞い上がる火の粉が出る範囲

	// ---- 画面の配置 ----
	static inline const KamataEngine::Vector2 kLogoSize = {960.0f, 180.0f};
	static inline const float kLogoY = 120.0f;
	static inline const KamataEngine::Vector2 kMenuSize = {360.0f, 56.0f};
	static inline const float kMenuY = 420.0f;      // 1つ目の項目の上端
	static inline const float kMenuSpacing = 58.0f; // 項目の間隔
	static inline const KamataEngine::Vector2 kHintSize = {700.0f, 32.0f};
	static inline const float kHintY = 668.0f;
	static inline const KamataEngine::Vector2 kControlsSize = {760.0f, 580.0f};

	// ---- 演出のタイミング<フレーム> ----
	static inline const int32_t kLogoFadeTime = 60; // ロゴが現れるまで
	static inline const int32_t kMenuAppearTime = 40; // メニューが出始める
	static inline const int32_t kMenuFadeTime = 30;

	Phase phase_ = Phase::kFadeIn;
	bool finished_ = false;
	bool exitRequested_ = false;
	bool exitAfterFade_ = false; // フェードアウト後にゲームを終了する

	int32_t timer_ = 0;
	int32_t selected_ = kMenuStart;
	bool isControlsOpen_ = false;
	// 音量設定画面
	VolumeMenu* volumeMenu_ = nullptr;
	KamataEngine::Vector2 lastMousePosition_ = {};

	Fade* fade_ = nullptr;

	// 背景
	KamataEngine::Camera camera_;
	float cameraAngle_ = 0.0f;
	MapChipField* mapChipField_ = nullptr;
	KamataEngine::Model* modelPlayer_ = nullptr;
	KamataEngine::Model* modelStaff_ = nullptr; // 杖
	KamataEngine::Model* modelArm_ = nullptr;   // 腕（左右で共通）
	CaveTiles* caveTiles_ = nullptr; // 洞窟の壁・床のモデル（GameScene と同じ）
	KamataEngine::Model* modelSkydome_ = nullptr;
	KamataEngine::Model* modelFire_ = nullptr;
	Skydome* skydome_ = nullptr;
	FireParticles* fireParticles_ = nullptr;
	KamataEngine::WorldTransform playerWorldTransform_;
	KamataEngine::WorldTransform staffWorldTransform_;
	KamataEngine::WorldTransform rightArmWorldTransform_;
	KamataEngine::WorldTransform leftArmWorldTransform_;
	KamataEngine::Vector3 playerPosition_ = {};
	std::vector<KamataEngine::WorldTransform*> tiles_;
	std::vector<KamataEngine::Model*> tileModels_;
	std::vector<KamataEngine::ObjectColor*> tileColors_; // タイルの明るさ（自キャラから離れるほど暗い）

	// 画面の表示
	KamataEngine::Sprite* spriteLogo_ = nullptr;
	std::array<KamataEngine::Sprite*, kNumMenuItems> spriteMenuItems_ = {};
	KamataEngine::Sprite* spriteMenuBar_ = nullptr; // 選択中の項目の下地
	KamataEngine::Sprite* spriteCursor_ = nullptr;  // 選択中の項目の左の ▶
	KamataEngine::Sprite* spriteHint_ = nullptr;
	KamataEngine::Sprite* spriteControlsBack_ = nullptr; // 操作説明の後ろを暗くする
	KamataEngine::Sprite* spriteControls_ = nullptr;
};
