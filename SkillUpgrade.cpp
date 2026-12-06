#include "SkillUpgrade.h"
#include <array>

namespace {
// 並びは UpgradeId と同じ順にする
const std::array<UpgradeInfo, kNumUpgrades> kUpgradeTable = {{
    {2, "upgrade/card_bullet_multi.png"},
    {3, "upgrade/card_bullet_rapid.png"},
    {3, "upgrade/card_bullet_power.png"},
    {3, "upgrade/card_flame_power.png"},
    {2, "upgrade/card_flame_efficiency.png"},
    {3, "upgrade/card_fireball_power.png"},
    {1, "upgrade/card_fireball_multi.png"},
    {3, "upgrade/card_firering_power.png"},
    {2, "upgrade/card_firering_quick.png"},
    {3, "upgrade/card_max_hp.png"},
    {3, "upgrade/card_max_mp.png"},
    {2, "upgrade/card_move_speed.png"},
}};
} // namespace

const UpgradeInfo& GetUpgradeInfo(UpgradeId id) { return kUpgradeTable[id]; }
