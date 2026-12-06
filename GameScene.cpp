#include "GameScene.h"
#include "MouseCursor.h"
#include "SoundManager.h"
#include <algorithm>
#include <random>

using namespace KamataEngine;

void GameScene::Initialize() {
	// 自キャラ：黒いローブの魔法使い（体・杖を持つ右腕・左腕は別のモデル）
	model_ = Model::CreateFromOBJ("wizard", false);
	modelWizardStaff_ = Model::CreateFromOBJ("wizardStaff", false);
	modelWizardArm_ = Model::CreateFromOBJ("wizardArm", false);
	// 敵のモデル（種類ごと）
	modelEnemyChaser_ = Model::CreateFromOBJ("enemySkeleton", false); // 近接型：骸骨の戦士
	modelEnemyShooter_ = Model::CreateFromOBJ("enemyMage", false);    // 遠距離型：闇の魔術師
	modelEnemySwarm_ = Model::CreateFromOBJ("enemySlime", false);     // 群れ型：スライム
	modelEnemyBoss_ = Model::CreateFromOBJ("enemyBoss", false);       // ボス：炎の魔人
	// 二足歩行の敵の手足（歩くときに動かすので胴体とは別のモデル）
	skeletonLimbs_.thigh = Model::CreateFromOBJ("enemySkeletonThigh", false);
	skeletonLimbs_.shin = Model::CreateFromOBJ("enemySkeletonShin", false);
	skeletonLimbs_.arm = Model::CreateFromOBJ("enemySkeletonArm", false);
	bossLimbs_.thigh = Model::CreateFromOBJ("enemyBossThigh", false);
	bossLimbs_.shin = Model::CreateFromOBJ("enemyBossShin", false);
	bossLimbs_.arm = Model::CreateFromOBJ("enemyBossArm", false);
	// 闇の魔術師の部品（ローブの裾・両腕・魔法の玉）
	mageParts_.hem = Model::CreateFromOBJ("enemyMageHem", false);
	mageParts_.arms = Model::CreateFromOBJ("enemyMageArms", false);
	mageParts_.orb = Model::CreateFromOBJ("enemyMageOrb", false);
	modelEnemyBullet_ = Model::CreateFromOBJ("enemyBullet", false);   // 敵の弾：闇の魔法弾
	// 洞窟の壁（岩）・床（地面）
	caveTiles_ = new CaveTiles();
	caveTiles_->Initialize();
	modelSkydome_ = Model::CreateFromOBJ("skydome", true);
	modelDeathParticle_ = Model::CreateFromOBJ("deathParticle", true);
	// 敵が倒れるときのパーティクル（ボスの土煙・骸骨の骨のかけら）
	modelDust_ = Model::CreateFromOBJ("dustPuff", false);
	modelBoneShard_ = Model::CreateFromOBJ("boneShard", false);
	// 自分の弾のモデル：火の魔法弾
	modelBullet_ = Model::CreateFromOBJ("playerBullet", false);
	// 敵の火の粉・閃光などのパーティクル用モデル（deathParticle を色付けして使う）
	modelFire_ = Model::CreateFromOBJ("deathParticle", true);
	// 自キャラのスキルのモデル
	skillModels_.flame = Model::CreateFromOBJ("skillFlame", false);
	skillModels_.fireball = Model::CreateFromOBJ("skillFireball", false);
	skillModels_.flameJet = Model::CreateFromOBJ("skillFlameJet", false);

	// カメラの初期化は CameraController::Initialize で行う
	debugCamera_ = new DebugCamera(1280, 720);

	skydome_ = new Skydome();
	skydome_->Initialize(modelSkydome_);

	mapChipField_ = new MapChipField;
	mapChipField_->LoadMapChipCsv("Resources/blocks.csv");

	// 敵の攻撃演出の火の粉と画面の揺れ（ボスに渡す。敵を出す前に用意する）
	enemyFx_ = new FireParticles();
	enemyFx_->Initialize(modelFire_, &camera_, mapChipField_, kEffectParticleCount);
	bossFx_.particles = enemyFx_;
	// 自キャラの攻撃演出（閃光は炎の玉のモデル）
	attackEffects_ = new AttackEffects();
	attackEffects_->Initialize(modelFire_, &camera_, enemyFx_, [this](float power, int32_t frames) {
		if (cameraController_) {
			cameraController_->Shake(power, frames);
		}
	});
	bossFx_.shake = [this](float power, int32_t frames) {
		if (cameraController_) {
			cameraController_->Shake(power, frames);
		}
	};

	// 自キャラ（位置は SpawnFromMap で CSV のスタート地点に置く）
	player_ = new Player();
	player_->Initialize(model_, &camera_, mapChipField_, {});
	player_->SetMapChipField(mapChipField_);
	player_->SetBulletModel(modelBullet_);
	player_->SetArmModels(modelWizardStaff_, modelWizardArm_);
	player_->SetAttackEffects(attackEffects_);
	// 敵の上で左クリックして狙えるよう、敵リストを渡す
	player_->SetEnemies(&enemies_);
	// スキルの初期化
	player_->InitializeSkills(skillModels_);

	// CSVの配置マーカーから、スタート地点・敵の集団・ボスを配置
	SpawnFromMap();

	// 扉のマスを記録しておく
	uint32_t numCols = mapChipField_->GetNumBlockHorizontal();
	uint32_t numRows = mapChipField_->GetNumBlockVirtical();
	isDoorCell_.assign(numCols * numRows, false);
	doorRow_ = numRows;
	for (uint32_t y = 0; y < numRows; ++y) {
		for (uint32_t x = 0; x < numCols; ++x) {
			if (mapChipField_->GetMapChipTypeByIndex(x, y) == MapChipType::kDoor) {
				doorCells_.push_back({x, y});
				isDoorCell_[y * numCols + x] = true;
				doorRow_ = std::min(doorRow_, y);
			}
		}
	}

	// 壁の奥行きを調べておく（奥の壁は描かずに真っ暗にする。扉のマスは床として扱う）
	caveTiles_->BuildWallDepth(*mapChipField_, isDoorCell_);
	// マップの外（空）も真っ暗にする
	skydome_->SetColor({0.0f, 0.0f, 0.0f, 1.0f});

	// ステージのタイルを用意（画面に映る範囲ぶんだけ）
	tilePool_.reserve(kTilePoolSize);
	tileColors_.reserve(kTilePoolSize);
	for (uint32_t i = 0; i < kTilePoolSize; ++i) {
		WorldTransform* tile = new WorldTransform();
		tile->Initialize();
		tilePool_.push_back(tile);
		ObjectColor* color = new ObjectColor();
		color->Initialize();
		tileColors_.push_back(color);
	}
	tileModels_.assign(kTilePoolSize, nullptr);
	doorColor_.Initialize();

	// ミニマップ・全体マップ
	miniMap_ = new MiniMap();
	miniMap_->Initialize(mapChipField_);

	playerDeath_ = nullptr;

	cameraController_ = new CameraController();
	cameraController_->Initialize(&camera_);
	cameraController_->SetTarget(player_);
	// カメラの移動可能範囲（X: 左右, Z: 手前～奥）。カメラは自キャラより15手前にいる点に注意
	// マップの大きさから決める
	float mapWidth = static_cast<float>(mapChipField_->GetNumBlockHorizontal());
	float mapDepth = static_cast<float>(mapChipField_->GetNumBlockVirtical());
	Rect area = {0.0f, mapWidth - 1.0f, -16.0f, mapDepth - 15.0f};
	cameraController_->SetMovableArea(area);
	cameraController_->Reset();

	// カメラの初期状態を行列に反映
	cameraController_->Update();

	// 画面に映るステージのタイルを並べる
	UpdateStage();

	// 自キャラのHPバー（画面左上）
	playerHpGauge_ = new HpGauge();
	playerHpGauge_->Initialize({40.0f, 40.0f}, {300.0f, 20.0f});
	playerHpGauge_->Update(static_cast<float>(player_->GetHp()), static_cast<float>(player_->GetMaxHp()));

	// 自キャラのMPバー（HPバーの下、青）
	playerMpGauge_ = new HpGauge();
	playerMpGauge_->Initialize({40.0f, 70.0f}, {300.0f, 14.0f}, {0.15f, 0.35f, 1.0f, 1.0f});
	playerMpGauge_->Update(player_->GetMp(), player_->GetMaxMp());

	// ボスのHPバー（画面上中央。ボス戦中だけ表示）
	bossHpGauge_ = new HpGauge();
	bossHpGauge_->Initialize({340.0f, 30.0f}, {600.0f, 18.0f}, {0.9f, 0.3f, 0.1f, 1.0f});

	// スキルアイコン（画面下中央）
	skillHud_ = new SkillHud();
	skillHud_->Initialize();
	skillHud_->Update(*player_);

	// レベル・経験値バーと、レベルアップ時の強化選択画面
	levelHud_ = new LevelHud();
	levelHud_->Initialize();
	upgradeMenu_ = new UpgradeMenu();
	upgradeMenu_->Initialize();
	pauseMenu_ = new PauseMenu();
	pauseMenu_->Initialize();
	// クリア画面
	clearScreen_ = new ClearScreen();
	clearScreen_->Initialize();

	fade_ = new Fade();
	fade_->Initialize();
	fade_->Start(Fade::Status::FadeIn, kFadeDuration);

	phase_ = Phase::kFadeIn;

	// ステージの BGM と、洞窟の水のしたたる音
	SoundManager* sound = SoundManager::GetInstance();
	sound->PlayBgm(Bgm::kStage, kFadeDuration);
	sound->StartLoop(Loop::kCave, kFadeDuration);
}

