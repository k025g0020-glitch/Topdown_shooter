#define NOMINMAX
#include "TitleScene.h"
#include "FireParticles.h"
#include "MapChipField.h"
#include "Skydome.h"
#include "MouseCursor.h"
#include "SoundManager.h"
#include "calc.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace KamataEngine;

namespace {
float RandomRange(float min, float max) {
	static std::mt19937 engine{std::random_device{}()};
	std::uniform_real_distribution<float> dist(min, max);
	return dist(engine);
}
} // namespace

TitleScene::~TitleScene() {
	delete fade_;
	delete fireParticles_;
	delete skydome_;
	delete mapChipField_;
	for (WorldTransform* tile : tiles_) {
		delete tile;
	}
	for (ObjectColor* color : tileColors_) {
		delete color;
	}
	delete modelPlayer_;
	delete modelStaff_;
	delete modelArm_;
	delete caveTiles_;
	delete modelSkydome_;
	delete modelFire_;

	delete spriteLogo_;
	for (Sprite* sprite : spriteMenuItems_) {
		delete sprite;
	}
	delete spriteMenuBar_;
	delete spriteCursor_;
	delete spriteHint_;
	delete spriteControlsBack_;
	delete spriteControls_;
	delete volumeMenu_;
}

void TitleScene::Initialize() {
	finished_ = false;
	exitRequested_ = false;

	// ---- 背景 ----
	modelPlayer_ = Model::CreateFromOBJ("wizard", false);
	modelStaff_ = Model::CreateFromOBJ("wizardStaff", false);
	modelArm_ = Model::CreateFromOBJ("wizardArm", false);
	caveTiles_ = new CaveTiles();
	caveTiles_->Initialize();
	modelSkydome_ = Model::CreateFromOBJ("skydome", true);
	modelFire_ = Model::CreateFromOBJ("deathParticle", true);

	camera_.Initialize();

	skydome_ = new Skydome();
	skydome_->Initialize(modelSkydome_);
	// 洞窟の奥は真っ暗にする
	skydome_->SetColor({0.0f, 0.0f, 0.0f, 1.0f});

	// ステージと同じマップを読み込み、スタート地点を背景にする
	mapChipField_ = new MapChipField();
	mapChipField_->LoadMapChipCsv("Resources/blocks.csv");
	for (const MapChipField::SpawnPoint& spawn : mapChipField_->GetSpawnPoints()) {
		if (spawn.type == MapChipField::SpawnType::kPlayerStart) {
			playerPosition_ = mapChipField_->GetMapChipPositionByIndex(spawn.index.x, spawn.index.y);
		}
	}
	caveTiles_->BuildWallDepth(*mapChipField_);
	CreateStageTiles();

	playerWorldTransform_.Initialize();
	staffWorldTransform_.Initialize();
	rightArmWorldTransform_.Initialize();
	leftArmWorldTransform_.Initialize();
	playerWorldTransform_.translation_ = playerPosition_;

	fireParticles_ = new FireParticles();
	fireParticles_->Initialize(modelFire_, &camera_, mapChipField_);

	// ---- 画面の表示 ----
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	const float screenHeight = static_cast<float>(WinApp::kWindowHeight);

	spriteLogo_ = Sprite::Create(TextureManager::Load("titleui/logo.png"), {(screenWidth - kLogoSize.x) / 2.0f, kLogoY});
	spriteLogo_->SetSize(kLogoSize);

	spriteMenuBar_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteMenuBar_->SetSize({kMenuSize.x + 40.0f, kMenuSize.y - 4.0f});

	const char* menuTextures[kNumMenuItems] = {"titleui/menu_start.png", "titleui/menu_controls.png", "titleui/menu_volume.png", "titleui/menu_exit.png"};
	for (uint32_t i = 0; i < kNumMenuItems; ++i) {
		spriteMenuItems_[i] = Sprite::Create(TextureManager::Load(menuTextures[i]), {(screenWidth - kMenuSize.x) / 2.0f, kMenuY + kMenuSpacing * static_cast<float>(i)});
		spriteMenuItems_[i]->SetSize(kMenuSize);
	}
	spriteCursor_ = Sprite::Create(TextureManager::Load("titleui/cursor.png"), {0.0f, 0.0f});
	spriteCursor_->SetSize({32.0f, 32.0f});

	spriteHint_ = Sprite::Create(TextureManager::Load("titleui/hint.png"), {(screenWidth - kHintSize.x) / 2.0f, kHintY});
	spriteHint_->SetSize(kHintSize);

	spriteControlsBack_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteControlsBack_->SetSize({screenWidth, screenHeight});
	spriteControlsBack_->SetColor({0.0f, 0.0f, 0.0f, 0.6f});
	spriteControls_ = Sprite::Create(TextureManager::Load("titleui/controls.png"), {(screenWidth - kControlsSize.x) / 2.0f, (screenHeight - kControlsSize.y) / 2.0f});
	spriteControls_->SetSize(kControlsSize);

	lastMousePosition_ = Input::GetInstance()->GetMousePosition();
	selected_ = kMenuStart;
	isControlsOpen_ = false;
	volumeMenu_ = new VolumeMenu();
	volumeMenu_->Initialize();
	timer_ = 0;

	// 初期状態を反映
	UpdateBackground();
	UpdateSprites();

	// フェードの生成と初期化
	fade_ = new Fade();
	fade_->Initialize();
	phase_ = Phase::kFadeIn;
	fade_->Start(Fade::Status::FadeIn, kFadeDuration);

	// タイトルの BGM（前のシーンの曲からなめらかに切り替える）
	SoundManager::GetInstance()->PlayBgm(Bgm::kTitle, kFadeDuration);
}

