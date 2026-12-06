#define NOMINMAX
#include "EnemyCorpse.h"
#include "calc.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <random>

using namespace KamataEngine;

namespace {
std::mt19937& RandomEngine() {
	static std::mt19937 engine{std::random_device{}()};
	return engine;
}
float RandomRange(float min, float max) {
	std::uniform_real_distribution<float> dist(min, max);
	return dist(RandomEngine());
}
// 0→1 をなめらかにつなぐ（始めと終わりがゆっくり）
float SmoothStep(float t) {
	t = std::clamp(t, 0.0f, 1.0f);
	return t * t * (3.0f - 2.0f * t);
}
} // namespace

void EnemyCorpse::Initialize(const Setup& setup, Camera* camera, const EnemyDeathEffect::Models& particleModels, ShakeCallback shake) {
	setup_ = setup;
	camera_ = camera;
	particleModels_ = particleModels;
	shake_ = shake;
	frame_ = 0;
	isFinished_ = false;

	// 受け取った部品の行列を「回転と大きさ」と「位置」に分ける
	pieces_.clear();
	for (const Piece& piece : setup_.pieces) {
		PieceState& state = pieces_.emplace_back();
		state.model = piece.model;
		state.role = piece.role;
		state.worldTransform.Initialize();
		state.orientation = piece.matWorld;
		state.orientation.m[3][0] = 0.0f;
		state.orientation.m[3][1] = 0.0f;
		state.orientation.m[3][2] = 0.0f;
		state.position = {piece.matWorld.m[3][0], piece.matWorld.m[3][1], piece.matWorld.m[3][2]};
	}

	bodyColor_.Initialize();
	glowColor_.Initialize();
	SetBodyColor(kFlashColor, 1.0f);
	glowColor_.SetColor({2.0f, 2.0f, 2.0f, 1.0f});

	switch (setup_.kind) {
	case Kind::kSkeleton:
		duration_ = kSkeletonDuration;
		InitializeSkeleton();
		break;
	case Kind::kMage:
		duration_ = kMageDuration;
		InitializeMage();
		break;
	case Kind::kSlime:
		duration_ = kSlimeDuration;
		break;
	case Kind::kBoss:
		duration_ = kBossDuration;
		if (shake_) {
			shake_(0.3f, 20);
		}
		break;
	}

	// 最初の姿のまま行列を作っておく（1フレーム目の描画用）
	ApplyMatrices(calc::MakeIdentity4x4());
}

void EnemyCorpse::InitializeSkeleton() {
	const float scale = setup_.scale;
	for (PieceState& piece : pieces_) {
		// 体の中心から外へ、少し上に向かって飛び散る（倒された向きに多めに飛ぶ）
		Vector3 outward = {piece.position.x - setup_.center.x, 0.0f, piece.position.z - setup_.center.z};
		float length = std::sqrt(outward.x * outward.x + outward.z * outward.z);
		if (length > 0.001f) {
			outward = {outward.x / length, 0.0f, outward.z / length};
		} else {
			float angle = RandomRange(0.0f, 2.0f * std::numbers::pi_v<float>);
			outward = {std::cos(angle), 0.0f, std::sin(angle)};
		}
		const bool isBody = piece.role == PieceRole::kBody;
		float outSpeed = isBody ? 0.005f : RandomRange(0.012f, 0.035f);
		float upSpeed = isBody ? 0.05f : RandomRange(0.06f, 0.14f);
		piece.velocity = {
		    setup_.knockDirection.x * kSkeletonKnockSpeed + outward.x * outSpeed,
		    upSpeed,
		    setup_.knockDirection.z * kSkeletonKnockSpeed + outward.z * outSpeed,
		};
		// 手足はくるくる回る
		float spin = isBody ? 0.03f : 0.3f;
		piece.angularVelocity = {RandomRange(-spin, spin), RandomRange(-spin, spin), RandomRange(-spin, spin)};
		// 胴体は倒された向きへ倒れ込む（上向き × 倒された向き が回転軸。少しばらつかせる）
		if (isBody) {
			Vector3 knock = setup_.knockDirection;
			if (std::abs(knock.x) + std::abs(knock.z) < 0.001f) {
				knock = outward;
			}
			float wobble = RandomRange(-0.4f, 0.4f);
			Vector3 dir = {knock.x * std::cos(wobble) - knock.z * std::sin(wobble), 0.0f, knock.x * std::sin(wobble) + knock.z * std::cos(wobble)};
			piece.tipAxis = {dir.z, 0.0f, -dir.x};
			piece.tipRemaining = kSkeletonTipAngle;
		}
		// 床に着いたときの高さ（胴体は横になった厚み、手足は骨の太さ）
		piece.floorOffset = (isBody ? 0.12f : 0.03f) * scale;
	}
	// 骨のかけらが飛び散る
	Burst({setup_.center.x, setup_.center.y + 0.4f * scale, setup_.center.z}, kBoneColor, 0.45f, 0.7f);
}