void GameScene::Update() {

	if (fade_) {
		fade_->Update();
	}

	// UIの更新
	playerHpGauge_->Update(static_cast<float>(player_->GetHp()), static_cast<float>(player_->GetMaxHp()));
	playerMpGauge_->Update(player_->GetMp(), player_->GetMaxMp());
	skillHud_->Update(*player_);
	levelHud_->Update(level_, static_cast<float>(experience_) / static_cast<float>(GetRequiredExperience()));
	if (boss_) {
		bossHpGauge_->Update(static_cast<float>(boss_->GetHp()), static_cast<float>(boss_->GetMaxHp()));
		miniMap_->SetBoss(true, boss_->GetTranslation());
	} else {
		miniMap_->SetBoss(false);
	}
	miniMap_->Update(player_->GetTranslation());

	ChangePhase();
	UpdateCursorMode();

	switch (phase_) {
	case Phase::kFadeIn:
		// 背景やキャラクターの更新を行う
		skydome_->Update();
		player_->Update();
		for (Enemy* enemy : enemies_) {
			enemy->Update();
		}

		if (!isDebugCameraActive_) {
			cameraController_->Update();
		}
		UpdateStage();
		break;

	case Phase::kPlay:
		// ポーズ中はゲームを止める
		if (pauseMenu_->IsOpen()) {
			if (pauseMenu_->Update() == PauseMenu::Result::kExit) {
				// ゲーム終了：画面と音をフェードアウトさせてから終える
				phase_ = Phase::kFadeOut;
				exitAfterFade_ = true;
				fade_->Start(Fade::Status::FadeOut, kFadeDuration);
				SoundManager::GetInstance()->StopBgm(kFadeDuration);
				SoundManager::GetInstance()->StopLoop(Loop::kCave, kFadeDuration);
			}
			break;
		}
		// ESC でポーズ（強化選択中は開かない）
		if (!upgradeMenu_->IsOpen() && Input::GetInstance()->TriggerKey(DIK_ESCAPE)) {
			pauseMenu_->Open();
			// 止まっている間は火炎放射の炎と音を消しておく
			player_->StopChanneling();
			break;
		}
		// 強化選択画面を開いている間はゲームを止める
		if (upgradeMenu_->IsOpen()) {
			UpgradeId selected = upgradeMenu_->Update();
			if (selected != kNumUpgrades) {
				player_->ApplyUpgrade(selected);
				SoundManager::GetInstance()->PlaySe(Se::kDecide);
				--pendingLevelUps_;
				// 続けてレベルアップしていれば、すぐ次の選択へ
				TryOpenUpgradeMenu();
			}
			break;
		}
		UpdatePlayPhase();
		++playTimeFrames_;
		TryOpenUpgradeMenu();
		break;

	case Phase::kClear:
		if (clearScreen_->IsOpen()) {
			// クリア画面中は自キャラを止め、背景の演出だけ動かす
			skydome_->Update();
			UpdateEnemyDeathEffects();
			clearScreen_->Update();
		} else {
			// クリア画面が出るまでは、敵が次々に倒れる様子を見せる
			UpdatePlayPhase();
		}
		break;

	case Phase::kDeath:
		UpdateDeathPhase();
		break;

	case Phase::kFadeOut:
		// デス演出完了後の背景等の更新
		skydome_->Update();
		for (Enemy* enemy : enemies_) {
			enemy->Update();
		}
		if (playerDeath_) {
			playerDeath_->Update();
		}
		UpdateEnemyDeathEffects();
		UpdateEnemyBullets();
		break;
	}
}