void TitleScene::CreateStageTiles() {
	const int32_t numCols = static_cast<int32_t>(mapChipField_->GetNumBlockHorizontal());
	const int32_t numRows = static_cast<int32_t>(mapChipField_->GetNumBlockVirtical());
	const MapChipField::IndexSet center = mapChipField_->GetMapChipIndexByPosition(playerPosition_);
	const int32_t radius = static_cast<int32_t>(kTileRadius);

	for (int32_t dy = -radius; dy <= radius; ++dy) {
		for (int32_t dx = -radius; dx <= radius; ++dx) {
			if (static_cast<float>(dx * dx + dy * dy) > kTileRadius * kTileRadius) {
				continue;
			}
			int32_t x = static_cast<int32_t>(center.x) + dx;
			int32_t y = static_cast<int32_t>(center.y) + dy;

			// マップの外と、床から離れた奥の壁は描かない（GameScene と同じく真っ暗にする）
			bool isInside = x >= 0 && y >= 0 && x < numCols && y < numRows;
			if (!isInside || caveTiles_->IsHiddenWall(x, y)) {
				continue;
			}
			bool isWall = mapChipField_->GetMapChipTypeByIndex(static_cast<uint32_t>(x), static_cast<uint32_t>(y)) == MapChipType::kBlock;

			// GetMapChipPositionByIndex と同じ並び（列 = X、上の行ほど奥 = +Z）
			Vector3 position = {static_cast<float>(x), 0.0f, static_cast<float>(numRows - 1 - y)};

			WorldTransform* tile = new WorldTransform();
			tile->Initialize();
			// GameScene と同じ選び方なので、ゲームが始まっても同じ見た目のまま
			tileModels_.push_back(isWall ? caveTiles_->GetWallModel(x, y) : caveTiles_->GetFloorModel(x, y));
			tile->rotation_ = {0.0f, caveTiles_->GetRotationY(x, y), 0.0f};
			position.y = CaveTiles::kTileY;
			tile->translation_ = position;
			tile->matWorld_ = calc::MakeAffineMatrix(tile->scale_, tile->rotation_, tile->translation_);
			tile->TransferMatrix();
			tiles_.push_back(tile);

			// 明るさ：自キャラから離れるほど暗く、奥の壁はさらに暗く（背景は動かないので最初に1回だけ決める）
			ObjectColor* color = new ObjectColor();
			color->Initialize();
			float distance = std::hypot(position.x - playerPosition_.x, position.z - playerPosition_.z);
			color->SetColor(CaveTiles::CalcTileColor(distance, isWall ? caveTiles_->GetWallDepth(x, y) : 0));
			tileColors_.push_back(color);
		}
	}
}