void EnemyCorpse::InitializeMage() {
	for (PieceState& piece : pieces_) {
		if (piece.role == PieceRole::kOrb) {
			// 魔法の玉は体から離れて、ふわっと浮き上がる
			piece.useGlobal = false;
			piece.velocity = {setup_.knockDirection.x * 0.01f, 0.06f, setup_.knockDirection.z * 0.01f};
			piece.angularVelocity = {0.0f, 0.35f, 0.0f};
		}
	}
}

void EnemyCorpse::Update() {
	if (isFinished_) {
		return;
	}

	if (frame_ < duration_) {
		switch (setup_.kind) {
		case Kind::kSkeleton:
			UpdateSkeleton();
			break;
		case Kind::kMage:
			UpdateMage();
			break;
		case Kind::kSlime:
			UpdateSlime();
			break;
		case Kind::kBoss:
			UpdateBoss();
			break;
		}
	}
	++frame_;

	// 飛び散った破片
	for (auto& burst : bursts_) {
		burst->Update();
	}
	bursts_.remove_if([](const std::unique_ptr<EnemyDeathEffect>& burst) { return burst->IsFinished(); });

	// 体の演出も破片も終わったら完了
	if (frame_ >= duration_ && bursts_.empty()) {
		isFinished_ = true;
	}
}

void EnemyCorpse::UpdateSkeleton() {
	for (PieceState& piece : pieces_) {
		StepPhysics(piece, kSkeletonGravity, 0.35f);
		// 胴体が倒れ込む（床に着いても倒れきるまで回す）
		if (piece.tipRemaining > 0.0f) {
			float angle = std::min(kSkeletonTipSpeed, piece.tipRemaining);
			piece.tipRemaining -= angle;
			Vector3 rotation = calc::Multiply(angle, piece.tipAxis);
			piece.orientation = calc::Multiply(piece.orientation, calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, rotation, {0.0f, 0.0f, 0.0f}));
		}
	}

	float brightness = 1.0f;
	if (frame_ >= kSkeletonSinkStart) {
		// 散らばった骨が、暗くなりながら床に沈んでいく
		float k = static_cast<float>(frame_ - kSkeletonSinkStart) / static_cast<float>(kSkeletonDuration - kSkeletonSinkStart);
		for (PieceState& piece : pieces_) {
			piece.position.y -= 0.006f * setup_.scale;
			piece.shrink = 1.0f - 0.4f * k;
		}
		brightness = 1.0f - 0.6f * k;
	}
	SetBodyColor(frame_ < kFlashTime ? kFlashColor : setup_.color, brightness);
	ApplyMatrices(calc::MakeIdentity4x4());
}