void GameScene::UpdateCursorMode() {
	MouseCursor* cursor = MouseCursor::GetInstance();
	// 戦っている間（メニューを開いていない・やられていない）は照準
	bool isFighting = (phase_ == Phase::kFadeIn || phase_ == Phase::kPlay) && !upgradeMenu_->IsOpen() && !pauseMenu_->IsOpen() && !player_->IsDead();
	if (!isFighting) {
		cursor->SetMode(MouseCursor::Mode::kPointer);
	} else if (player_->GetHoveredEnemy() || player_->GetTargetEnemy()) {
		// 敵の上・狙っている敵がいるときは赤い照準
		cursor->SetMode(MouseCursor::Mode::kAimTarget);
	} else {
		cursor->SetMode(MouseCursor::Mode::kAim);
	}
}

void GameScene::ChangePhase() {
	switch (phase_) {
	case Phase::kFadeIn:
		if (fade_->IsFinished()) {
			fade_->Stop();
			phase_ = Phase::kPlay;
		}
		break;

	case Phase::kPlay:
		// 自キャラがデス状態か？
		if (player_->IsDead()) {
			// 死亡演出フェーズに切り替え
			phase_ = Phase::kDeath;
			// 火炎放射の音を止め、BGM を消して心臓の音だけにする
			player_->StopChanneling();
			SoundManager::GetInstance()->StopBgm(0.3f);
			SoundManager::GetInstance()->PlaySe(Se::kHeartbeat);

			// やられる演出：倒された瞬間の魔法使いの姿から始める
			PlayerDeathEffect::Setup setup;
			setup.bodyModel = player_->GetBodyModel();
			setup.armModel = player_->GetArmModel();
			setup.staffModel = player_->GetStaffModel();
			setup.body = player_->GetWorldTransform().matWorld_;
			setup.rightArm = player_->GetRightArmWorldTransform().matWorld_;
			setup.leftArm = player_->GetLeftArmWorldTransform().matWorld_;
			setup.staff = player_->GetStaffWorldTransform().matWorld_;
			setup.position = player_->GetTranslation();
			setup.rotationY = player_->GetWorldTransform().rotation_.y;
			playerDeath_ = new PlayerDeathEffect();
			playerDeath_->Initialize(setup, &camera_, modelFire_, mapChipField_, cameraController_);
		} else if (isBossDefeated_) {
			// ボスを倒したらクリア演出へ
			phase_ = Phase::kClear;
			clearTimer_ = kClearWaitTime;
			// ボス戦の BGM を消し、ボスが崩れ落ちる音
			SoundManager::GetInstance()->StopBgm(2.0f);
			SoundManager::GetInstance()->PlaySe(Se::kBossCollapse);

			// 残っている敵も全滅させる（撃破エフェクトが次々に出る）
			for (Enemy* enemy : enemies_) {
				enemy->TakeDamage(enemy->GetMaxHp());
			}
			// 敵の弾も消す
			for (EnemyBullet* bullet : enemyBullets_) {
				delete bullet;
			}
			enemyBullets_.clear();
		}
		break;

	case Phase::kClear:
		// ボスが倒れる演出を見せ、しばらく余韻を見せてからクリア画面を出す
		if (!clearScreen_->IsOpen()) {
			if (!bossCorpse_ && --clearTimer_ <= 0) {
				clearScreen_->Open(playTimeFrames_, level_, defeatCount_);
				// クリア画面の間は自キャラが止まるので、火炎放射の炎を消しておく
				player_->StopChanneling();
				SoundManager::GetInstance()->PlaySe(Se::kLevelUp);
			}
		} else if (clearScreen_->IsConfirmed()) {
			// クリックか SPACE でタイトルへ
			SoundManager::GetInstance()->PlaySe(Se::kDecide);
			SoundManager::GetInstance()->StopLoop(Loop::kCave, kFadeDuration);
			phase_ = Phase::kFadeOut;
			fade_->Start(Fade::Status::FadeOut, kFadeDuration);
		}
		break;

	case Phase::kDeath:
		// デスパーティクルが有効で演出が終了したらフェードアウト開始
		if (playerDeath_ && playerDeath_->IsFinished()) {
			SoundManager::GetInstance()->StopLoop(Loop::kCave, kFadeDuration);
			phase_ = Phase::kFadeOut;
			fade_->Start(Fade::Status::FadeOut, kFadeDuration);
		}
		break;

	case Phase::kFadeOut:
		// フェードアウトが完了したらシーン終了（ポーズ画面の「ゲーム終了」なら、ゲーム自体を終える）
		if (fade_->IsFinished()) {
			if (exitAfterFade_) {
				exitRequested_ = true;
			} else {
				finished_ = true;
			}
		}
		break;
	}
}