void TitleScene::Update() {
	// タイトルではいつも矢印のカーソル
	MouseCursor::GetInstance()->SetMode(MouseCursor::Mode::kPointer);

	if (fade_) {
		fade_->Update();
	}
	++timer_;

	UpdateBackground();

	switch (phase_) {
	case Phase::kFadeIn:
		if (fade_->IsFinished()) {
			fade_->Stop();
			phase_ = Phase::kMain;
		}
		break;

	case Phase::kMain:
		if (volumeMenu_->IsOpen()) {
			volumeMenu_->Update();
		} else if (isControlsOpen_) {
			UpdateControls();
		} else {
			UpdateMenu();
		}
		break;

	case Phase::kFadeOut:
		if (fade_->IsFinished()) {
			if (exitAfterFade_) {
				exitRequested_ = true;
			} else {
				finished_ = true;
			}
		}
		break;
	}

	UpdateSprites();
}

int32_t TitleScene::GetHoveredMenuItem() const {
	const Vector2& mouse = Input::GetInstance()->GetMousePosition();
	const float left = (static_cast<float>(WinApp::kWindowWidth) - kMenuSize.x) / 2.0f;
	for (int32_t i = 0; i < kNumMenuItems; ++i) {
		float top = kMenuY + kMenuSpacing * static_cast<float>(i);
		if (mouse.x >= left && mouse.x <= left + kMenuSize.x && mouse.y >= top && mouse.y <= top + kMenuSize.y) {
			return i;
		}
	}
	return -1;
}

void TitleScene::UpdateMenu() {
	// メニューが出きるまでは操作しない
	if (timer_ < kMenuAppearTime + kMenuFadeTime) {
		return;
	}
	Input* input = Input::GetInstance();

	const int32_t prevSelected = selected_;

	// キーで上下に選ぶ（端まで行ったら反対側へ）
	if (input->TriggerKey(DIK_W) || input->TriggerKey(DIK_UP)) {
		selected_ = (selected_ + kNumMenuItems - 1) % kNumMenuItems;
	}
	if (input->TriggerKey(DIK_S) || input->TriggerKey(DIK_DOWN)) {
		selected_ = (selected_ + 1) % kNumMenuItems;
	}

	// マウスを動かして項目に乗せたら、その項目を選ぶ（キー操作の邪魔をしないよう、動かしたときだけ）
	const Vector2& mouse = input->GetMousePosition();
	int32_t hovered = GetHoveredMenuItem();
	if (hovered >= 0 && (mouse.x != lastMousePosition_.x || mouse.y != lastMousePosition_.y)) {
		selected_ = hovered;
	}
	lastMousePosition_ = mouse;

	// 選ぶ項目が変わったらカーソルの音
	if (selected_ != prevSelected) {
		SoundManager::GetInstance()->PlaySe(Se::kCursor);
	}

	// 決定：SPACE / ENTER、または項目の上でクリック
	if (input->TriggerKey(DIK_SPACE) || input->TriggerKey(DIK_RETURN)) {
		Decide(static_cast<MenuItem>(selected_));
	} else if (hovered >= 0 && input->IsTriggerMouse(0)) {
		selected_ = hovered;
		Decide(static_cast<MenuItem>(hovered));
	}
}

void TitleScene::UpdateControls() {
	Input* input = Input::GetInstance();
	if (input->IsTriggerMouse(0) || input->TriggerKey(DIK_SPACE) || input->TriggerKey(DIK_RETURN) || input->TriggerKey(DIK_ESCAPE)) {
		isControlsOpen_ = false;
		SoundManager::GetInstance()->PlaySe(Se::kCursor);
	}
}

