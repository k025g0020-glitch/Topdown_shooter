#define NOMINMAX
#include "CaveTiles.h"
#include "MapChipField.h"
#include <algorithm>
#include <deque>
#include <numbers>
#include <string>

using namespace KamataEngine;

CaveTiles::~CaveTiles() {
	for (Model* model : wallModels_) {
		delete model;
	}
	for (Model* model : floorModels_) {
		delete model;
	}
}

void CaveTiles::Initialize() {
	for (int32_t i = 0; i < kNumWallModels; ++i) {
		wallModels_[i] = Model::CreateFromOBJ("caveWall" + std::to_string(i), false);
	}
	for (int32_t i = 0; i < kNumFloorModels; ++i) {
		floorModels_[i] = Model::CreateFromOBJ("caveFloor" + std::to_string(i), false);
	}
}

uint32_t CaveTiles::Hash(int32_t x, int32_t y) {
	// となりのマスどうしで似た値にならないよう、よく混ぜる
	uint32_t h = static_cast<uint32_t>(x) * 73856093u ^ static_cast<uint32_t>(y) * 19349663u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return h;
}

Model* CaveTiles::GetWallModel(int32_t x, int32_t y) const { return wallModels_[kWallTable[Hash(x, y) & 15]]; }

Model* CaveTiles::GetFloorModel(int32_t x, int32_t y) const { return floorModels_[kFloorTable[Hash(x, y) & 15]]; }

void CaveTiles::BuildWallDepth(const MapChipField& mapChipField, const std::vector<bool>& openCells) {
	numCols_ = static_cast<int32_t>(mapChipField.GetNumBlockHorizontal());
	numRows_ = static_cast<int32_t>(mapChipField.GetNumBlockVirtical());
	const uint8_t kUnknown = 255;
	wallDepth_.assign(static_cast<size_t>(numCols_ * numRows_), kUnknown);

	// 床のマスから順に広げていく（斜めのとなりも 1 マスと数える）
	std::deque<int32_t> queue;
	for (int32_t y = 0; y < numRows_; ++y) {
		for (int32_t x = 0; x < numCols_; ++x) {
			int32_t index = y * numCols_ + x;
			bool isOpen = !openCells.empty() && openCells[static_cast<size_t>(index)];
			bool isWall = mapChipField.GetMapChipTypeByIndex(static_cast<uint32_t>(x), static_cast<uint32_t>(y)) == MapChipType::kBlock;
			if (isOpen || !isWall) {
				wallDepth_[static_cast<size_t>(index)] = 0;
				queue.push_back(index);
			}
		}
	}
	while (!queue.empty()) {
		int32_t index = queue.front();
		queue.pop_front();
		int32_t depth = wallDepth_[static_cast<size_t>(index)];
		if (depth >= kHiddenDepth) {
			continue;
		}
		int32_t x = index % numCols_;
		int32_t y = index / numCols_;
		for (int32_t dy = -1; dy <= 1; ++dy) {
			for (int32_t dx = -1; dx <= 1; ++dx) {
				int32_t nx = x + dx;
				int32_t ny = y + dy;
				if (nx < 0 || ny < 0 || nx >= numCols_ || ny >= numRows_) {
					continue;
				}
				uint8_t& next = wallDepth_[static_cast<size_t>(ny * numCols_ + nx)];
				if (next == kUnknown) {
					next = static_cast<uint8_t>(depth + 1);
					queue.push_back(ny * numCols_ + nx);
				}
			}
		}
	}
}

int32_t CaveTiles::GetWallDepth(int32_t x, int32_t y) const {
	if (x < 0 || y < 0 || x >= numCols_ || y >= numRows_) {
		return kHiddenDepth;
	}
	return std::min<int32_t>(wallDepth_[static_cast<size_t>(y * numCols_ + x)], kHiddenDepth);
}

Vector4 CaveTiles::CalcTileColor(float distance, int32_t wallDepth) {
	// 明かりから離れるほど暗く（始めと終わりがなめらかに変わる）
	float t = std::clamp((distance - kLightInner) / (kLightOuter - kLightInner), 0.0f, 1.0f);
	t = t * t * (3.0f - 2.0f * t);
	float shade = wallDepth >= 2 ? kDeepWallShade : 1.0f;
	return {
	    (kNearColor.x + (kFarColor.x - kNearColor.x) * t) * shade,
	    (kNearColor.y + (kFarColor.y - kNearColor.y) * t) * shade,
	    (kNearColor.z + (kFarColor.z - kNearColor.z) * t) * shade,
	    1.0f,
	};
}

float CaveTiles::GetRotationY(int32_t x, int32_t y) const {
	uint32_t quarter = (Hash(x, y) >> 8) & 3;
	return static_cast<float>(quarter) * std::numbers::pi_v<float> * 0.5f;
}