// ゲームプレイフェーズの処理
void GameScene::UpdatePlayPhase() {
	// 天球の更新
	skydome_->Update();

	// 自キャラの更新
	player_->Update();

	// カーソルが乗っている敵・狙っている敵をハイライト
	for (Enemy* enemy : enemies_) {
		enemy->SetHighlighted(enemy == player_->GetHoveredEnemy() || enemy == player_->GetTargetEnemy());
	}

	// 敵の更新 (複数)
	for (Enemy* enemy : enemies_) {
		enemy->Update();
	}

	// ボスが呼び出した手下を生成
	FlushPendingSpawns();

	// ボス部屋に入ったか
	CheckEnterBossRoom();

	// カメラコントローラの更新＆カメラの更新
	if (!isDebugCameraActive_) {
		cameraController_->Update();
	}
	debugCamera_->Update();

#ifdef _DEBUG
	if (Input::GetInstance()->TriggerKey(DIK_RETURN)) {
		isDebugCameraActive_ = !isDebugCameraActive_;
	}
#endif

	if (isDebugCameraActive_) {
		debugCamera_->Update();
		camera_.matView = debugCamera_->GetCamera().matView;
		camera_.matProjection = debugCamera_->GetCamera().matProjection;
		camera_.TransferMatrix();
	}

	// ステージの更新
	UpdateStage();

	// 敵の弾の更新
	UpdateEnemyBullets();

	// 全ての当たり判定
	CheckAllCollisions();

	// 倒された敵を削除し、その位置に撃破エフェクトを出す
	RemoveDeadEnemies();

	// 撃破エフェクトの更新
	UpdateEnemyDeathEffects();
}

// デス演出フェーズの処理
void GameScene::UpdateDeathPhase() {
	// 天球の更新
	skydome_->Update();

	// ヒットストップ中は、やられる演出とカメラ以外の時間を止める
	if (playerDeath_ && playerDeath_->IsHitStop()) {
		playerDeath_->Update();
		cameraController_->Update();
		UpdateStage();
		return;
	}

	// 敵の更新 (複数)
	for (Enemy* enemy : enemies_) {
		enemy->Update();
	}

	// やられる演出の更新
	if (playerDeath_) {
		playerDeath_->Update();
	}

	// 撃破エフェクトの更新
	UpdateEnemyDeathEffects();

	// 敵の弾の更新
	UpdateEnemyBullets();

	// カメラの更新（やられた自キャラに寄っていく）
	cameraController_->Update();
	debugCamera_->Update();

#ifdef _DEBUG
	if (Input::GetInstance()->TriggerKey(DIK_RETURN)) {
		isDebugCameraActive_ = !isDebugCameraActive_;
	}
#endif

	if (isDebugCameraActive_) {
		debugCamera_->Update();
		camera_.matView = debugCamera_->GetCamera().matView;
		camera_.matProjection = debugCamera_->GetCamera().matProjection;
		camera_.TransferMatrix();
	}

	// ステージの更新
	UpdateStage();
}

void GameScene::Draw() {
	Model::PreDraw();
	skydome_->Draw(camera_);

	// 自キャラ（死亡後はデスパーティクルに置き換わる）
	if (!player_->IsDead()) {
		player_->Draw();
	}

	// 敵（画面に映る範囲だけ描く）
	for (Enemy* enemy : enemies_) {
		const Vector3& position = enemy->GetTranslation();
		if (IsInView(position.x, position.z, 3.0f)) {
			enemy->Draw();
		}
	}

	if (playerDeath_) {
		playerDeath_->Draw();
	}

	// 敵の弾の描画
	for (EnemyBullet* bullet : enemyBullets_) {
		bullet->Draw();
	}

	// 撃破エフェクトの描画
	for (EnemyCorpse* corpse : enemyCorpses_) {
		corpse->Draw();
	}
	// 敵の攻撃演出の火の粉
	if (enemyFx_) {
		enemyFx_->Draw();
	}
	// 攻撃の演出（衝撃波・閃光）
	if (attackEffects_) {
		attackEffects_->Draw();
	}

	// ステージ（画面に映る範囲の壁・床）の描画
	for (uint32_t i = 0; i < tileCount_; ++i) {
		tileModels_[i]->Draw(*tilePool_[i], camera_, tileColors_[i]);
	}

	// 閉じた扉の描画
	for (WorldTransform* doorBlock : doorBlocks_) {
		caveTiles_->GetDoorModel()->Draw(*doorBlock, camera_, &doorColor_);
	}
	Model::PostDraw();

	// UIの描画
	playerHpGauge_->Draw();
	playerMpGauge_->Draw();
	skillHud_->Draw();
	// ボスのHPバー（ボス戦中のみ）
	if (isBossBattleStarted_ && boss_) {
		bossHpGauge_->Draw();
	}
	// ミニマップ・全体マップ
	miniMap_->Draw();
	// レベル・経験値バー
	levelHud_->Draw();
	// 強化選択画面（開いているときだけ）
	upgradeMenu_->Draw();
	// ポーズ画面（開いているときだけ）
	pauseMenu_->Draw();
	// クリア画面（ボス撃破後。フェードアウト中も表示したまま）
	clearScreen_->Draw();
	// やられたときの画面の暗さと文字（フェードアウト中も表示したまま）
	if (playerDeath_) {
		playerDeath_->DrawSprite();
	}

	if (fade_) {
		fade_->Draw();
	}
}

