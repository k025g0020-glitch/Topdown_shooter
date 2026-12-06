#define NOMINMAX
#include "ClearScreen.h"
#include <algorithm>

using namespace KamataEngine;

ClearScreen::~ClearScreen() {
	delete spriteBackground_;
	delete spriteTitle_;
	delete spriteSubtitle_;
	delete spritePanel_;
	delete spritePrompt_;
	for (Sprite* sprite : spriteLabels_) {
		delete sprite;
	}
	delete spriteColon_;
	delete spriteUnit_;
}

void ClearScreen::Initialize() {
	const float screenWidth = static_cast<float>(WinApp::kWindowWidth);
	const float screenHeight = static_cast<float>(WinApp::kWindowHeight);

	// 画面全体を暗くする
	spriteBackground_ = Sprite::Create(0, {0.0f, 0.0f});
	spriteBackground_->SetSize({screenWidth, screenHeight});

	spriteTitle_ = Sprite::Create(TextureManager::Load("clear/title.png"), {(screenWidth - 800.0f) / 2.0f, kTitleY});
	spriteTitle_->SetSize({800.0f, 140.0f});

	spriteSubtitle_ = Sprite::Create(TextureManager::Load("clear/subtitle.png"), {(screenWidth - 640.0f) / 2.0f, kSubtitleY});
	spriteSubtitle_->SetSize({640.0f, 40.0f});

	// 成績の下地
	spritePanel_ = Sprite::Create(0, kPanelPosition);
	spritePanel_->SetSize(kPanelSize);

	spritePrompt_ = Sprite::Create(TextureManager::Load("clear/prompt.png"), {(screenWidth - 640.0f) / 2.0f, kPromptY});
	spritePrompt_->SetSize({640.0f, 40.0f});

	const char* labelTextures[kNumRows] = {"clear/label_time.png", "clear/label_level.png", "clear/label_kills.png"};
	for (uint32_t i = 0; i < kNumRows; ++i) {
		spriteLabels_[i] = Sprite::Create(TextureManager::Load(labelTextures[i]), {kLabelX, RowY(i)});
		spriteLabels_[i]->SetSize({260.0f, 52.0f});
	}

	// クリアタイム「分:秒」（右端をそろえる）
	const float timeY = RowY(kRowTime);
	seconds_.Initialize("clear/num_", 2, kDigitSize);
	seconds_.SetRightPosition({kValueRight, timeY});
	spriteColon_ = Sprite::Create(TextureManager::Load("clear/colon.png"), {kValueRight - kDigitSize.x * 2.0f - kColonSize.x, timeY});
	spriteColon_->SetSize(kColonSize);
	minutes_.Initialize("clear/num_", 2, kDigitSize);
	minutes_.SetRightPosition({kValueRight - kDigitSize.x * 2.0f - kColonSize.x, timeY});

	// 到達レベル
	level_.Initialize("clear/num_", 2, kDigitSize);
	level_.SetRightPosition({kValueRight, RowY(kRowLevel)});

	// 倒した敵「〇〇〇体」（「体」を右端に置き、その左に数字）
	const float killsY = RowY(kRowKills);
	spriteUnit_ = Sprite::Create(TextureManager::Load("clear/unit_kills.png"), {kValueRight - kUnitSize.x, killsY});
	spriteUnit_->SetSize(kUnitSize);
	kills_.Initialize("clear/num_", 3, kDigitSize);
	kills_.SetRightPosition({kValueRight - kUnitSize.x, killsY});
}

void ClearScreen::Open(int32_t playFrames, int32_t level, int32_t defeatCount) {
	// フレーム → 分・秒（99分59秒まで）
	int32_t totalSeconds = std::min(playFrames / 60, 99 * 60 + 59);
	minutes_.SetNumber(totalSeconds / 60);
	seconds_.SetNumber(totalSeconds % 60, 2);
	level_.SetNumber(level);
	kills_.SetNumber(defeatCount);

	isOpen_ = true;
	isConfirmed_ = false;
	timer_ = 0;
	Update();
}

