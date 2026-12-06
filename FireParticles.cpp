#define NOMINMAX
#include "FireParticles.h"
#include "MapChipField.h"
#include "calc.h"
#include <algorithm>
#include <cmath>
#include <random>

using namespace KamataEngine;

namespace {
float RandomRange(float min, float max) {
	static std::mt19937 engine{std::random_device{}()};
	std::uniform_real_distribution<float> dist(min, max);
	return dist(engine);
}

// 経過割合 t (0→1) に応じた炎の色：黄色 → オレンジ → 暗い赤、だんだん透明に
Vector4 FireColor(float t) {
	const Vector3 kYellow = {1.0f, 0.9f, 0.3f};
	const Vector3 kOrange = {1.0f, 0.45f, 0.05f};
	const Vector3 kRed = {0.6f, 0.08f, 0.02f};
	Vector3 rgb = (t < 0.4f) ? calc::Lerp(kYellow, kOrange, t / 0.4f) : calc::Lerp(kOrange, kRed, (t - 0.4f) / 0.6f);
	float alpha = 1.0f - t * t;
	return {rgb.x, rgb.y, rgb.z, alpha};
}
} // namespace

void FireParticles::Initialize(Model* model, Camera* camera, MapChipField* mapChipField, uint32_t maxParticles) {
	model_ = model;
	camera_ = camera;
	mapChipField_ = mapChipField;

	maxParticles_ = std::max(1u, maxParticles);
	particles_ = std::make_unique<Particle[]>(maxParticles_);
	nextIndex_ = 0;
	for (uint32_t i = 0; i < maxParticles_; ++i) {
		Particle& particle = particles_[i];
		particle.worldTransform.Initialize();
		particle.objectColor.Initialize();
		particle.isActive = false;
	}
}

void FireParticles::Emit(const Vector3& position, const Vector3& velocity, int32_t life, float startScale, float endScale) {
	// 空いている粒を探す（見つからなければ一番古い位置の粒を上書き）
	uint32_t index = nextIndex_;
	for (uint32_t i = 0; i < maxParticles_; ++i) {
		uint32_t candidate = (nextIndex_ + i) % maxParticles_;
		if (!particles_[candidate].isActive) {
			index = candidate;
			break;
		}
	}
	nextIndex_ = (index + 1) % maxParticles_;

	Particle& particle = particles_[index];
	particle.isActive = true;
	particle.worldTransform.translation_ = position;
	particle.worldTransform.rotation_ = {RandomRange(0.0f, 3.14f), RandomRange(0.0f, 3.14f), RandomRange(0.0f, 3.14f)};
	particle.velocity = velocity;
	particle.angularSpeed = {RandomRange(-0.2f, 0.2f), RandomRange(-0.2f, 0.2f), RandomRange(-0.2f, 0.2f)};
	particle.life = life;
	particle.maxLife = life;
	particle.startScale = startScale;
	particle.endScale = endScale;
	// すぐに行列を決めておく（Update の後に出した粒が、前に使ったときの位置・行列のまま
	// 1フレームだけ描かれてしまわないように）
	UpdateAppearance(particle);
}

void FireParticles::Update() {
	for (uint32_t i = 0; i < maxParticles_; ++i) {
		Particle& particle = particles_[i];
		if (!particle.isActive) {
			continue;
		}

		// 寿命
		if (--particle.life <= 0) {
			particle.isActive = false;
			continue;
		}

		WorldTransform& wt = particle.worldTransform;

		// 移動（だんだん減速し、少しずつ上に昇る）
		wt.translation_ = calc::Add(wt.translation_, particle.velocity);
		particle.velocity = calc::Multiply(kDrag, particle.velocity);
		particle.velocity.y += kRise;

		// 壁の中に入ったら消える
		if (mapChipField_) {
			MapChipField::IndexSet index = mapChipField_->GetMapChipIndexByPosition(wt.translation_);
			if (mapChipField_->GetMapChipTypeByIndex(index.x, index.y) == MapChipType::kBlock) {
				particle.isActive = false;
				continue;
			}
		}

		// 回転
		wt.rotation_ = calc::Add(wt.rotation_, particle.angularSpeed);

		UpdateAppearance(particle);
	}
}

