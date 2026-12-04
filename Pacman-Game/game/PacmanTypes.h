#pragma once

#include "ds/GridGraph.h"
#include "engine/GameTypes.h"

namespace pacman {

constexpr nse::GameId kPacmanGameId = static_cast<nse::GameId>(3);
constexpr int kGhostCount = 4;

// 实体的 flags 编码，供控制台和前端渲染区分类型
enum EntityFlag : std::uint8_t {
    kFlagWall = 1,
    kFlagDot = 2,
    kFlagPacman = 3,
    kFlagGhost = 4
};

// 技能树叶子技能（达到指定分数或手动触发解锁后实际生效）
enum class SkillType : int {
    None = 0,
    Accelerate = 1,   // 移动速度提升（Pac-Man 步长间隔减半）
    MoreOneLife = 2,  // 立即 +1 生命（一次性）
    CrossWall = 3,    // 允许穿墙一次（穿过内部墙体后消耗）
    Unbeatable = 4    // 5 秒无敌，免疫幽灵伤害
};

// 修正后的 21x20 迷宫地图（每行严格 20 字符 + '\0'）
inline const char (&defaultMapData())[kMapRows][kMapCols + 1] {
    static const char kMap[kMapRows][kMapCols + 1] = {
        "####################",
        "#....#.....#.....#.#",
        "#....#.....#.....#.#",
        "#..................#",
        "#..##..####..##....#",
        "#....#.....#.....#.#",
        "#....#.....#.....#.#",
        "######.#.##.#.######",
        "#    #.#.##.#.#    #",
        "######.#.##.#.######",
        "#..................#",
        "######.#.##.#.######",
        "#    #.#.##.#.#    #",
        "######.#.##.#.######",
        "#....#.....#.....#.#",
        "#....#.....#.....#.#",
        "#..##..####..##....#",
        "#..................#",
        "#....#.....#.....#.#",
        "#....#.....#.....#.#",
        "####################"
    };
    return kMap;
}

}  // namespace pacman