void GameScene::UpdateStage() {
	// 閉じた扉
	UpdateDoors();
	// 画面に映る範囲の壁・床
	UpdateVisibleTiles();
}

Vector3 GameScene::GetViewCenter() const {
	// カメラから見下ろす角度の先にある、床の高さ（y = -0.4）の点
	const float kGroundY = -0.4f;
	float depth = (camera_.translation_.y - kGroundY) / std::tan(camera_.rotation_.x);
	return {camera_.translation_.x, kGroundY, camera_.translation_.z + depth};
}

bool GameScene::IsInView(float x, float z, float margin) const {
	// 画面の中心（カメラが見ている地面の点）
	Vector3 center = GetViewCenter();
	float centerX = center.x;
	float centerZ = center.z;
	float dz = z - centerZ;
	if (dz < -kViewNear - margin || dz > kViewFar + margin) {
		return false;
	}
	// 奥ほど横に広く映る（台形）
	float t = (dz + kViewNear) / (kViewNear + kViewFar);
	float halfWidth = kViewHalfWidthNear + (kViewHalfWidthFar - kViewHalfWidthNear) * std::clamp(t, 0.0f, 1.0f);
	return std::abs(x - centerX) <= halfWidth + margin;
}

void GameScene::UpdateVisibleTiles() {
	tileCount_ = 0;
	int32_t numCols = static_cast<int32_t>(mapChipField_->GetNumBlockHorizontal());
	int32_t numRows = static_cast<int32_t>(mapChipField_->GetNumBlockVirtical());

	// 画面の中心のマス
	Vector3 center = GetViewCenter();
	float centerX = center.x;
	float centerZ = center.z;
	// 明かり（自キャラ）の位置
	const Vector3& light = player_->GetTranslation();
	int32_t minCol = std::max(0, static_cast<int32_t>(centerX - kViewHalfWidthFar) - 1);
	int32_t maxCol = std::min(numCols - 1, static_cast<int32_t>(centerX + kViewHalfWidthFar) + 1);
	// Z が大きい（奥）ほど行番号は小さい
	int32_t minRow = std::max(0, numRows - 1 - static_cast<int32_t>(centerZ + kViewFar) - 1);
	int32_t maxRow = std::min(numRows - 1, numRows - 1 - static_cast<int32_t>(centerZ - kViewNear) + 1);

	// 手前の行から並べる（万一タイルが足りなくなっても、自キャラの近くは必ず描かれるように）
	for (int32_t y = maxRow; y >= minRow; --y) {
		for (int32_t x = minCol; x <= maxCol; ++x) {
			Vector3 position = mapChipField_->GetMapChipPositionByIndex(static_cast<uint32_t>(x), static_cast<uint32_t>(y));
			if (!IsInView(position.x, position.z, 1.0f)) {
				continue;
			}
			if (tileCount_ >= kTilePoolSize) {
				return;
			}

			// 壁なら岩、それ以外（床・扉）なら地面
			// 閉じた扉は壁になっているが、せり上がる壁を別に描くので床を敷く
			bool isDoor = isDoorCell_[y * numCols + x];
			bool isWall = !isDoor && mapChipField_->GetMapChipTypeByIndex(static_cast<uint32_t>(x), static_cast<uint32_t>(y)) == MapChipType::kBlock;
			// 床から離れた奥の壁は描かない（真っ暗で先が見えない）
			if (isWall && caveTiles_->IsHiddenWall(x, y)) {
				continue;
			}

			// マスごとに種類と向きを変えて、同じ形がくり返して見えないようにする
			WorldTransform* tile = tilePool_[tileCount_];
			tileModels_[tileCount_] = isWall ? caveTiles_->GetWallModel(x, y) : caveTiles_->GetFloorModel(x, y);
			tile->scale_ = {1.0f, 1.0f, 1.0f};
			tile->rotation_ = {0.0f, caveTiles_->GetRotationY(x, y), 0.0f};
			position.y = CaveTiles::kTileY;
			tile->translation_ = position;
			tile->matWorld_ = calc::MakeAffineMatrix(tile->scale_, tile->rotation_, tile->translation_);
			tile->TransferMatrix();
			// 明るさ：自キャラから離れるほど暗く、奥の壁はさらに暗く
			float distance = std::hypot(position.x - light.x, position.z - light.z);
			tileColors_[tileCount_]->SetColor(CaveTiles::CalcTileColor(distance, isWall ? caveTiles_->GetWallDepth(x, y) : 0));
			++tileCount_;
		}
	}
}