void EnemyCorpse::UpdateMage() {
	// ローブがゆっくり回りながら、くしゃっと崩れ落ちる
	float collapse = SmoothStep(static_cast<float>(frame_) / static_cast<float>(kMageCollapseTime));
	// 崩れ落ちた後は、残ったローブが小さくなって消える
	float vanish = 0.0f;
	if (frame_ > kMageCollapseTime) {
		vanish = static_cast<float>(frame_ - kMageCollapseTime) / static_cast<float>(kMageDuration - kMageCollapseTime);
	}
	float scaleXZ = (1.0f + 0.45f * collapse) * (1.0f - vanish);
	float scaleY = std::max(0.03f, 1.0f - 0.95f * collapse);
	Matrix4x4 global = MakeSquashMatrix(scaleXZ, scaleY, 0.9f * collapse);

	// 魔法の玉：浮き上がりながら速く回って大きくなり、はじける
	for (PieceState& piece : pieces_) {
		if (piece.role != PieceRole::kOrb || !piece.visible) {
			continue;
		}
		piece.velocity.y *= 0.92f;
		piece.position = calc::Add(piece.position, piece.velocity);
		piece.orientation = calc::Multiply(piece.orientation, calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, piece.angularVelocity, {0.0f, 0.0f, 0.0f}));
		piece.shrink = 1.0f + 0.8f * static_cast<float>(frame_) / static_cast<float>(kMageOrbBurstTime);
		if (frame_ >= kMageOrbBurstTime) {
			// 玉がはじけて、紫の光の粒がうずを巻いて立ちのぼる
			Burst(piece.position, kMagicColor, 0.6f, 1.0f);
			piece.visible = false;
		}
	}
	// 崩れ落ちたところから、紫の光の粒が立ちのぼる
	if (frame_ == kMageCollapseTime) {
		Burst({setup_.center.x, kFloorY + 0.1f, setup_.center.z}, kMagicColor, 0.4f, 0.5f);
	}

	SetBodyColor(frame_ < kFlashTime ? kFlashColor : setup_.color, 1.0f - 0.6f * vanish);
	float glow = 1.8f + 1.5f * std::min(1.0f, static_cast<float>(frame_) / static_cast<float>(kMageOrbBurstTime));
	glowColor_.SetColor({setup_.color.x * glow, setup_.color.y * glow, setup_.color.z * glow, 1.0f});
	ApplyMatrices(global);
}

void EnemyCorpse::UpdateSlime() {
	float scaleXZ = 1.0f;
	float scaleY = 1.0f;
	if (frame_ < kSlimeStretchTime) {
		// 縦にのびる（はじける前のため）
		float t = static_cast<float>(frame_) / static_cast<float>(kSlimeStretchTime);
		scaleXZ = 1.0f - 0.25f * t;
		scaleY = 1.0f + 0.45f * t;
	} else if (frame_ < kSlimeSplatTime) {
		// 一気につぶれて広がる
		float t = static_cast<float>(frame_ - kSlimeStretchTime) / static_cast<float>(kSlimeSplatTime - kSlimeStretchTime);
		float ease = 1.0f - (1.0f - t) * (1.0f - t);
		scaleXZ = 0.75f + (1.8f - 0.75f) * ease;
		scaleY = 1.45f + (0.12f - 1.45f) * ease;
	} else {
		// 水たまり：ぷるぷる揺れてから、小さくなって消える
		float wobbleTime = static_cast<float>(frame_ - kSlimeSplatTime);
		scaleXZ = 1.8f + 0.08f * std::sin(wobbleTime * 0.8f) * std::max(0.0f, 1.0f - wobbleTime / 15.0f);
		scaleY = 0.12f;
		if (frame_ >= kSlimeShrinkStart) {
			float k = static_cast<float>(frame_ - kSlimeShrinkStart) / static_cast<float>(kSlimeDuration - kSlimeShrinkStart);
			scaleXZ *= 1.0f - k;
		}
	}
	// はじけた瞬間に、しずくが飛び散る
	if (frame_ == kSlimeStretchTime) {
		Burst({setup_.center.x, kFloorY + 0.25f * setup_.scale, setup_.center.z}, kSlimeColor, 0.45f, 0.9f);
	}

	float brightness = 1.0f;
	if (frame_ >= kSlimeShrinkStart) {
		brightness = 1.0f - 0.5f * static_cast<float>(frame_ - kSlimeShrinkStart) / static_cast<float>(kSlimeDuration - kSlimeShrinkStart);
	}
	SetBodyColor(frame_ < 3 ? kFlashColor : setup_.color, brightness);
	ApplyMatrices(MakeSquashMatrix(scaleXZ, scaleY, 0.0f));
}

