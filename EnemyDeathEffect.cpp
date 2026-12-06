#define NOMINMAX
#include "EnemyDeathEffect.h"
#include "calc.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace KamataEngine;

namespace {
// 乱数生成
std::mt19937& RandomEngine() {
	static std::mt19937 engine{std::random_device{}()};
	return engine;
}
float RandomRange(float min, float max) {
	std::uniform_real_distribution<float> dist(min, max);
	return dist(RandomEngine());
}
const float kTwoPi = 2.0f * std::numbers::pi_v<float>;
// 0 → 1 の割合から、終わりに向けて start → 0 へ下がる濃さを作る（fadeStart までは start のまま）
float FadeOut(float t, float fadeStart, float start) {
	if (t < fadeStart) {
		return start;
	}
	return start * std::clamp(1.0f - (t - fadeStart) / (1.0f - fadeStart), 0.0f, 1.0f);
}
} // namespace

void EnemyDeathEffect::Initialize(Style style, const Models& models, Camera* camera, const Vector3& position, const Vector4& color, float size, float speed) {
	style_ = style;
	camera_ = camera;
	center_ = position;
	color_ = color;

	switch (style_) {
	case Style::kDust:
		model_ = models.dust;
		numParticles_ = kDustCount;
		duration_ = kDustDuration;
		// 土の色に、敵の色を少しだけ混ぜる
		color_ = {
		    kDustColor.x + (color.x - kDustColor.x) * kDustTintRate,
		    kDustColor.y + (color.y - kDustColor.y) * kDustTintRate,
		    kDustColor.z + (color.z - kDustColor.z) * kDustTintRate,
		    1.0f,
		};
		break;
	case Style::kBone:
		model_ = models.bone;
		numParticles_ = kBoneCount;
		duration_ = kBoneDuration;
		break;
	case Style::kMagic:
		model_ = models.drop;
		numParticles_ = kMagicCount;
		duration_ = kMagicDuration;
		// 1 より大きい色で光らせる
		color_ = {color.x * kMagicGlow, color.y * kMagicGlow, color.z * kMagicGlow, 1.0f};
		break;
	case Style::kSlime:
		model_ = models.drop;
		numParticles_ = kSlimeCount;
		duration_ = kSlimeDuration;
		break;
	}

	for (uint32_t i = 0; i < numParticles_; ++i) {
		Particle& p = particles_[i];
		p.worldTransform.Initialize();
		p.objectColor.Initialize();
		p.landed = false;
		switch (style_) {
		case Style::kDust:
			InitializeDust(p, i, position, size, speed);
			break;
		case Style::kBone:
			InitializeBone(p, i, position, size, speed);
			break;
		case Style::kMagic:
			InitializeMagic(p, i, position, size, speed);
			break;
		case Style::kSlime:
			InitializeSlime(p, i, position, size, speed);
			break;
		}
	}

	counter_ = 0.0f;
	isFinished_ = false;
	// 出た瞬間の位置・大きさ・色を反映しておく
	Update();
}

void EnemyDeathEffect::InitializeDust(Particle& p, uint32_t index, const Vector3& position, float size, float speed) {
	// 放射状に（少しばらつかせる）。空中で倒れても、煙は足元の床から出る
	float angle = kTwoPi * static_cast<float>(index) / static_cast<float>(kDustCount) + RandomRange(-0.3f, 0.3f);
	Vector3 dir = {std::cos(angle), 0.0f, std::sin(angle)};
	float offset = RandomRange(0.0f, kDustSpawnRadius) * size;
	p.worldTransform.translation_ = {position.x + dir.x * offset, kFloorY + 0.08f + RandomRange(0.0f, 0.1f) * size, position.z + dir.z * offset};
	p.worldTransform.rotation_ = {0.0f, RandomRange(0.0f, kTwoPi), 0.0f};

	float spread = RandomRange(kDustSpreadSpeedMin, kDustSpreadSpeedMax) * speed;
	float rise = RandomRange(kDustRiseSpeedMin, kDustRiseSpeedMax);
	// いくつかは中心に残して上へ立ちのぼらせる
	if (index % kDustCenterInterval == 0) {
		spread *= kDustCenterSpreadRate;
		rise *= kDustCenterRiseRate;
	}
	p.velocity = {dir.x * spread, rise, dir.z * spread};
	p.angularSpeed = {0.0f, RandomRange(-0.02f, 0.02f), 0.0f};
	p.startScale = RandomRange(kDustStartScaleMin, kDustStartScaleMax) * size;
	p.endScale = RandomRange(kDustEndScaleMin, kDustEndScaleMax) * size;
	p.life = RandomRange(0.65f, 1.0f);
	p.alpha = RandomRange(kDustAlphaMin, kDustAlphaMax);
}