void GameScene::SpawnFromMap() {
	// 先にスタート地点に自キャラを置く（敵が自キャラを参照するため）
	for (const MapChipField::SpawnPoint& spawn : mapChipField_->GetSpawnPoints()) {
		if (spawn.type == MapChipField::SpawnType::kPlayerStart) {
			player_->SetTranslation(mapChipField_->GetMapChipPositionByIndex(spawn.index.x, spawn.index.y));
		}
	}

	for (const MapChipField::SpawnPoint& spawn : mapChipField_->GetSpawnPoints()) {
		uint32_t x = spawn.index.x;
		uint32_t y = spawn.index.y;
		switch (spawn.type) {
		case MapChipField::SpawnType::kChaserGroup:
			SpawnGroup(Enemy::Type::kChaser, x, y, kGroupSize);
			break;
		case MapChipField::SpawnType::kShooterGroup:
			SpawnGroup(Enemy::Type::kShooter, x, y, kGroupSize);
			break;
		case MapChipField::SpawnType::kSwarmGroup:
			SpawnGroup(Enemy::Type::kSwarm, x, y, kSwarmGroupSize);
			break;
		case MapChipField::SpawnType::kBoss:
			boss_ = SpawnEnemy(Enemy::Type::kBoss, x, y);
			// ボスが手下を呼び出したら、あとでまとめて生成する
			boss_->SetSpawnCallback([this](Enemy::Type type, const Vector3& position) { pendingSpawns_.push_back({type, position}); });
			break;
		case MapChipField::SpawnType::kPlayerStart:
			break;
		}
	}
}

Enemy* GameScene::SpawnEnemy(Enemy::Type type, uint32_t xIndex, uint32_t yIndex, int32_t groupId) {
	return SpawnEnemyAt(type, mapChipField_->GetMapChipPositionByIndex(xIndex, yIndex), groupId);
}

Enemy* GameScene::SpawnEnemyAt(Enemy::Type type, const Vector3& position, int32_t groupId) {
	Enemy* newEnemy = new Enemy();
	// 種類に合ったモデルを使う
	Model* model = modelEnemyChaser_;
	switch (type) {
	case Enemy::Type::kShooter:
		model = modelEnemyShooter_;
		break;
	case Enemy::Type::kSwarm:
		model = modelEnemySwarm_;
		break;
	case Enemy::Type::kBoss:
		model = modelEnemyBoss_;
		break;
	default:
		break;
	}
	newEnemy->Initialize(model, &camera_, mapChipField_, position, type);
	// 二足歩行の敵には手足のモデルを渡す
	if (type == Enemy::Type::kChaser) {
		newEnemy->SetLimbModels(skeletonLimbs_);
	} else if (type == Enemy::Type::kBoss) {
		newEnemy->SetLimbModels(bossLimbs_);
		newEnemy->SetBossFx(bossFx_);
	} else if (type == Enemy::Type::kShooter) {
		newEnemy->SetMageModels(mageParts_);
	}
	newEnemy->SetPlayer(player_);
	newEnemy->SetEnemies(&enemies_);
	newEnemy->SetBulletList(&enemyBullets_, modelEnemyBullet_);
	newEnemy->SetGroupId(groupId);
	enemies_.push_back(newEnemy);
	return newEnemy;
}

void GameScene::FlushPendingSpawns() {
	for (const PendingSpawn& spawn : pendingSpawns_) {
		// 壁の中には出さない
		MapChipField::IndexSet index = mapChipField_->GetMapChipIndexByPosition(spawn.position);
		if (mapChipField_->GetMapChipTypeByIndex(index.x, index.y) == MapChipType::kBlock) {
			continue;
		}
		Enemy* minion = SpawnEnemyAt(spawn.type, spawn.position);
		// 呼び出された手下は最初から自キャラに向かってくる
		minion->BecomeAggro();
	}
	pendingSpawns_.clear();
}

void GameScene::RemoveDeadEnemies() {
	enemies_.remove_if([this](Enemy* enemy) {
		if (!enemy->IsDead()) {
			return false;
		}

		// 経験値と倒した数（ボス撃破後の全滅では数えない）
		if (!isBossDefeated_) {
			AddExperience(enemy->GetExperience());
			++defeatCount_;
		}

		// 倒れる演出：自キャラから離れる向きに吹き飛ぶ
		Vector3 knockDirection = calc::Subtract(enemy->GetTranslation(), player_->GetTranslation());
		knockDirection.y = 0.0f;
		if (calc::Length(knockDirection) > 0.001f) {
			knockDirection = calc::Normalize(knockDirection);
		}
		// 倒れる音（骨が砕ける・スライムがつぶれる）。ボスは別の音を鳴らす
		if (enemy->GetType() == Enemy::Type::kSwarm) {
			SoundManager::GetInstance()->PlaySe(Se::kSlime, enemy->GetSoundVolume());
		} else if (enemy->GetType() != Enemy::Type::kBoss) {
			SoundManager::GetInstance()->PlaySe(Se::kBoneBreak, enemy->GetSoundVolume());
		}

		EnemyCorpse* corpse = new EnemyCorpse();
		corpse->Initialize(enemy->MakeCorpseSetup(knockDirection), &camera_, {modelDust_, modelBoneShard_, modelDeathParticle_},
		    [this](float power, int32_t frames) { cameraController_->Shake(power, frames); });
		enemyCorpses_.push_back(corpse);

		// ボスを倒した
		if (enemy == boss_) {
			bossCorpse_ = corpse;
			boss_ = nullptr;
			isBossDefeated_ = true;
		}

		delete enemy;
		return true;
	});
}

void GameScene::CheckEnterBossRoom() {
	if (isBossBattleStarted_ || !boss_) {
		return;
	}
	// 自キャラがボス部屋の床にいて、扉より2マス以上奥に入ったらボス戦開始
	MapChipField::IndexSet index = mapChipField_->GetMapChipIndexByPosition(player_->GetTranslation());
	if (mapChipField_->IsBossRoomByIndex(index.x, index.y) && index.y + kBossRoomEnterDepth <= doorRow_) {
		StartBossBattle();
	}
}

