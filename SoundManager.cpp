#include "SoundManager.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iterator>

using namespace KamataEngine;

namespace {

// ---- 音のファイル（Resources/sound/ の中）と基本の音量 ----
struct BgmInfo {
	const char* file;
	float volume;
};
const BgmInfo kBgmInfo[] = {
    {"sound/bgm_title.wav", 0.45f},
    {"sound/bgm_stage.wav", 0.40f},
    {"sound/bgm_boss.wav", 0.45f},
    {"sound/bgm_gameover.wav", 0.45f},
};

struct SeInfo {
	const char* file;
	float volume;
	int32_t interval; // 同じ音を次に鳴らせるまでの間隔<フレーム>
};
const SeInfo kSeInfo[] = {
    {"sound/se_fireball_shot.wav", 0.70f, 4},  // kFireballShot
    {"sound/se_explosion.wav", 0.80f, 4},      // kExplosion
    {"sound/se_fire_circle.wav", 0.75f, 10},   // kFireCircle
    {"sound/se_flame_end.wav", 0.45f, 10},     // kFlameEnd
    {"sound/se_cast.wav", 0.35f, 10},          // kCast
    {"sound/se_hit.wav", 0.25f, 5},            // kHit
    {"sound/se_hit.wav", 0.60f, 10},           // kPlayerHurt
    {"sound/se_zombie.wav", 0.45f, 45},        // kEnemyVoice
    {"sound/se_slime.wav", 0.40f, 8},          // kSlime
    {"sound/se_bone_break.wav", 0.55f, 5},     // kBoneBreak
    {"sound/se_fireball_shot.wav", 0.25f, 8},  // kEnemyShot
    {"sound/se_boss_roar.wav", 0.90f, 30},     // kBossRoar
    {"sound/se_rumble.wav", 0.70f, 8},         // kRumble
    {"sound/se_boss_collapse.wav", 0.85f, 60}, // kBossCollapse
    {"sound/se_door.wav", 0.70f, 30},          // kDoor
    {"sound/se_heartbeat.wav", 0.85f, 60},     // kHeartbeat
    {"sound/se_dread.wav", 0.70f, 60},         // kDread
    {"sound/se_cursor.wav", 0.50f, 2},         // kCursor
    {"sound/se_decide.wav", 0.55f, 5},         // kDecide
    {"sound/se_levelup.wav", 0.55f, 10},       // kLevelUp
};
static_assert(std::size(kSeInfo) == static_cast<size_t>(Se::kCount), "効果音の数と表の数が合っていない");

const BgmInfo kLoopInfo[] = {
    {"sound/se_flame_loop.wav", 0.45f}, // kFlame
    {"sound/amb_cave.wav", 0.55f},      // kCave
};

} // namespace

SoundManager* SoundManager::GetInstance() {
	static SoundManager instance;
	return &instance;
}

void SoundManager::Initialize() {
	if (isInitialized_) {
		return;
	}
	isInitialized_ = true;
	audio_ = Audio::GetInstance();

	for (size_t i = 0; i < bgmHandles_.size(); ++i) {
		bgmHandles_[i] = audio_->LoadWave(kBgmInfo[i].file);
	}
	for (size_t i = 0; i < seHandles_.size(); ++i) {
		seHandles_[i] = audio_->LoadWave(kSeInfo[i].file);
	}
	for (size_t i = 0; i < loopHandles_.size(); ++i) {
		loopHandles_[i] = audio_->LoadWave(kLoopInfo[i].file);
	}
	seCooldowns_.fill(0);

	// 音量：最初の値にしてから、保存してある設定があれば読み込む
	for (size_t i = 0; i < volumeLevels_.size(); ++i) {
		volumeLevels_[i] = kDefaultVolumeLevels[i];
	}
	LoadSettings();
}

void SoundManager::Update() {
	if (!audio_) {
		return;
	}
	UpdateChannel(bgm_);
	// フェードアウトし終わった前の曲を消す
	std::erase_if(fadingBgms_, [this](Channel& channel) { return UpdateChannel(channel); });
	for (Channel& loop : loops_) {
		UpdateChannel(loop);
	}
	for (int32_t& cooldown : seCooldowns_) {
		if (cooldown > 0) {
			--cooldown;
		}
	}
}

float SoundManager::LevelToScale(int32_t level) {
	float t = static_cast<float>(std::clamp(level, 0, kMaxVolumeLevel)) / static_cast<float>(kMaxVolumeLevel);
	return t * t;
}

float SoundManager::GetVolumeScale(VolumeType type) const {
	return LevelToScale(GetVolumeLevel(VolumeType::kMaster)) * LevelToScale(GetVolumeLevel(type));
}

void SoundManager::ApplyVolume(const Channel& channel) {
	if (channel.voice == kNoVoice) {
		return;
	}
	audio_->SetVolume(channel.voice, channel.volume * channel.baseVolume * GetVolumeScale(channel.type));
}

bool SoundManager::UpdateChannel(Channel& channel) {
	if (channel.voice == kNoVoice) {
		return true;
	}
	if (channel.volume == channel.target) {
		return false;
	}
	// 目標の割合へ一定の速さで近づける
	if (channel.volume < channel.target) {
		channel.volume = (std::min)(channel.target, channel.volume + channel.step);
	} else {
		channel.volume = (std::max)(channel.target, channel.volume - channel.step);
	}
	if (channel.stopAtZero && channel.volume <= 0.0f) {
		audio_->StopWave(channel.voice);
		channel.voice = kNoVoice;
		return true;
	}
	ApplyVolume(channel);
	return false;
}

