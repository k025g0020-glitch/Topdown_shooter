#pragma once
#include "EnemyDeathEffect.h"
#include "KamataEngine.h"
#include <functional>
#include <list>
#include <memory>
#include <vector>

// 敵が倒れる演出
// 倒された瞬間の敵のモデル（胴体・手足などの部品）をそのまま受け取り、種類ごとの動きで倒れさせる
//   骸骨の戦士：骨がバラバラに崩れて床に散らばる
//   闇の魔術師：ローブがくしゃっと崩れ落ち、魔法の玉が浮き上がってはじける
//   スライム  ：縦にのびてから、ぺしゃっと弾けて水たまりになる
//   ボス      ：震えながら光り、後ろへ倒れて地面を揺らし、沈んでいく
class EnemyCorpse {
public:
	// 倒れ方の種類
	enum class Kind {
		kSkeleton,
		kMage,
		kSlime,
		kBoss,
	};

	// 部品の役割
	enum class PieceRole {
		kBody, // 胴体
		kLimb, // 手足・裾など
		kOrb,  // 魔法の玉（体とは別に飛んでいき、明るく光る）
	};

	// 部品1つ分（倒された瞬間のワールド行列を渡す）
	struct Piece {
		KamataEngine::Model* model = nullptr;
		KamataEngine::Matrix4x4 matWorld;
		PieceRole role = PieceRole::kBody;
	};

	// 倒れる演出の設定（Enemy::MakeCorpseSetup で作る）
	struct Setup {
		Kind kind = Kind::kSkeleton;
		std::vector<Piece> pieces;
		KamataEngine::Vector3 center = {};         // 足元の中心
		float scale = 1.0f;                        // 敵の大きさ
		float rotationY = 0.0f;                    // 敵の向き
		KamataEngine::Vector3 knockDirection = {}; // 吹き飛ぶ向き（自キャラから敵への向き、XZ平面の単位ベクトル）
		KamataEngine::Vector4 color = {1.0f, 1.0f, 1.0f, 1.0f}; // 敵の色（通常は白）
	};

	// 画面を揺らす処理（GameScene がカメラを揺らす）
	using ShakeCallback = std::function<void(float power, int32_t frames)>;

	// particleModels: 倒れるときに出るパーティクルのモデル（土煙・骨のかけら・玉）
	void Initialize(const Setup& setup, KamataEngine::Camera* camera, const EnemyDeathEffect::Models& particleModels, ShakeCallback shake);
	void Update();
	void Draw();

	bool IsFinished() const { return isFinished_; }

private:
	// 部品1つ分の動き
	struct PieceState {
		KamataEngine::Model* model = nullptr;
		PieceRole role = PieceRole::kBody;
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::Matrix4x4 orientation;   // 回転と大きさ（位置を除いた行列）
		KamataEngine::Vector3 position = {};   // 位置
		KamataEngine::Vector3 velocity = {};   // 速度
		KamataEngine::Vector3 angularVelocity = {}; // 回転速度
		float floorOffset = 0.0f;              // 床に着いたときの、部品の原点の床からの高さ
		float shrink = 1.0f;                   // 部品の大きさの倍率
		KamataEngine::Vector3 tipAxis = {};    // 倒れ込む回転軸（ワールド）
		float tipRemaining = 0.0f;             // 倒れ込む残りの角度<ラジアン>
		bool useGlobal = true;                 // 全体の動き（つぶれる・倒れる）を受けるか
		bool resting = false;                  // 床で止まったか
		bool visible = true;
	};

	// 種類ごとの動き
	void InitializeSkeleton();
	void InitializeMage();
	void UpdateSkeleton();
	void UpdateMage();
	void UpdateSlime();
	void UpdateBoss();

	// 重力で落ちて床で弾む
	void StepPhysics(PieceState& piece, float gravity, float bounce);
	// 破片を飛び散らせる（color: 色, size: 大きさ, speed: 速さ）
	void Burst(const KamataEngine::Vector3& position, const KamataEngine::Vector4& color, float size, float speed);
	// 全体の動き global をかけて、部品の行列を確定する
	void ApplyMatrices(const KamataEngine::Matrix4x4& global);
	// 体の色を設定（brightness: 明るさの倍率）
	void SetBodyColor(const KamataEngine::Vector4& color, float brightness);
	// 足元の中心を基準にした「つぶす・回す」行列
	KamataEngine::Matrix4x4 MakeSquashMatrix(float scaleXZ, float scaleY, float spin) const;

	Setup setup_;
	std::list<PieceState> pieces_; // WorldTransform をコピーしないよう、その場で作る list にする
	KamataEngine::Camera* camera_ = nullptr;
	EnemyDeathEffect::Models particleModels_;
	ShakeCallback shake_;
	std::list<std::unique_ptr<EnemyDeathEffect>> bursts_;

	KamataEngine::ObjectColor bodyColor_;
	KamataEngine::ObjectColor glowColor_;

	int32_t frame_ = 0;
	int32_t duration_ = 60;
	bool isFinished_ = false;

	// 床の高さ（敵の足元）
	static inline const float kFloorY = -0.4f;
	// 倒された瞬間に白く光る時間<フレーム>
	static inline const int32_t kFlashTime = 5;
	static inline const KamataEngine::Vector4 kFlashColor = {2.5f, 2.5f, 2.5f, 1.0f};
	static inline const KamataEngine::Vector4 kRedFlashColor = {2.2f, 0.5f, 0.4f, 1.0f};

	// 破片の色
	static inline const KamataEngine::Vector4 kBoneColor = {0.95f, 0.92f, 0.82f, 1.0f};
	static inline const KamataEngine::Vector4 kMagicColor = {0.75f, 0.35f, 1.0f, 1.0f};
	static inline const KamataEngine::Vector4 kSlimeColor = {0.45f, 1.0f, 0.45f, 1.0f};
	static inline const KamataEngine::Vector4 kFireColor = {1.0f, 0.5f, 0.1f, 1.0f};

	// ---- 骸骨の戦士 ----
	static inline const int32_t kSkeletonDuration = 85;  // 全体の長さ<フレーム>
	static inline const int32_t kSkeletonSinkStart = 55; // ここから床に沈んでいく
	static inline const float kSkeletonGravity = 0.012f;
	static inline const float kSkeletonKnockSpeed = 0.022f; // 倒された向きへ飛ぶ速さ
	static inline const float kSkeletonTipAngle = 1.5f;     // 胴体が倒れ込む角度<ラジアン>
	static inline const float kSkeletonTipSpeed = 0.09f;    // 胴体が倒れ込む速さ<ラジアン/フレーム>

	// ---- 闇の魔術師 ----
	static inline const int32_t kMageDuration = 62;
	static inline const int32_t kMageCollapseTime = 42;  // ローブが崩れ落ちるまで
	static inline const int32_t kMageOrbBurstTime = 30;  // 玉がはじけるまで

	// ---- スライム ----
	static inline const int32_t kSlimeDuration = 55;
	static inline const int32_t kSlimeStretchTime = 6;   // 縦にのびる
	static inline const int32_t kSlimeSplatTime = 14;    // ぺしゃっとつぶれ終わる
	static inline const int32_t kSlimeShrinkStart = 32;  // 水たまりが小さくなり始める

	// ---- ボス ----
	static inline const int32_t kBossDuration = 210;
	static inline const int32_t kBossShakeTime = 100;    // 震えながら光る
	static inline const int32_t kBossFallTime = 40;      // 後ろへ倒れるのにかかる時間
	static inline const float kBossFallAngle = 1.45f;    // 倒れる角度<ラジアン>
};
