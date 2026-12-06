#pragma once
#include <cstdint>

// ステージ中のスキル強化の種類
// レベルアップのたびに3つの候補から1つを選んで強化する（そのプレイ中だけ有効）
enum UpgradeId : uint32_t {
	kUpgradeBulletMulti,     // 通常攻撃：弾数 +1（扇状に発射）
	kUpgradeBulletRapid,     // 通常攻撃：連射速度アップ
	kUpgradeBulletPower,     // 通常攻撃：ダメージ +4
	kUpgradeFlamePower,      // Q 火炎放射：届く距離 +1、ダメージ +1
	kUpgradeFlameEfficiency, // Q 火炎放射：MP消費 -20%
	kUpgradeFireballPower,   // E 火炎球：爆発範囲 +0.7、ダメージ +15
	kUpgradeFireballMulti,   // E 火炎球：3方向に発射
	kUpgradeFireRingPower,   // R 炎の円：半径 +1、ダメージ +3
	kUpgradeFireRingQuick,   // R 炎の円：クールダウン -25%、持続 +1秒
	kUpgradeMaxHp,           // 最大HP +25
	kUpgradeMaxMp,           // 最大MP +25、MP回復速度 +30%
	kUpgradeMoveSpeed,       // 移動速度 +10%
	kNumUpgrades
};

// 強化ごとの設定
struct UpgradeInfo {
	int32_t maxLevel;        // 何回まで強化できるか
	const char* textureName; // 選択カードの画像（Resources からの相対パス）
};

// 強化の設定を取得
const UpgradeInfo& GetUpgradeInfo(UpgradeId id);