void TitleScene::Decide(MenuItem item) {
	SoundManager::GetInstance()->PlaySe(Se::kDecide);
	switch (item) {
	case kMenuStart:
		// フェードアウトしてゲームへ
		phase_ = Phase::kFadeOut;
		exitAfterFade_ = false;
		fade_->Start(Fade::Status::FadeOut, kFadeDuration);
		// 画面が暗くなるのに合わせて曲も消す
		SoundManager::GetInstance()->StopBgm(kFadeDuration);
		break;
	case kMenuControls:
		isControlsOpen_ = true;
		break;
	case kMenuVolume:
		volumeMenu_->Open();
		break;
	case kMenuExit:
		// フェードアウトしてゲームを終了
		phase_ = Phase::kFadeOut;
		exitAfterFade_ = true;
		fade_->Start(Fade::Status::FadeOut, kFadeDuration);
		// 画面が暗くなるのに合わせて曲も消す
		SoundManager::GetInstance()->StopBgm(kFadeDuration);
		break;
	default:
		break;
	}
}

void TitleScene::UpdateBackground() {
	skydome_->Update();

	// カメラ：自キャラの周りをゆっくり回りながら、斜め上から見下ろす
	cameraAngle_ += kCameraRotateSpeed;
	Vector3 target = {playerPosition_.x, playerPosition_.y + 0.3f, playerPosition_.z};
	camera_.translation_ = {target.x - std::sin(cameraAngle_) * kCameraDistance, target.y + kCameraHeight, target.z - std::cos(cameraAngle_) * kCameraDistance};
	// 注視点の方を向く（X: 見下ろす角度, Y: 水平方向の向き）
	camera_.rotation_ = {std::atan2(kCameraHeight, kCameraDistance), cameraAngle_, 0.0f};
	camera_.UpdateMatrix();

	// 自キャラ：カメラの方を向き、ゆっくり上下に揺れる
	const float kTwoPi = 2.0f * std::numbers::pi_v<float>;
	playerWorldTransform_.rotation_.y = cameraAngle_ + std::numbers::pi_v<float>;
	playerWorldTransform_.translation_.y = playerPosition_.y + std::sin(static_cast<float>(timer_) * kTwoPi / 120.0f) * 0.05f;
	playerWorldTransform_.matWorld_ = calc::MakeAffineMatrix(playerWorldTransform_.scale_, playerWorldTransform_.rotation_, playerWorldTransform_.translation_);
	playerWorldTransform_.TransferMatrix();

	// 杖：約4秒ごとに頭の上へ掲げる（魔法陣に力を込めるような動き）。それ以外は構えて少し揺れる
	// 角度は Player と同じ決まり（腕: + で前に上げる、杖: + で先が前に倒れる）
	int32_t cycle = timer_ % 240;
	float raise = cycle < 60 ? std::sin(static_cast<float>(cycle) / 60.0f * std::numbers::pi_v<float>) : 0.0f;
	float sway = std::sin(static_cast<float>(timer_) * 0.05f) * 0.04f;
	float rightArmAngle = 0.2f + sway + raise * 2.4f;
	float staffTilt = 0.1f + sway - raise * 0.1f;
	float leftArmAngle = 0.2f - sway + raise * 1.0f;
	Matrix4x4 rightArm = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {-rightArmAngle, 0.0f, 0.075f}, {0.16f, 0.12f, 0.0f}), playerWorldTransform_.matWorld_);
	rightArmWorldTransform_.matWorld_ = rightArm;
	rightArmWorldTransform_.TransferMatrix();
	staffWorldTransform_.matWorld_ = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {rightArmAngle + staffTilt, 0.0f, 0.0f}, {0.0f, -0.20f, 0.07f}), rightArm);
	staffWorldTransform_.TransferMatrix();
	leftArmWorldTransform_.matWorld_ = calc::Multiply(calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, {-leftArmAngle, 0.0f, -0.15f}, {-0.16f, 0.12f, 0.0f}), playerWorldTransform_.matWorld_);
	leftArmWorldTransform_.TransferMatrix();

	// 足元の炎の魔法陣：円周上から炎が立ちのぼる（円がゆっくり回って見えるよう、出す位置を回転させる）
	float circleAngle = static_cast<float>(timer_) * 0.03f;
	for (int i = 0; i < 3; ++i) {
		float angle = circleAngle + kTwoPi * static_cast<float>(i) / 3.0f + RandomRange(-0.2f, 0.2f);
		Vector3 position = {playerPosition_.x + std::cos(angle) * kMagicCircleRadius, -0.3f, playerPosition_.z + std::sin(angle) * kMagicCircleRadius};
		fireParticles_->Emit(position, {0.0f, RandomRange(0.03f, 0.06f), 0.0f}, 40, 0.35f, 0.05f);
	}

	// 周りに舞い上がる火の粉
	if (timer_ % 2 == 0) {
		Vector3 position = {playerPosition_.x + RandomRange(-kEmberArea, kEmberArea), RandomRange(-0.3f, 0.5f), playerPosition_.z + RandomRange(-kEmberArea, kEmberArea)};
		fireParticles_->Emit(position, {RandomRange(-0.01f, 0.01f), RandomRange(0.02f, 0.04f), RandomRange(-0.01f, 0.01f)}, 90, 0.2f, 0.05f);
	}

	fireParticles_->Update();
}