float ClearScreen::RowY(uint32_t row) const { return kRowY + kRowSpacing * static_cast<float>(row); }

float ClearScreen::Progress(int32_t start, int32_t duration) const {
	return std::clamp(static_cast<float>(timer_ - start) / static_cast<float>(duration), 0.0f, 1.0f);
}

void ClearScreen::Update() {
	if (!isOpen_) {
		return;
	}
	++timer_;

	// 背景を暗く
	spriteBackground_->SetColor({0.0f, 0.0f, 0.0f, 0.65f * Progress(0, kBackgroundFadeTime)});

	// 「STAGE CLEAR」：上から降りてきて、最後はゆっくり止まる
	float t = Progress(kTitleStart, kTitleTime);
	float easeOut = 1.0f - (1.0f - t) * (1.0f - t);
	spriteTitle_->SetPosition({(static_cast<float>(WinApp::kWindowWidth) - 800.0f) / 2.0f, kTitleY + kTitleDropY * (1.0f - easeOut)});
	spriteTitle_->SetColor({1.0f, 1.0f, 1.0f, t});
	spriteSubtitle_->SetColor({1.0f, 1.0f, 1.0f, Progress(kTitleStart + kTitleTime, kRowFadeTime)});

	// 成績：1行ずつフェードイン
	spritePanel_->SetColor({0.08f, 0.06f, 0.05f, 0.75f * Progress(kRowStart - kRowFadeTime, kRowFadeTime)});
	std::array<float, kNumRows> rowAlpha = {};
	for (uint32_t i = 0; i < kNumRows; ++i) {
		rowAlpha[i] = Progress(kRowStart + kRowInterval * static_cast<int32_t>(i), kRowFadeTime);
		spriteLabels_[i]->SetColor({1.0f, 1.0f, 1.0f, rowAlpha[i]});
	}
	// 数字は金色
	const Vector4 gold = {1.0f, 0.85f, 0.35f, 1.0f};
	minutes_.SetColor({gold.x, gold.y, gold.z, rowAlpha[kRowTime]});
	seconds_.SetColor({gold.x, gold.y, gold.z, rowAlpha[kRowTime]});
	spriteColon_->SetColor({gold.x, gold.y, gold.z, rowAlpha[kRowTime]});
	level_.SetColor({gold.x, gold.y, gold.z, rowAlpha[kRowLevel]});
	kills_.SetColor({gold.x, gold.y, gold.z, rowAlpha[kRowKills]});
	spriteUnit_->SetColor({1.0f, 1.0f, 1.0f, rowAlpha[kRowKills]});

	// 案内の文字：ゆっくり点滅
	if (timer_ >= kPromptStart) {
		float blink = (timer_ - kPromptStart) % 60 < 40 ? 1.0f : 0.3f;
		spritePrompt_->SetColor({1.0f, 1.0f, 1.0f, blink});

		// クリックか SPACE でタイトルへ
		Input* input = Input::GetInstance();
		if (input->IsTriggerMouse(0) || input->TriggerKey(DIK_SPACE)) {
			isConfirmed_ = true;
		}
	} else {
		spritePrompt_->SetColor({1.0f, 1.0f, 1.0f, 0.0f});
	}
}

void ClearScreen::Draw() {
	if (!isOpen_) {
		return;
	}
	Sprite::PreDraw();
	spriteBackground_->Draw();
	spriteTitle_->Draw();
	spriteSubtitle_->Draw();
	spritePanel_->Draw();
	for (Sprite* label : spriteLabels_) {
		label->Draw();
	}
	minutes_.Draw();
	spriteColon_->Draw();
	seconds_.Draw();
	level_.Draw();
	kills_.Draw();
	spriteUnit_->Draw();
	spritePrompt_->Draw();
	Sprite::PostDraw();
}
