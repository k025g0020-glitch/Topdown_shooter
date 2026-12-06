#pragma once
#include "CameraController.h"
#include "CaveTiles.h"
#include "ClearScreen.h"
#include "PlayerDeathEffect.h"
#include "Enemy.h"
#include "EnemyCorpse.h"
#include "FireParticles.h"
#include "AttackEffects.h"
#include "EnemyBullet.h"
#include "Fade.h"
#include "HpGauge.h"
#include "SkillHud.h"
#include "KamataEngine.h"
#include "LevelHud.h"
#include "MapChipField.h"
#include "MiniMap.h"
#include "Player.h"
#include "Skydome.h"
#include "UpgradeMenu.h"
#include "PauseMenu.h"
#include "calc.h"
#include <list>
#include <vector>

class GameScene {
public:
	enum class Phase {
		kFadeIn,  // フェードイン
		kPlay,    // ゲームプレイ
		kDeath,   // デス演出
		kClear,   // ボス撃破後のクリア演出
		kFadeOut, // フェードアウト
	};

	void Initialize();
	void Update();
	void Draw();
	~GameScene();
	void CheckAllCollisions();
	void ChangePhase();
	bool IsFinished() const { return finished_; }
	// ポーズ画面で「ゲーム終了」が選ばれたか（main.cpp でループを抜ける）
	bool IsExitRequested() const { return exitRequested_; }

private:
	void UpdatePlayPhase();
	void UpdateDeathPhase();
	// マウスカーソルの種類を決める（戦闘中は照準、メニューでは矢印）
	void UpdateCursorMode();
	// ステージ（壁ブロック・床・扉）の更新
	void UpdateStage();
	// 画面に映る範囲のマスだけ、タイル（壁・床）を並べ直す
	void UpdateVisibleTiles();
	// 画面に映る範囲か（x, z: ワールド座標）。描画を省くのに使う
	bool IsInView(float x, float z, float margin) const;
	// カメラが見ている地面の点（画面の中心）
	KamataEngine::Vector3 GetViewCenter() const;
	// CSVの配置マーカーから自キャラ・敵・ボスを配置する
	void SpawnFromMap();
	// 撃破エフェクトの更新（終わったものは削除）
	void UpdateEnemyDeathEffects();
	// 敵の生成（種類と位置を指定）
	// groupId: 所属する集団の番号（-1 なら単独）
	Enemy* SpawnEnemy(Enemy::Type type, uint32_t xIndex, uint32_t yIndex, int32_t groupId = -1);
	// 敵の生成（ワールド座標で位置を指定）
	Enemy* SpawnEnemyAt(Enemy::Type type, const KamataEngine::Vector3& position, int32_t groupId = -1);
	// ボスが呼び出した手下を実際に生成する（敵の更新ループの外で行う）
	void FlushPendingSpawns();
	// 倒された敵を削除し、撃破エフェクトを出す
	void RemoveDeadEnemies();

	// ---- ボス部屋 ----
	// 自キャラがボス部屋に入ったか調べ、入ったらボス戦を始める
	void CheckEnterBossRoom();
	// ボス戦開始：扉を閉じてボスを起こす
	void StartBossBattle();
	// 閉じた扉（せり上がる壁）の更新
	void UpdateDoors();
	// 敵を集団で生成（中心のマスから近い順に、壁以外のマスへ count 体配置）
	void SpawnGroup(Enemy::Type type, uint32_t xIndex, uint32_t yIndex, uint32_t count);
	// 敵の弾の更新（消えたものは削除）
	void UpdateEnemyBullets();

	// ---- レベルアップとスキル強化 ----
	// 経験値を加える（たまったらレベルアップ）
	void AddExperience(int32_t amount);
	// 次のレベルまでに必要な経験値
	int32_t GetRequiredExperience() const;
	// レベルアップが残っていれば、強化選択画面を開く
	void TryOpenUpgradeMenu();

