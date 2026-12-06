#pragma once
#include "KamataEngine.h"
#include <array>
#include <cstdint>
#include <vector>

class MapChipField;

// 洞窟のステージ（壁の岩・床の地面）のモデル
// 壁・床ともに何種類かのモデルを用意し、マスごとに種類と向き（90度ずつ）を変えて
// 同じ形がくり返して見えないようにする。選び方はマスの番号から決まるので、毎フレーム同じ見た目になる
// モデルはどれもワールドの高さそのまま（床の表面 y = -0.4）に作ってあるので、位置 y = 0・拡大率 1 で置く
//
// 暗い洞窟に見せるための明るさも決める
//   ・壁の奥行き：床のとなりの壁はふつうに、1マス奥はかなり暗く、それより奥は描かない（真っ暗で先が見えない）
//   ・明かり    ：明かり（自キャラ）から離れるほど暗く、青っぽくなる
class CaveTiles {
public:
	~CaveTiles();

	// モデルを読み込む
	void Initialize();

	// マス (x, y) の壁・床のモデル
	KamataEngine::Model* GetWallModel(int32_t x, int32_t y) const;
	KamataEngine::Model* GetFloorModel(int32_t x, int32_t y) const;
	// マス (x, y) のモデルの向き<ラジアン>（90度ずつ）
	float GetRotationY(int32_t x, int32_t y) const;

	// 閉じた扉（せり上がる岩）に使う壁のモデル
	KamataEngine::Model* GetDoorModel() const { return wallModels_[0]; }

	// 壁の奥行きを調べておく（マップを読み込んだ後に1回呼ぶ）
	// openCells: 壁でも床として扱うマス（扉など。y * 横のマス数 + x の並び。空なら使わない）
	void BuildWallDepth(const MapChipField& mapChipField, const std::vector<bool>& openCells = {});
	// 壁の奥行き（床 = 0、となりに床がある壁 = 1、その奥 = 2 …。マップの外は描かない扱い）
	int32_t GetWallDepth(int32_t x, int32_t y) const;
	// 奥にあって描かない壁か
	bool IsHiddenWall(int32_t x, int32_t y) const { return GetWallDepth(x, y) >= kHiddenDepth; }

	// タイルの色（明るさ）。distance: 明かりからの距離<マス>, wallDepth: 壁の奥行き（床は 0）
	static KamataEngine::Vector4 CalcTileColor(float distance, int32_t wallDepth);

	// タイルを置く高さ
	static inline const float kTileY = 0.0f;
	// この奥行きより奥の壁は描かない
	static inline const int32_t kHiddenDepth = 3;

private:
	// マスの番号から決まる、ばらばらな数
	static uint32_t Hash(int32_t x, int32_t y);

	static inline const int32_t kNumWallModels = 4;  // caveWall0〜3
	static inline const int32_t kNumFloorModels = 6; // caveFloor0〜5
	std::array<KamataEngine::Model*, kNumWallModels> wallModels_ = {};
	std::array<KamataEngine::Model*, kNumFloorModels> floorModels_ = {};

	// 壁の奥行き（y * 横のマス数 + x の並び）
	std::vector<uint8_t> wallDepth_;
	int32_t numCols_ = 0;
	int32_t numRows_ = 0;

	// ---- 明るさ ----
	static inline const float kLightInner = 4.0f;  // ここまでは明るい<マス>
	static inline const float kLightOuter = 11.0f; // ここで一番暗くなる<マス>
	static inline const KamataEngine::Vector3 kNearColor = {1.0f, 0.92f, 0.82f}; // 明かりの近く（炎の明かりで少し暖かい色）
	static inline const KamataEngine::Vector3 kFarColor = {0.14f, 0.16f, 0.22f}; // 遠く（暗く青っぽい）
	static inline const float kDeepWallShade = 0.3f; // 1マス奥の壁の明るさの倍率

	// 種類の出やすさ（16通りのうちどれを使うか）
	// 壁 0:ごつごつ 1:苔 2:石筍 3:結晶（結晶はめずらしく）
	static inline const std::array<int32_t, 16> kWallTable = {0, 0, 0, 0, 1, 1, 1, 2, 2, 2, 3, 0, 1, 2, 0, 1};
	// 床 0:何もない 1:ひび 2:小石 3:水たまり 4:骨 5:結晶（何もない地面を多めに。じめじめした洞窟なので水たまりも多め）
	static inline const std::array<int32_t, 16> kFloorTable = {0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 3, 3, 4, 5, 1};
};
