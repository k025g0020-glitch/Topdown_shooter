#pragma once
#include "KamataEngine.h"
#include <array>
#include <cstdint>
#include <vector>

// BGM の種類（同時に鳴らすのは1曲だけ。切り替えるときは前の曲をフェードアウトさせる）
enum class Bgm {
	kTitle,    // タイトル：深淵
	kStage,    // ステージ：Truth in the Dark Tunnel
	kBoss,     // ボス戦：Remain The Terror
	kGameOver, // やられた後：絶望の淵
	kCount,
	kNone = kCount, // 何も流さない
};

// 効果音の種類
enum class Se {
	// 自キャラ
	kFireballShot, // E 火炎球を撃つ
	kExplosion,    // 火炎球の爆発
	kFireCircle,   // R 炎の円
	kFlameEnd,     // Q 火炎放射を止めたときの余韻
	kCast,         // 振りかぶって魔力をためる
	kHit,          // 通常弾が敵に当たる
	kPlayerHurt,   // 自キャラがダメージを受ける
	// 敵・ボス
	kEnemyVoice,   // 骸骨・魔術師が自キャラに気づく
	kSlime,        // スライムが気づく・やられる
	kBoneBreak,    // 骸骨・魔術師がやられる
	kEnemyShot,    // 敵が弾を撃つ
	kBossRoar,     // ボスが目を覚まして吠える
	kRumble,       // ボスの叩きつけ・壁への激突
	kBossCollapse, // ボスが倒れて沈む
	// ステージ・演出
	kDoor,         // ボス部屋の扉がせり上がる
	kHeartbeat,    // 自キャラがやられる
	kDread,        // 「力尽きた…」の文字
	// メニュー
	kCursor,       // カーソル移動
	kDecide,       // 決定
	kLevelUp,      // レベルアップ・クリア
	kCount,
};

// ループで鳴らし続ける音
enum class Loop {
	kFlame, // Q 火炎放射
	kCave,  // 洞窟の環境音（水のしたたる音）
	kCount,
};

// 音量の種類（設定画面で変えられる）
enum class VolumeType {
	kMaster, // 全体
	kBgm,    // BGM（洞窟の環境音も含む）
	kSe,     // 効果音（火炎放射のループも含む）
	kCount,
};

// 音の読み込みと再生をまとめて管理する（どこからでも GetInstance() で使う）
class SoundManager {
public:
	static SoundManager* GetInstance();

	// すべての音を読み込む（エンジンの初期化の後に1回だけ呼ぶ）
	void Initialize();
	// フェードと連続再生の制限を進める（毎フレーム呼ぶ）
	void Update();

	// BGM を切り替える（同じ曲なら何もしない）
	// fadeSeconds: 前の曲が消える・次の曲が大きくなるまでの時間<秒>
	void PlayBgm(Bgm bgm, float fadeSeconds = 1.0f);
	// BGM を止める
	void StopBgm(float fadeSeconds = 1.0f);

	// 効果音を鳴らす（volumeRate: 基本の音量に掛ける倍率）
	// 同じ音を短い間に何度も鳴らすとうるさいので、種類ごとに決めた間隔より短いときは鳴らさない
	void PlaySe(Se se, float volumeRate = 1.0f);

	// ループ音を鳴らし始める（もう鳴っていれば何もしない）
	void StartLoop(Loop loop, float fadeSeconds = 0.0f);
	// ループ音を止める
	void StopLoop(Loop loop, float fadeSeconds = 0.0f);
	bool IsLoopPlaying(Loop loop) const { return loops_[static_cast<size_t>(loop)].voice != kNoVoice; }

	// すべての音を止める
	void StopAll();

	// ---- 音量の設定 ----
	// 音量の段階（0 ～ kMaxVolumeLevel）
	static inline const int32_t kMaxVolumeLevel = 10;
	int32_t GetVolumeLevel(VolumeType type) const { return volumeLevels_[static_cast<size_t>(type)]; }
	// 音量の段階を変える。鳴っている BGM・ループ音にもすぐ反映する
	void SetVolumeLevel(VolumeType type, int32_t level);
	// 設定をファイルに保存する／読み込む（次に起動したときも同じ音量にする）
	void SaveSettings() const;
	void LoadSettings();

private:
	SoundManager() = default;
	~SoundManager() = default;
	SoundManager(const SoundManager&) = delete;
	SoundManager& operator=(const SoundManager&) = delete;

	static inline const uint32_t kNoVoice = UINT32_MAX;
	static inline const float kFps = 60.0f;

	// 音量をだんだん変える音（BGM・ループ音）
	struct Channel {
		uint32_t voice = kNoVoice;
		float volume = 0.0f;    // 今の音量
		float target = 0.0f;    // 目標の音量
		float step = 0.0f;      // 1フレームで変わる量
		bool stopAtZero = false; // 音量が 0 になったら止める
		float baseVolume = 1.0f; // 音ごとの基本の音量（表の値）
		VolumeType type = VolumeType::kBgm; // どの音量設定に従うか
	};
	// volume・target はフェードの割合（0 ～ 1）。実際の音量は 割合 × 基本の音量 × 設定の音量
	void ApplyVolume(const Channel& channel);
	// 設定の音量の倍率（全体 × 種類）
	float GetVolumeScale(VolumeType type) const;
	// 段階 → 倍率。耳で感じる大きさに近づけるため2乗する（5 で 25%）
	static float LevelToScale(int32_t level);
	static inline const char* kSettingsFile = "sound_settings.txt";
	// 最初の音量の段階（全体・BGM・効果音）
	static inline const int32_t kDefaultVolumeLevels[] = {8, 9, 9};
	// 音量を目標へ近づける。止まったら true
	bool UpdateChannel(Channel& channel);
	// フェードを始める
	void FadeChannel(Channel& channel, float target, float fadeSeconds, bool stopAtZero);

	KamataEngine::Audio* audio_ = nullptr;
	bool isInitialized_ = false;

	std::array<uint32_t, static_cast<size_t>(Bgm::kCount)> bgmHandles_{};
	std::array<uint32_t, static_cast<size_t>(Se::kCount)> seHandles_{};
	std::array<uint32_t, static_cast<size_t>(Loop::kCount)> loopHandles_{};

	// BGM
	Bgm currentBgm_ = Bgm::kNone;
	Channel bgm_;
	std::vector<Channel> fadingBgms_; // フェードアウト中の前の曲

	// ループ音
	std::array<Channel, static_cast<size_t>(Loop::kCount)> loops_{};

	// 効果音を最後に鳴らしてからのフレーム数
	std::array<int32_t, static_cast<size_t>(Se::kCount)> seCooldowns_{};

	// 音量の段階
	std::array<int32_t, static_cast<size_t>(VolumeType::kCount)> volumeLevels_{};
};
