#pragma once
#include "KamataEngine.h"
#include <cstdint>
#include <memory>

class MapChipField;

// 炎の見た目用パーティクル
// 毎フレーム new/delete しないよう、あらかじめ確保した粒を使い回す（プール方式）
class FireParticles {
public:
	// maxParticles: 同時に出せる粒の数（細かい火の粉をたくさん出す所では多めにする）
	void Initialize(KamataEngine::Model* model, KamataEngine::Camera* camera, MapChipField* mapChipField, uint32_t maxParticles = kDefaultMaxParticles);

	static inline const uint32_t kDefaultMaxParticles = 512;

	// 粒を1つ出す
	// position: 出す位置, velocity: 初速, life: 寿命<フレーム>, startScale/endScale: 出現時と消える時の大きさ
	void Emit(const KamataEngine::Vector3& position, const KamataEngine::Vector3& velocity, int32_t life, float startScale, float endScale);

	void Update();
	void Draw();

	// 炎の舌のモデル（根元が原点で +Y 向きに長さ 1）として描く
	// 粒を転がすかわりに、炎の先を飛ぶ向き（＋少し上）へ向け、縦長に伸ばして根元から先へ色が変わる炎に見せる
	void SetFlameShape(bool flameShape) { flameShape_ = flameShape; }

private:
	struct Particle;
	// 粒の大きさ・向き・色を今の寿命に合わせて決め、行列を転送する
	void UpdateAppearance(Particle& particle);

	struct Particle {
		KamataEngine::WorldTransform worldTransform;
		KamataEngine::ObjectColor objectColor;
		KamataEngine::Vector3 velocity;
		KamataEngine::Vector3 angularSpeed;
		int32_t life = 0;
		int32_t maxLife = 0;
		float startScale = 1.0f;
		float endScale = 1.0f;
		bool isActive = false;
	};

	// WorldTransform をコピーしないよう、配列をまとめて確保する
	std::unique_ptr<Particle[]> particles_;
	uint32_t maxParticles_ = 0;
	// 次に探し始める位置
	uint32_t nextIndex_ = 0;

	// 速度の減衰率と、熱で上に昇る加速度
	static inline const float kDrag = 0.95f;
	static inline const float kRise = 0.004f;

	KamataEngine::Model* model_ = nullptr;
	KamataEngine::Camera* camera_ = nullptr;
	MapChipField* mapChipField_ = nullptr;

	// ---- 炎の舌として描くとき ----
	// 炎の舌の行列（dir: 先の向き, spin: 向きを軸にした回転, width/height: 太さと長さ, position: 粒の中心）
	static KamataEngine::Matrix4x4 MakeFlameMatrix(const KamataEngine::Vector3& dir, float spin, float width, float height, const KamataEngine::Vector3& position);
	bool flameShape_ = false;
	static inline const float kFlameWidth = 0.8f;     // 大きさ 1 のときの太さ
	static inline const float kFlameHeight = 1.3f;    // 大きさ 1 のときの長さ
	static inline const float kFlameUpBias = 0.04f;   // 炎の先を上へ向ける強さ（止まっている炎はまっすぐ上を向く）
	static inline const float kFlameBaseShift = 0.4f; // 粒の中心が炎のどこに来るか（根元からの割合）
	static inline const KamataEngine::Vector3 kFlameStartColor = {1.6f, 1.5f, 1.35f}; // 出たばかり（明るく光る）
	static inline const KamataEngine::Vector3 kFlameEndColor = {0.9f, 0.4f, 0.25f};   // 消えるころ（暗く赤い）
};