void EnemyDeathEffect::InitializeBone(Particle& p, uint32_t index, const Vector3& position, float size, float speed) {
	float angle = kTwoPi * static_cast<float>(index) / static_cast<float>(kBoneCount) + RandomRange(-0.4f, 0.4f);
	float horizontal = RandomRange(kBoneSpeedMin, kBoneSpeedMax) * speed;
	p.worldTransform.translation_ = position;
	p.worldTransform.rotation_ = {RandomRange(0.0f, kTwoPi), RandomRange(0.0f, kTwoPi), RandomRange(0.0f, kTwoPi)};
	p.velocity = {std::cos(angle) * horizontal, RandomRange(kBoneJumpMin, kBoneJumpMax) * speed, std::sin(angle) * horizontal};
	p.angularSpeed = {RandomRange(-0.35f, 0.35f), RandomRange(-0.35f, 0.35f), RandomRange(-0.35f, 0.35f)};
	// かけらの大きさは不ぞろいに
	p.startScale = p.endScale = RandomRange(0.6f, 1.2f) * size * 1.6f;
	p.life = RandomRange(0.8f, 1.0f);
	p.alpha = 1.0f;
}

void EnemyDeathEffect::InitializeMagic(Particle& p, uint32_t index, const Vector3& position, float size, float speed) {
	// 出た場所のまわりの、少しずつ違う高さから
	float angle = kTwoPi * static_cast<float>(index) / static_cast<float>(kMagicCount) + RandomRange(-0.3f, 0.3f);
	float radius = RandomRange(0.1f, kMagicSpawnRadius) * size;
	p.worldTransform.translation_ = {position.x + std::cos(angle) * radius, position.y + RandomRange(-0.1f, 0.3f), position.z + std::sin(angle) * radius};
	// 上へ立ちのぼる速さ（横の動きは更新でうずを巻かせる）
	p.velocity = {0.0f, RandomRange(kMagicRiseMin, kMagicRiseMax) * speed, 0.0f};
	p.startScale = RandomRange(0.5f, 0.9f) * size;
	p.endScale = 0.0f;
	p.life = RandomRange(0.6f, 1.0f);
	p.alpha = RandomRange(0.7f, 1.0f);
}

void EnemyDeathEffect::InitializeSlime(Particle& p, uint32_t index, const Vector3& position, float size, float speed) {
	float angle = kTwoPi * static_cast<float>(index) / static_cast<float>(kSlimeCount) + RandomRange(-0.3f, 0.3f);
	float horizontal = RandomRange(kSlimeSpeedMin, kSlimeSpeedMax) * speed;
	p.worldTransform.translation_ = position;
	p.velocity = {std::cos(angle) * horizontal, RandomRange(kSlimeJumpMin, kSlimeJumpMax) * speed, std::sin(angle) * horizontal};
	// 大きいしずくと小さいしずくを混ぜる
	p.startScale = p.endScale = RandomRange(0.35f, 0.8f) * size * 1.5f;
	p.life = RandomRange(0.75f, 1.0f);
	p.alpha = kSlimeAlpha;
}

void EnemyDeathEffect::Update() {
	if (isFinished_) {
		return;
	}

	// 時間を進める
	counter_ += 1.0f / 60.0f;
	if (counter_ >= duration_) {
		counter_ = duration_;
		isFinished_ = true;
	}
	const float time = counter_ / duration_;

	for (uint32_t i = 0; i < numParticles_; ++i) {
		Particle& p = particles_[i];
		// この粒の経過割合（寿命が短いものは早く消える）
		float t = std::clamp(time / p.life, 0.0f, 1.0f);
		float alpha = 0.0f;
		switch (style_) {
		case Style::kDust:
			alpha = UpdateDust(p, t);
			break;
		case Style::kBone:
			alpha = UpdateBone(p, t);
			break;
		case Style::kMagic:
			alpha = UpdateMagic(p, t);
			break;
		case Style::kSlime:
			alpha = UpdateSlime(p, t);
			break;
		}
		WorldTransform& wt = p.worldTransform;
		wt.matWorld_ = calc::MakeAffineMatrix(wt.scale_, wt.rotation_, wt.translation_);
		wt.TransferMatrix();
		p.objectColor.SetColor({color_.x, color_.y, color_.z, alpha});
	}
}