void FireParticles::UpdateAppearance(Particle& particle) {
	WorldTransform& wt = particle.worldTransform;
	// 大きさと色
	float t = 1.0f - static_cast<float>(particle.life) / static_cast<float>(particle.maxLife);
	float scale = calc::Lerp(particle.startScale, particle.endScale, t);
	wt.scale_ = {scale, scale, scale};

	if (flameShape_) {
		// 炎の舌：先を飛ぶ向き（＋少し上）へ向け、向きを軸にゆっくりねじる。色はモデルの色を明るさだけ変える
		Vector3 dir = {particle.velocity.x, particle.velocity.y + kFlameUpBias, particle.velocity.z};
		wt.matWorld_ = MakeFlameMatrix(dir, wt.rotation_.y, scale * kFlameWidth, scale * kFlameHeight, wt.translation_);
		Vector3 rgb = calc::Lerp(kFlameStartColor, kFlameEndColor, t);
		particle.objectColor.SetColor({rgb.x, rgb.y, rgb.z, 1.0f - t * t});
	} else {
		particle.objectColor.SetColor(FireColor(t));
		wt.matWorld_ = calc::MakeAffineMatrix(wt.scale_, wt.rotation_, wt.translation_);
	}
	wt.TransferMatrix();
}

Matrix4x4 FireParticles::MakeFlameMatrix(const Vector3& dir, float spin, float width, float height, const Vector3& position) {
	// 先の向き（モデルの +Y をここへ向ける）
	float length = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
	Vector3 up = length > 1e-5f ? Vector3{dir.x / length, dir.y / length, dir.z / length} : Vector3{0.0f, 1.0f, 0.0f};
	// 向きに垂直な2方向（right, forward）を作り、spin だけ回す
	Vector3 ref = std::abs(up.y) < 0.95f ? Vector3{0.0f, 1.0f, 0.0f} : Vector3{1.0f, 0.0f, 0.0f};
	Vector3 right = calc::Normalize({ref.y * up.z - ref.z * up.y, ref.z * up.x - ref.x * up.z, ref.x * up.y - ref.y * up.x});
	Vector3 forward = {up.y * right.z - up.z * right.y, up.z * right.x - up.x * right.z, up.x * right.y - up.y * right.x};
	float c = std::cos(spin);
	float s = std::sin(spin);
	Vector3 r = {right.x * c + forward.x * s, right.y * c + forward.y * s, right.z * c + forward.z * s};
	Vector3 f = {forward.x * c - right.x * s, forward.y * c - right.y * s, forward.z * c - right.z * s};
	// 粒の中心が炎の根元から kFlameBaseShift のところに来るよう、根元を後ろへずらす
	Vector3 base = calc::Subtract(position, calc::Multiply(height * kFlameBaseShift, up));

	// 行ベクトルの行列：1〜3行目がモデルの X・Y・Z 軸の行き先（大きさ込み）、4行目が位置
	Matrix4x4 m = calc::MakeIdentity4x4();
	m.m[0][0] = r.x * width;
	m.m[0][1] = r.y * width;
	m.m[0][2] = r.z * width;
	m.m[1][0] = up.x * height;
	m.m[1][1] = up.y * height;
	m.m[1][2] = up.z * height;
	m.m[2][0] = f.x * width;
	m.m[2][1] = f.y * width;
	m.m[2][2] = f.z * width;
	m.m[3][0] = base.x;
	m.m[3][1] = base.y;
	m.m[3][2] = base.z;
	return m;
}

void FireParticles::Draw() {
	for (uint32_t i = 0; i < maxParticles_; ++i) {
		Particle& particle = particles_[i];
		if (particle.isActive) {
			model_->Draw(particle.worldTransform, *camera_, &particle.objectColor);
		}
	}
}