void SoundManager::FadeChannel(Channel& channel, float target, float fadeSeconds, bool stopAtZero) {
	channel.target = target;
	channel.stopAtZero = stopAtZero;
	float frames = (std::max)(1.0f, fadeSeconds * kFps);
	channel.step = (std::max)(0.0001f, std::abs(target - channel.volume) / frames);
	// フェードしないときはすぐに反映する
	if (fadeSeconds <= 0.0f) {
		channel.volume = target;
		if (stopAtZero && target <= 0.0f) {
			audio_->StopWave(channel.voice);
			channel.voice = kNoVoice;
		} else {
			ApplyVolume(channel);
		}
	}
}

void SoundManager::PlayBgm(Bgm bgm, float fadeSeconds) {
	if (!audio_ || bgm == currentBgm_) {
		return;
	}
	// 今の曲はフェードアウトさせる
	StopBgm(fadeSeconds);
	currentBgm_ = bgm;
	if (bgm == Bgm::kNone) {
		return;
	}
	bgm_ = Channel{};
	bgm_.baseVolume = kBgmInfo[static_cast<size_t>(bgm)].volume;
	bgm_.type = VolumeType::kBgm;
	bgm_.volume = fadeSeconds > 0.0f ? 0.0f : 1.0f;
	bgm_.voice = audio_->PlayWave(bgmHandles_[static_cast<size_t>(bgm)], true, bgm_.volume * bgm_.baseVolume * GetVolumeScale(bgm_.type));
	FadeChannel(bgm_, 1.0f, fadeSeconds, false);
}

void SoundManager::StopBgm(float fadeSeconds) {
	if (!audio_) {
		return;
	}
	currentBgm_ = Bgm::kNone;
	if (bgm_.voice == kNoVoice) {
		return;
	}
	FadeChannel(bgm_, 0.0f, fadeSeconds, true);
	if (bgm_.voice != kNoVoice) {
		fadingBgms_.push_back(bgm_);
	}
	bgm_ = Channel{};
}

void SoundManager::PlaySe(Se se, float volumeRate) {
	if (!audio_) {
		return;
	}
	size_t index = static_cast<size_t>(se);
	if (seCooldowns_[index] > 0) {
		return;
	}
	float volume = kSeInfo[index].volume * volumeRate * GetVolumeScale(VolumeType::kSe);
	// 聞こえないほど小さいときは鳴らさない
	if (volume <= 0.001f) {
		return;
	}
	seCooldowns_[index] = kSeInfo[index].interval;
	audio_->PlayWave(seHandles_[index], false, volume);
}

void SoundManager::StartLoop(Loop loop, float fadeSeconds) {
	if (!audio_) {
		return;
	}
	Channel& channel = loops_[static_cast<size_t>(loop)];
	if (channel.voice != kNoVoice) {
		// フェードアウト中なら戻す
		FadeChannel(channel, 1.0f, fadeSeconds, false);
		return;
	}
	channel = Channel{};
	channel.baseVolume = kLoopInfo[static_cast<size_t>(loop)].volume;
	// 火炎放射は効果音、洞窟の環境音は BGM の音量に従う
	channel.type = loop == Loop::kFlame ? VolumeType::kSe : VolumeType::kBgm;
	channel.volume = fadeSeconds > 0.0f ? 0.0f : 1.0f;
	channel.voice = audio_->PlayWave(loopHandles_[static_cast<size_t>(loop)], true, channel.volume * channel.baseVolume * GetVolumeScale(channel.type));
	FadeChannel(channel, 1.0f, fadeSeconds, false);
}

void SoundManager::StopLoop(Loop loop, float fadeSeconds) {
	if (!audio_) {
		return;
	}
	Channel& channel = loops_[static_cast<size_t>(loop)];
	if (channel.voice == kNoVoice) {
		return;
	}
	FadeChannel(channel, 0.0f, fadeSeconds, true);
}

void SoundManager::StopAll() {
	if (!audio_) {
		return;
	}
	StopBgm(0.0f);
	for (Channel& channel : fadingBgms_) {
		if (channel.voice != kNoVoice) {
			audio_->StopWave(channel.voice);
		}
	}
	fadingBgms_.clear();
	for (size_t i = 0; i < loops_.size(); ++i) {
		StopLoop(static_cast<Loop>(i), 0.0f);
	}
}

void SoundManager::SetVolumeLevel(VolumeType type, int32_t level) {
	volumeLevels_[static_cast<size_t>(type)] = std::clamp(level, 0, kMaxVolumeLevel);
	if (!audio_) {
		return;
	}
	// 鳴っている音にすぐ反映する
	ApplyVolume(bgm_);
	for (const Channel& channel : fadingBgms_) {
		ApplyVolume(channel);
	}
	for (const Channel& channel : loops_) {
		ApplyVolume(channel);
	}
}

void SoundManager::SaveSettings() const {
	// 1行に1つ、全体・BGM・効果音の順に段階を書く
	std::ofstream file(kSettingsFile);
	if (!file) {
		return;
	}
	for (int32_t level : volumeLevels_) {
		file << level << "\n";
	}
}

void SoundManager::LoadSettings() {
	std::ifstream file(kSettingsFile);
	if (!file) {
		return; // まだ保存していなければ最初の値のまま
	}
	for (int32_t& level : volumeLevels_) {
		int32_t value = 0;
		if (!(file >> value)) {
			break;
		}
		level = std::clamp(value, 0, kMaxVolumeLevel);
	}
}