void GameScene::StartBossBattle() {
	isBossBattleStarted_ = true;

	// 扉を閉じる：マップ上は壁にし、見た目は床の下から壁をせり上げる
	for (const MapChipField::IndexSet& cell : doorCells_) {
		mapChipField_->SetMapChipTypeByIndex(cell.x, cell.y, MapChipType::kBlock);

		WorldTransform* doorBlock = new WorldTransform();
		doorBlock->Initialize();
		doorBlock->translation_ = mapChipField_->GetMapChipPositionByIndex(cell.x, cell.y);
		doorBlock->translation_.y = CaveTiles::kTileY + kDoorStartOffsetY;
		doorBlock->rotation_.y = caveTiles_->GetRotationY(static_cast<int32_t>(cell.x), static_cast<int32_t>(cell.y));
		doorBlocks_.push_back(doorBlock);
	}
	doorRiseTimer_ = kDoorRiseTime;

	// 扉の岩がせり上がる音と、ボス戦の BGM
	SoundManager::GetInstance()->PlaySe(Se::kDoor);
	SoundManager::GetInstance()->PlayBgm(Bgm::kBoss, 0.5f);

	// ボスを起こす
	boss_->StartBossBattle();
}

void GameScene::UpdateDoors() {
	if (doorRiseTimer_ > 0) {
		--doorRiseTimer_;
	}
	// 経過割合 0 → 1（最後はゆっくり止まる）
	float t = 1.0f - static_cast<float>(doorRiseTimer_) / static_cast<float>(kDoorRiseTime);
	float easeOut = 1.0f - (1.0f - t) * (1.0f - t);

	for (WorldTransform* doorBlock : doorBlocks_) {
		doorBlock->translation_.y = CaveTiles::kTileY + kDoorStartOffsetY * (1.0f - easeOut);
		doorBlock->matWorld_ = calc::MakeAffineMatrix(doorBlock->scale_, doorBlock->rotation_, doorBlock->translation_);
		doorBlock->TransferMatrix();
	}
	// 扉の明るさ：まわりの床と同じく、自キャラからの距離で決める（扉は横に並んでいるので1つ目の位置で代表する）
	if (!doorBlocks_.empty()) {
		const Vector3& door = doorBlocks_.front()->translation_;
		const Vector3& light = player_->GetTranslation();
		doorColor_.SetColor(CaveTiles::CalcTileColor(std::hypot(door.x - light.x, door.z - light.z), 1));
	}
}

void GameScene::SpawnGroup(Enemy::Type type, uint32_t xIndex, uint32_t yIndex, uint32_t count) {
	// 中心から縦横3マス以内のマスを候補にする
	const int32_t kSearchRange = 3;
	struct Cell {
		uint32_t x;
		uint32_t y;
		int32_t distanceSq; // 中心からの距離の2乗
	};
	std::vector<Cell> cells;
	for (int32_t dy = -kSearchRange; dy <= kSearchRange; ++dy) {
		for (int32_t dx = -kSearchRange; dx <= kSearchRange; ++dx) {
			int32_t x = static_cast<int32_t>(xIndex) + dx;
			int32_t y = static_cast<int32_t>(yIndex) + dy;
			// マップ外と壁のマスには置かない
			if (x < 0 || y < 0 || x >= static_cast<int32_t>(mapChipField_->GetNumBlockHorizontal()) || y >= static_cast<int32_t>(mapChipField_->GetNumBlockVirtical())) {
				continue;
			}
			if (mapChipField_->GetMapChipTypeByIndex(static_cast<uint32_t>(x), static_cast<uint32_t>(y)) == MapChipType::kBlock) {
				continue;
			}
			cells.push_back({static_cast<uint32_t>(x), static_cast<uint32_t>(y), dx * dx + dy * dy});
		}
	}

	// この集団の番号（1体が気づいたら同じ番号の仲間も一斉に気づく）
	int32_t groupId = nextGroupId_++;

	// 中心に近い順に並べ、先頭から count 体ぶん配置する
	std::stable_sort(cells.begin(), cells.end(), [](const Cell& a, const Cell& b) { return a.distanceSq < b.distanceSq; });
	for (uint32_t i = 0; i < count && i < cells.size(); ++i) {
		SpawnEnemy(type, cells[i].x, cells[i].y, groupId);
	}
}

void GameScene::UpdateEnemyBullets() {
	for (EnemyBullet* bullet : enemyBullets_) {
		bullet->Update();
	}
	enemyBullets_.remove_if([](EnemyBullet* bullet) {
		if (bullet->IsDead()) {
			delete bullet;
			return true;
		}
		return false;
	});
}

void GameScene::AddExperience(int32_t amount) {
	experience_ += amount;
	// 一度に複数レベル上がることもある
	while (experience_ >= GetRequiredExperience()) {
		experience_ -= GetRequiredExperience();
		++level_;
		++pendingLevelUps_;
		SoundManager::GetInstance()->PlaySe(Se::kLevelUp);
		// レベルアップでHPを少し回復
		player_->Heal(kLevelUpHeal);
	}
}

int32_t GameScene::GetRequiredExperience() const {
	// Lv1→2: 10, Lv2→3: 15, Lv3→4: 20 ...
	return kBaseRequiredExperience + kRequiredExperienceStep * (level_ - 1);
}

void GameScene::TryOpenUpgradeMenu() {
	if (pendingLevelUps_ <= 0 || upgradeMenu_->IsOpen()) {
		return;
	}
	// ボスを倒した後や、やられた後は選ばない
	if (isBossDefeated_ || player_->IsDead()) {
		pendingLevelUps_ = 0;
		return;
	}

	// まだ強化できるものの中から、ランダムに最大3つ選ぶ
	std::vector<UpgradeId> candidates;
	for (uint32_t i = 0; i < kNumUpgrades; ++i) {
		UpgradeId id = static_cast<UpgradeId>(i);
		if (player_->CanUpgrade(id)) {
			candidates.push_back(id);
		}
	}
	// すべて最大まで強化済みなら、選択はなし（HP回復だけ）
	if (candidates.empty()) {
		pendingLevelUps_ = 0;
		return;
	}
	static std::mt19937 engine{std::random_device{}()};
	std::shuffle(candidates.begin(), candidates.end(), engine);
	if (candidates.size() > 3) {
		candidates.resize(3);
	}
	upgradeMenu_->Open(candidates, *player_);
	// 選んでいる間はゲームが止まるので、火炎放射の炎を消しておく
	player_->StopChanneling();
}

