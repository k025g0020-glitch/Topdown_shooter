#define NOMINMAX
#include "SkillHud.h"
#include "Player.h"
#include <algorithm>
#include <string>

using namespace KamataEngine;

namespace {
// スキルごとの画像の名前と色（Q:火炎放射, E:火炎球, R:炎の円）
struct IconStyle {
	const char* name;
	const char* key;
	Vector4 color;
};
const IconStyle kStyles[] = {
    {"flamethrower", "q", {1.0f, 0.55f, 0.12f, 1.0f}},
    {"fireball", "e", {0.92f, 0.2f, 0.1f, 1.0f}},
    {"firering", "r", {1.0f, 0.8f, 0.2f, 1.0f}},
};
} // namespace

SkillHud::~SkillHud() {
	for (Icon& icon : icons_) {
		delete icon.frame;
		delete icon.picture;
		delete icon.cooldown;
		delete icon.key;
		delete icon.name;
		delete icon.seconds;
	}
}

void SkillHud::Initialize() {
	// 画面下中央に横並び（スキル名の下を画面下にそろえる）
	float totalWidth = kIconSize * kNumIcons + kIconSpacing * (kNumIcons - 1);
	float startX = (static_cast<float>(WinApp::kWindowWidth) - totalWidth) / 2.0f;
	float y = static_cast<float>(WinApp::kWindowHeight) - kBottomMargin - kNameSize.y - kNameGap - kIconSize;

	for (uint32_t i = 0; i < kNumIcons; ++i) {
		Icon& icon = icons_[i];
		const IconStyle& style = kStyles[i];
		const std::string folder = "skillhud/";
		icon.position = {startX + (kIconSize + kIconSpacing) * static_cast<float>(i), y};
		icon.color = style.color;

		icon.frame = Sprite::Create(0, {icon.position.x - kBorder, icon.position.y - kBorder});
		icon.frame->SetSize({kIconSize + kBorder * 2.0f, kIconSize + kBorder * 2.0f});
		icon.frame->SetColor(icon.color);

		icon.picture = Sprite::Create(TextureManager::Load(folder + "icon_" + style.name + ".png"), icon.position);
		icon.picture->SetSize({kIconSize, kIconSize});

		icon.cooldown = Sprite::Create(0, icon.position);
		icon.cooldown->SetSize({kIconSize, 0.0f});
		icon.cooldown->SetColor({0.0f, 0.0f, 0.0f, 0.65f});

		// キーの札は左上の角に半分はみ出して重ねる
		icon.key = Sprite::Create(TextureManager::Load(folder + "key_" + style.key + ".png"),
		    {icon.position.x - kKeySize * 0.4f, icon.position.y - kKeySize * 0.4f});
		icon.key->SetSize({kKeySize, kKeySize});

		icon.name = Sprite::Create(TextureManager::Load(folder + "name_" + style.name + ".png"),
		    {icon.position.x + (kIconSize - kNameSize.x) / 2.0f, icon.position.y + kIconSize + kNameGap});
		icon.name->SetSize(kNameSize);

		icon.seconds = new NumberSprite();
		icon.seconds->Initialize(folder + "num_", 2, kDigitSize);
	}
}

void SkillHud::Update(const Player& player) {
	for (uint32_t i = 0; i < kNumIcons; ++i) {
		Icon& icon = icons_[i];
		Player::SkillId skill = static_cast<Player::SkillId>(i);
		bool hasMp = player.HasEnoughMp(skill);
		bool active = skill == Player::kSkillFlamethrower && player.IsChanneling();

		// クールダウンの残り割合だけ上から覆い、残り秒数（切り上げ）を出す
		float ratio = player.GetSkillCooldownRatio(skill);
		icon.cooldown->SetSize({kIconSize, kIconSize * ratio});
		int32_t remaining = player.GetSkillCooldownRemaining(skill);
		bool coolingDown = remaining > 0;
		icon.showSeconds = coolingDown;
		if (coolingDown) {
			int32_t seconds = (remaining + 59) / 60;
			icon.seconds->SetNumber(seconds);
			// 絵の中央に置く（右寄せの関数なので、幅の半分だけ右を指定する）
			icon.seconds->SetRightPosition({icon.position.x + (kIconSize + icon.seconds->GetWidth()) / 2.0f, icon.position.y + (kIconSize - kDigitSize.y) / 2.0f});
		}
		// 使えるようになった瞬間に枠を光らせる
		if (icon.wasCoolingDown && !coolingDown) {
			icon.readyFlashTimer = kReadyFlashTime;
		}
		icon.wasCoolingDown = coolingDown;
		if (icon.readyFlashTimer > 0) {
			--icon.readyFlashTimer;
		}
		float flash = static_cast<float>(icon.readyFlashTimer) / static_cast<float>(kReadyFlashTime);

		// 絵の色：MP不足なら暗く、使用中なら明るく
		Vector4 pictureColor = {1.0f, 1.0f, 1.0f, 1.0f};
		if (!hasMp) {
			pictureColor = {0.35f, 0.35f, 0.5f, 1.0f};
		} else if (active) {
			pictureColor = {1.3f, 1.3f, 1.1f, 1.0f};
		}
		icon.picture->SetColor(pictureColor);

		// 枠の色：スキルの色。MP不足なら青く、使用中や使えるようになった瞬間は白っぽく光る
		Vector4 frameColor = icon.color;
		if (!hasMp) {
			frameColor = {0.25f, 0.35f, 0.75f, 1.0f};
		} else if (coolingDown) {
			frameColor = {icon.color.x * 0.5f, icon.color.y * 0.5f, icon.color.z * 0.5f, 1.0f};
		}
		float white = std::max(flash, active ? 0.5f : 0.0f);
		frameColor = {frameColor.x + (1.0f - frameColor.x) * white, frameColor.y + (1.0f - frameColor.y) * white,
		    frameColor.z + (1.0f - frameColor.z) * white, 1.0f};
		icon.frame->SetColor(frameColor);
	}
}

void SkillHud::Draw() {
	Sprite::PreDraw();
	for (Icon& icon : icons_) {
		icon.frame->Draw();
		icon.picture->Draw();
		icon.cooldown->Draw();
		if (icon.showSeconds) {
			icon.seconds->Draw();
		}
		icon.key->Draw();
		icon.name->Draw();
	}
	Sprite::PostDraw();
}