	int32_t level_ = 1;
	int32_t experience_ = 0;      // 今のレベルになってからためた経験値
	int32_t pendingLevelUps_ = 0; // まだ強化を選んでいないレベルアップの回数
	static inline const int32_t kBaseRequiredExperience = 10;  // Lv1 → 2 に必要な経験値
	static inline const int32_t kRequiredExperienceStep = 5;   // レベルが1上がるごとに増える量
	static inline const int32_t kLevelUpHeal = 10;             // レベルアップ時のHP回復量
	UpgradeMenu* upgradeMenu_ = nullptr;
	// ポーズ画面（ESC で開く。開いている間はゲームを止める。音量設定・ゲーム終了もここから）
	PauseMenu* pauseMenu_ = nullptr;
	LevelHud* levelHud_ = nullptr;

	static inline const float kFadeDuration = 1.0f;

	// 1集団あたりの敵の数
	static inline const uint32_t kGroupSize = 5;       // 近接型・遠距離型
	static inline const uint32_t kSwarmGroupSize = 15; // 群れ型
	// 次に作る集団の番号
	int32_t nextGroupId_ = 0;

	// ボス
	Enemy* boss_ = nullptr;          // 倒されたら nullptr
	bool isBossBattleStarted_ = false;
	bool isBossDefeated_ = false;
	HpGauge* bossHpGauge_ = nullptr;
	// ボス部屋の床で、扉の行より2マス以上奥に入ったらボス戦開始
	static inline const uint32_t kBossRoomEnterDepth = 2;
	uint32_t doorRow_ = 0;

	// ボスが呼び出した手下（あとでまとめて生成する）
	struct PendingSpawn {
		Enemy::Type type;
		KamataEngine::Vector3 position;
	};
	std::vector<PendingSpawn> pendingSpawns_;

	// 扉
	std::vector<MapChipField::IndexSet> doorCells_;           // 扉のマス
	std::vector<bool> isDoorCell_;                            // 扉のマスか [行 * 列数 + 列]
	std::vector<KamataEngine::WorldTransform*> doorBlocks_;   // 閉じた扉の壁
	int32_t doorRiseTimer_ = 0;
	static inline const int32_t kDoorRiseTime = 30;           // 壁がせり上がる時間<フレーム>
	static inline const float kDoorStartOffsetY = -1.7f;      // せり上がる前の高さ（岩のてっぺんまで床の下に隠れる）

	// クリア演出
	int32_t clearTimer_ = 0;
	static inline const int32_t kClearWaitTime = 120;         // ボス撃破からクリア画面を出すまで<フレーム>
	ClearScreen* clearScreen_ = nullptr;

	// 成績（クリア画面に表示）
	int32_t playTimeFrames_ = 0; // プレイ時間<フレーム>（強化選択中は数えない）
	int32_t defeatCount_ = 0;    // 倒した敵の数（ボス・呼び出された手下も含む）


	Phase phase_ = Phase::kFadeIn;

	bool finished_ = false;
	bool exitRequested_ = false;
	bool exitAfterFade_ = false; // フェードアウト後にゲームを終了する

	// ステージのタイル（壁・床）
	// マップ全体ぶん作ると重いので、画面に映る範囲のぶんだけ用意して毎フレーム並べ直す
	std::vector<KamataEngine::WorldTransform*> tilePool_;
	std::vector<KamataEngine::Model*> tileModels_; // 各タイルに使うモデル（壁の岩 or 床の地面）
	std::vector<KamataEngine::ObjectColor*> tileColors_; // 各タイルの明るさ（自キャラから離れるほど暗い）
	KamataEngine::ObjectColor doorColor_;                // 閉じた扉の明るさ
	uint32_t tileCount_ = 0;                        // 今フレーム使うタイルの数
	static inline const uint32_t kTilePoolSize = 2200;
	// タイルを並べる範囲（画面の中心からの距離<マス>）。奥ほど横に広く映るので台形にする
	// 実際に画面に映る範囲（手前 約7マス・横幅の半分 約11.5、奥 約13マス・横幅の半分 約21）より
	// 3マスほど広くとり、カメラの動きや壁の高さがあっても端が欠けないようにしている
	static inline const float kViewNear = 10.0f;          // 手前
	static inline const float kViewFar = 17.0f;           // 奥
	static inline const float kViewHalfWidthNear = 15.0f; // 手前の端での横幅の半分
	static inline const float kViewHalfWidthFar = 25.0f;  // 奥の端での横幅の半分
	// ミニマップ・全体マップ
	MiniMap* miniMap_ = nullptr;