void EnemyCorpse::UpdateBoss() {
	const float scale = setup_.scale;
	const int32_t impactFrame = kBossShakeTime + kBossFallTime;
	Vector3 jitter = {};
	float fallAngle = 0.0f;
	float sink = 0.0f;
	float brightness = 1.0f;
	Vector4 color = setup_.color;

	if (frame_ < kBossShakeTime) {
		// 震えながら、白・赤・通常の色で点滅する（だんだん激しく）
		float t = static_cast<float>(frame_) / static_cast<float>(kBossShakeTime);
		float power = 0.04f + 0.1f * t;
		jitter = {RandomRange(-power, power), 0.0f, RandomRange(-power, power)};
		int32_t blinkInterval = (t < 0.5f) ? 5 : 3;
		switch ((frame_ / blinkInterval) % 3) {
		case 0:
			color = kFlashColor;
			break;
		case 1:
			color = kRedFlashColor;
			break;
		default:
			break;
		}
		// 足元のあちこちから土煙が上がる
		if (frame_ % 10 == 0) {
			Vector3 position = {
			    setup_.center.x + RandomRange(-0.5f, 0.5f) * scale,
			    kFloorY + RandomRange(0.15f, 0.8f) * scale,
			    setup_.center.z + RandomRange(-0.5f, 0.5f) * scale,
			};
			Burst(position, kFireColor, 0.7f, 0.8f);
			if (shake_) {
				shake_(0.15f, 10);
			}
		}
	} else if (frame_ < impactFrame) {
		// 後ろへ倒れる（だんだん速く）
		float t = static_cast<float>(frame_ - kBossShakeTime) / static_cast<float>(kBossFallTime);
		fallAngle = kBossFallAngle * t * t;
	} else {
		fallAngle = kBossFallAngle;
		// 倒れた瞬間：地面が揺れて、周りに大きな土煙が上がる
		if (frame_ == impactFrame) {
			if (shake_) {
				shake_(0.8f, 40);
			}
			const Vector3 offsets[] = {{1.5f, 0.0f, 0.0f}, {-1.5f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.5f}, {0.0f, 0.0f, -1.5f}, {0.0f, 0.5f, 0.0f}};
			for (const Vector3& offset : offsets) {
				Burst(calc::Add({setup_.center.x, kFloorY + 0.3f, setup_.center.z}, offset), kFireColor, 1.2f, 1.3f);
			}
		}
		// 暗くなりながら地面に沈んでいく
		float k = static_cast<float>(frame_ - impactFrame) / static_cast<float>(kBossDuration - impactFrame);
		sink = 0.03f * static_cast<float>(frame_ - impactFrame);
		brightness = 1.0f - 0.65f * k;
		if ((frame_ - impactFrame) % 15 == 7) {
			Vector3 position = {setup_.center.x + RandomRange(-1.0f, 1.0f), kFloorY + 0.2f, setup_.center.z + RandomRange(-1.0f, 1.0f)};
			Burst(position, kFireColor, 0.6f, 0.5f);
		}
	}
	SetBodyColor(color, brightness);

	// 足元のかかとの位置を中心に、自分の向きの後ろへ倒す
	// （ワールドの回転を敵の向きに合わせて戻し → X軸で倒し → また向きを戻す）
	const float yaw = setup_.rotationY;
	Vector3 forward = {std::sin(yaw), 0.0f, std::cos(yaw)};
	Vector3 pivot = {setup_.center.x - forward.x * 0.25f * scale, kFloorY, setup_.center.z - forward.z * 0.25f * scale};
	Matrix4x4 fall = calc::Multiply(calc::Multiply(calc::MakeRotateYMatrix(-yaw), calc::MakeRotateXMatrix(-fallAngle)), calc::MakeRotateYMatrix(yaw));
	Matrix4x4 global = calc::Multiply(calc::Multiply(calc::MakeTranslateMatrix({-pivot.x, -pivot.y, -pivot.z}), fall), calc::MakeTranslateMatrix(pivot));
	global = calc::Multiply(global, calc::MakeTranslateMatrix({jitter.x, -sink, jitter.z}));
	ApplyMatrices(global);
}