void GameScene::UpdateEnemyDeathEffects() {
	// 敵の攻撃演出の火の粉（敵が動いている場面ではいつも更新する）
	if (enemyFx_) {
		enemyFx_->Update();
	}
	// 攻撃の演出
	if (attackEffects_) {
		attackEffects_->Update();
	}
	for (EnemyCorpse* corpse : enemyCorpses_) {
		corpse->Update();
	}
	// 演出が終わったものを削除
	enemyCorpses_.remove_if([this](EnemyCorpse* corpse) {
		if (corpse->IsFinished()) {
			if (corpse == bossCorpse_) {
				bossCorpse_ = nullptr;
			}
			delete corpse;
			return true;
		}
		return false;
	});
}

void GameScene::CheckAllCollisions() {
#pragma region
	{
		// 判定対象1と2の座標
		AABB aabb1, aabb2;

		// 自キャラのAABB座標を取得
		aabb1 = player_->GetAABB();

		// 全ての敵キャラとの当たり判定
		for (Enemy* enemy : enemies_) {
			// 敵キャラのAABB座標を取得
			aabb2 = enemy->GetAABB();

			// AABB同士の交差判定（先ほど定義したIsCollisionを使用）
			if (calc::IsCollision(aabb1, aabb2)) {
				// 衝突応答
				// 自キャラの衝突時コールバックを呼び出す
				player_->OnCollision(enemy);
				// 敵キャラの衝突時コールバックを呼び出す
				enemy->OnCollision(player_);
			}
		}
	}
#pragma endregion

#pragma region 敵の弾と自キャラの当たり判定
	{
		AABB aabbPlayer = player_->GetAABB();
		for (EnemyBullet* bullet : enemyBullets_) {
			if (bullet->IsDead()) {
				continue;
			}
			// 前転中は弾をすり抜ける（回避）
			if (player_->IsRolling()) {
				break;
			}
			if (calc::IsCollision(aabbPlayer, bullet->GetAABB())) {
				bullet->OnCollision();
				player_->TakeDamage(bullet->GetDamage());
			}
		}
	}
#pragma endregion

#pragma region 自弾と敵キャラの当たり判定
	for (PlayerBullet* bullet : player_->GetBullets()) {
		if (bullet->IsDead()) {
			continue;
		}
		AABB aabbBullet = bullet->GetAABB();

		for (Enemy* enemy : enemies_) {
			if (enemy->IsDead()) {
				continue;
			}
			if (calc::IsCollision(aabbBullet, enemy->GetAABB())) {
				// 弾は消え、敵は倒される
				bullet->OnCollision();
				enemy->TakeDamage(bullet->GetDamage());
				// 1発の弾で倒せるのは1体だけ
				break;
			}
		}
	}
#pragma endregion
}

GameScene::~GameScene() {
	// ゲーム中のループ音を止める（BGM は次のシーンが切り替える）
	SoundManager::GetInstance()->StopLoop(Loop::kFlame);
	SoundManager::GetInstance()->StopLoop(Loop::kCave);
	delete player_;
	delete model_;
	delete modelWizardStaff_;
	delete modelWizardArm_;
	delete modelEnemyChaser_;
	delete modelEnemyShooter_;
	delete modelEnemySwarm_;
	delete modelEnemyBoss_;
	for (Enemy::LimbModels* limbs : {&skeletonLimbs_, &bossLimbs_}) {
		delete limbs->thigh;
		delete limbs->shin;
		delete limbs->arm;
	}
	delete enemyFx_;
	delete attackEffects_;
	delete mageParts_.hem;
	delete mageParts_.arms;
	delete mageParts_.orb;
	delete modelEnemyBullet_;
	for (Enemy* enemy : enemies_) {
		delete enemy;
	}
	delete caveTiles_;
	delete skydome_;
	delete modelSkydome_;
	delete mapChipField_;
	delete cameraController_;
	delete playerDeath_;
	for (EnemyCorpse* corpse : enemyCorpses_) {
		delete corpse;
	}
	enemyCorpses_.clear();
	bossCorpse_ = nullptr;
	for (EnemyBullet* bullet : enemyBullets_) {
		delete bullet;
	}
	enemyBullets_.clear();
	for (WorldTransform* tile : tilePool_) {
		delete tile;
	}
	tilePool_.clear();
	for (ObjectColor* color : tileColors_) {
		delete color;
	}
	tileColors_.clear();
	delete miniMap_;
	delete modelBullet_;
	delete debugCamera_;

	if (fade_) {
		delete fade_;
	}
	delete playerHpGauge_;
	delete bossHpGauge_;
	for (WorldTransform* doorBlock : doorBlocks_) {
		delete doorBlock;
	}
	doorBlocks_.clear();
	delete playerMpGauge_;
	delete skillHud_;
	delete modelFire_;
	delete skillModels_.flame;
	delete skillModels_.fireball;
	delete skillModels_.flameJet;
	delete levelHud_;
	delete upgradeMenu_;
	delete pauseMenu_;
	delete modelDeathParticle_;
	delete modelDust_;
	delete modelBoneShard_;
	delete clearScreen_;
}