void TitleScene::UpdateSprites() {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);

	// ロゴ：フェードインしながら、ゆっくり上下に揺れる
	float logoAlpha = std::min(1.0f, static_cast<float>(timer_) / static_cast<float>(kLogoFadeTime));
	float logoOffset = std::sin(static_cast<float>(timer_) * 0.03f) * 4.0f;
	spriteLogo_->SetPosition({(screenWidth - kLogoSize.x) / 2.0f, kLogoY + logoOffset});
	spriteLogo_->SetColor({1.0f, 1.0f, 1.0f, logoAlpha});

	// メニュー
	float menuAlpha = std::clamp(static_cast<float>(timer_ - kMenuAppearTime) / static_cast<float>(kMenuFadeTime), 0.0f, 1.0f);
	for (int32_t i = 0; i < kNumMenuItems; ++i) {
		// 選択中は金色、それ以外は少し暗く
		Vector4 color = i == selected_ ? Vector4{1.0f, 0.85f, 0.35f, menuAlpha} : Vector4{0.75f, 0.72f, 0.68f, menuAlpha};
		spriteMenuItems_[i]->SetColor(color);
	}

	// 選択中の項目の下地と ▶（▶ は左右に小さく動く）
	float selectedY = kMenuY + kMenuSpacing * static_cast<float>(selected_);
	float barLeft = (screenWidth - kMenuSize.x) / 2.0f - 20.0f;
	spriteMenuBar_->SetPosition({barLeft, selectedY + 2.0f});
	spriteMenuBar_->SetColor({0.9f, 0.4f, 0.1f, 0.35f * menuAlpha});
	float cursorOffset = std::sin(static_cast<float>(timer_) * 0.15f) * 4.0f;
	spriteCursor_->SetPosition({barLeft + 10.0f + cursorOffset, selectedY + (kMenuSize.y - 32.0f) / 2.0f});
	spriteCursor_->SetColor({1.0f, 0.75f, 0.25f, menuAlpha});

	spriteHint_->SetColor({1.0f, 1.0f, 1.0f, menuAlpha});
}

void TitleScene::Draw() {
	// ---- 背景（3D） ----
	Model::PreDraw();
	skydome_->Draw(camera_);
	for (size_t i = 0; i < tiles_.size(); ++i) {
		tileModels_[i]->Draw(*tiles_[i], camera_, tileColors_[i]);
	}
	modelPlayer_->Draw(playerWorldTransform_, camera_);
	modelArm_->Draw(rightArmWorldTransform_, camera_);
	modelArm_->Draw(leftArmWorldTransform_, camera_);
	modelStaff_->Draw(staffWorldTransform_, camera_);
	fireParticles_->Draw();
	Model::PostDraw();

	// ---- 画面の表示（2D） ----
	Sprite::PreDraw();
	spriteLogo_->Draw();
	spriteMenuBar_->Draw();
	for (Sprite* item : spriteMenuItems_) {
		item->Draw();
	}
	spriteCursor_->Draw();
	spriteHint_->Draw();
	if (isControlsOpen_) {
		spriteControlsBack_->Draw();
		spriteControls_->Draw();
	}
	volumeMenu_->Draw();
	Sprite::PostDraw();

	// フェードの描画
	if (fade_) {
		fade_->Draw();
	}
}