void EnemyCorpse::StepPhysics(PieceState& piece, float gravity, float bounce) {
	if (piece.resting) {
		return;
	}
	piece.velocity.y -= gravity;
	piece.position = calc::Add(piece.position, piece.velocity);
	// ワールドの軸で回す
	piece.orientation = calc::Multiply(piece.orientation, calc::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, piece.angularVelocity, {0.0f, 0.0f, 0.0f}));

	float floorY = kFloorY + piece.floorOffset;
	if (piece.position.y < floorY) {
		piece.position.y = floorY;
		if (piece.velocity.y < -0.03f) {
			// 弾む（弾むたびに勢いが弱まる）
			piece.velocity = {piece.velocity.x * 0.6f, -piece.velocity.y * bounce, piece.velocity.z * 0.6f};
			piece.angularVelocity = calc::Multiply(0.5f, piece.angularVelocity);
		} else {
			// 勢いがなくなったら止まる
			piece.velocity = {};
			piece.angularVelocity = {};
			piece.resting = true;
		}
	}
}

void EnemyCorpse::Burst(const Vector3& position, const Vector4& color, float size, float speed) {
	// 敵の種類ごとに、合ったパーティクルを出す
	EnemyDeathEffect::Style style = EnemyDeathEffect::Style::kDust;
	switch (setup_.kind) {
	case Kind::kSkeleton:
		style = EnemyDeathEffect::Style::kBone;
		break;
	case Kind::kMage:
		style = EnemyDeathEffect::Style::kMagic;
		break;
	case Kind::kSlime:
		style = EnemyDeathEffect::Style::kSlime;
		break;
	case Kind::kBoss:
	default:
		style = EnemyDeathEffect::Style::kDust;
		break;
	}
	auto burst = std::make_unique<EnemyDeathEffect>();
	burst->Initialize(style, particleModels_, camera_, position, color, size, speed);
	bursts_.push_back(std::move(burst));
}

void EnemyCorpse::ApplyMatrices(const Matrix4x4& global) {
	for (PieceState& piece : pieces_) {
		Matrix4x4 local = calc::Multiply(calc::MakeScaleMatrix({piece.shrink, piece.shrink, piece.shrink}), piece.orientation);
		local = calc::Multiply(local, calc::MakeTranslateMatrix(piece.position));
		if (piece.useGlobal) {
			local = calc::Multiply(local, global);
		}
		piece.worldTransform.matWorld_ = local;
		piece.worldTransform.TransferMatrix();
	}
}

void EnemyCorpse::SetBodyColor(const Vector4& color, float brightness) {
	bodyColor_.SetColor({color.x * brightness, color.y * brightness, color.z * brightness, 1.0f});
}

Matrix4x4 EnemyCorpse::MakeSquashMatrix(float scaleXZ, float scaleY, float spin) const {
	Vector3 base = {setup_.center.x, kFloorY, setup_.center.z};
	Matrix4x4 matrix = calc::MakeTranslateMatrix({-base.x, -base.y, -base.z});
	matrix = calc::Multiply(matrix, calc::MakeScaleMatrix({scaleXZ, scaleY, scaleXZ}));
	matrix = calc::Multiply(matrix, calc::MakeRotateYMatrix(spin));
	return calc::Multiply(matrix, calc::MakeTranslateMatrix(base));
}

void EnemyCorpse::Draw() {
	if (frame_ < duration_) {
		for (PieceState& piece : pieces_) {
			if (!piece.visible || !piece.model) {
				continue;
			}
			ObjectColor* color = (piece.role == PieceRole::kOrb) ? &glowColor_ : &bodyColor_;
			piece.model->Draw(piece.worldTransform, *camera_, color);
		}
	}
	for (auto& burst : bursts_) {
		burst->Draw();
	}
}