	uint32_t textureHandle_ = 0;

	KamataEngine::Model* model_ = nullptr;            // 自キャラの体
	KamataEngine::Model* modelWizardStaff_ = nullptr; // 自キャラの右腕と杖
	KamataEngine::Model* modelWizardArm_ = nullptr;   // 自キャラの左腕
	CaveTiles* caveTiles_ = nullptr; // 洞窟の壁・床のモデル
	// 攻撃演出・敵の火の粉を同時に出せる数（細かい火の粉をたくさん出すので多めにする）
	static inline const uint32_t kEffectParticleCount = 2048;
	Player::SkillModels skillModels_; // 自キャラのスキルのモデル（炎の舌・火炎球・火炎放射の炎）
	KamataEngine::Model* modelSkydome_ = nullptr;
	KamataEngine::Model* modelEnemyChaser_ = nullptr;  // 近接型：骸骨の戦士
	KamataEngine::Model* modelEnemyShooter_ = nullptr; // 遠距離型：闇の魔術師
	KamataEngine::Model* modelEnemySwarm_ = nullptr;   // 群れ型：スライム
	KamataEngine::Model* modelEnemyBoss_ = nullptr;    // ボス：炎の魔人
	Enemy::LimbModels skeletonLimbs_; // 骸骨の戦士の手足
	Enemy::LimbModels bossLimbs_;     // 炎の魔人の手足
	Enemy::MageModels mageParts_;     // 闇の魔術師の裾・腕・玉
	Enemy::BossFx bossFx_;            // ボスの攻撃演出（火の粉・画面の揺れ）
	FireParticles* enemyFx_ = nullptr; // 敵の攻撃演出の火の粉
	AttackEffects* attackEffects_ = nullptr; // 自キャラの攻撃演出（閃光・衝撃波・火花）
	KamataEngine::Model* modelEnemyBullet_ = nullptr;  // 敵の弾：闇の魔法弾
	KamataEngine::Model* modelDeathParticle_ = nullptr;
	KamataEngine::Model* modelDust_ = nullptr;      // ボスが倒れるときの土煙
	KamataEngine::Model* modelBoneShard_ = nullptr; // 骸骨の戦士が崩れるときの骨のかけら
	KamataEngine::Model* modelBullet_ = nullptr;      // 自分の弾：火の魔法弾

	KamataEngine::Camera camera_;

	CameraController* cameraController_ = nullptr;
	Skydome* skydome_ = nullptr;
	MapChipField* mapChipField_ = nullptr;
	Player* player_ = nullptr;
	std::list<Enemy*> enemies_;
	// 自キャラがやられる演出
	PlayerDeathEffect* playerDeath_ = nullptr;
	// 敵の弾
	std::list<EnemyBullet*> enemyBullets_;
	// 敵が倒れる演出
	std::list<EnemyCorpse*> enemyCorpses_;
	// ボスが倒れる演出（終わるまでクリア画面を出さない）
	EnemyCorpse* bossCorpse_ = nullptr;
	Fade* fade_ = nullptr;
	// 自キャラのHPバー
	HpGauge* playerHpGauge_ = nullptr;
	// 自キャラのMPバー
	HpGauge* playerMpGauge_ = nullptr;
	// スキルアイコン
	SkillHud* skillHud_ = nullptr;
	// 火炎球・炎のパーティクル用モデル
	KamataEngine::Model* modelFire_ = nullptr;

	bool isDebugCameraActive_ = false;
	KamataEngine::DebugCamera* debugCamera_ = nullptr;
};