float EnemyDeathEffect::UpdateDust(Particle& p, float t) {
	WorldTransform& wt = p.worldTransform;
	// 床をはうように広がり、勢いはすぐに落ちる。上へはゆっくり立ちのぼり続ける
	p.velocity.x *= kDustDrag;
	p.velocity.z *= kDustDrag;
	p.velocity.y *= kDustRiseDrag;
	wt.translation_ = calc::Add(wt.translation_, p.velocity);
	wt.rotation_.y += p.angularSpeed.y;

	// ふくらむ（始めに大きくふくらみ、だんだんゆっくりに）。上下は少しつぶして低く広がる煙に
	float grow = 1.0f - (1.0f - t) * (1.0f - t);
	float scale = p.startScale + (p.endScale - p.startScale) * grow;
	wt.scale_ = {scale, scale * 0.7f, scale};

	// 濃さ：出たときが一番濃く、そこから透明になっていくだけ（濃くはならない）
	return p.alpha * (1.0f - t);
}

float EnemyDeathEffect::UpdateBone(Particle& p, float t) {
	WorldTransform& wt = p.worldTransform;
	const float restY = kFloorY + kBoneRestY * p.startScale;
	if (!p.landed) {
		p.velocity.y -= kBoneGravity;
		wt.translation_ = calc::Add(wt.translation_, p.velocity);
		wt.rotation_ = calc::Add(wt.rotation_, p.angularSpeed);
		// 床に当たったらはねる。勢いがなくなったら止まる
		if (wt.translation_.y < restY) {
			wt.translation_.y = restY;
			p.velocity.y = -p.velocity.y * kBoneBounce;
			p.velocity.x *= kBoneFriction;
			p.velocity.z *= kBoneFriction;
			p.angularSpeed = calc::Multiply(0.5f, p.angularSpeed);
			if (p.velocity.y < 0.02f) {
				// 床に寝かせて止める（横向きに転がった骨にする）
				p.landed = true;
				wt.rotation_.x = 0.0f;
				wt.rotation_.z = 0.0f;
			}
		}
	}
	float scale = p.startScale;
	wt.scale_ = {scale, scale, scale};
	// 床に散らばったまましばらく残り、最後に透明になって消える
	return FadeOut(t, kBoneFadeStart, p.alpha);
}

float EnemyDeathEffect::UpdateMagic(Particle& p, float t) {
	WorldTransform& wt = p.worldTransform;
	// 中心のまわりをうずを巻くように回りながら、少しずつ外へ広がって立ちのぼる
	float dx = wt.translation_.x - center_.x;
	float dz = wt.translation_.z - center_.z;
	float radius = std::sqrt(dx * dx + dz * dz) + kMagicOutSpeed;
	float angle = std::atan2(dz, dx) + kMagicSwirl;
	wt.translation_.x = center_.x + std::cos(angle) * radius;
	wt.translation_.z = center_.z + std::sin(angle) * radius;
	wt.translation_.y += p.velocity.y;

	// だんだん小さくなって消える
	float scale = p.startScale * (1.0f - t);
	wt.scale_ = {scale, scale, scale};
	return p.alpha * (1.0f - t * t);
}

float EnemyDeathEffect::UpdateSlime(Particle& p, float t) {
	WorldTransform& wt = p.worldTransform;
	float scale = p.startScale;
	if (!p.landed) {
		p.velocity.y -= kSlimeGravity;
		wt.translation_ = calc::Add(wt.translation_, p.velocity);
		// 飛んでいる間は、進む向きに少しのびる
		wt.scale_ = {scale * 0.85f, scale * 1.2f, scale * 0.85f};
		if (wt.translation_.y < kFloorY) {
			// 床に落ちたら、ぺしゃっと平たい水たまりになって止まる
			wt.translation_.y = kFloorY;
			p.landed = true;
		}
	} else {
		wt.scale_ = {scale * 1.5f, scale * 0.2f, scale * 1.5f};
	}
	return FadeOut(t, kSlimeFadeStart, p.alpha);
}

void EnemyDeathEffect::Draw() {
	if (isFinished_ || !model_) {
		return;
	}
	for (uint32_t i = 0; i < numParticles_; ++i) {
		model_->Draw(particles_[i].worldTransform, *camera_, &particles_[i].objectColor);
	}
}
