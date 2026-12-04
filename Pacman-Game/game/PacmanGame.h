#pragma once

#include "ds/DotLinkedList.h"
#include "ds/GridGraph.h"
#include "ds/SkillTree.h"
#include "engine/IGame.h"
#include "game/PacmanTypes.h"

#include <cstdint>
#include <vector>

namespace pacman {

class PacmanGame : public nse::IGame {
public:
    PacmanGame();
    ~PacmanGame() override;

    nse::GameId id() const override;
    bool configure(const nse::GameConfig& config) override;
    void reset(std::int32_t seed) override;
    bool input(const nse::InputEvent& event) override;
    void tick(float deltaSeconds) override;
    const nse::GameState& state() const override;
    bool save(std::vector<std::uint8_t>& output) const override;
    bool load(const std::vector<std::uint8_t>& input) override;

    // 供控制台 UI 与 WASM 桥接读取的扩展状态
    int lives() const { return lives_; }
    int dotsLeft() const { return dots_.count(); }
    bool won() const { return won_; }
    bool isAccelerateUnlocked() const { return accelerateUnlocked_; }
    bool isMoreLifeUnlocked() const { return moreLifeUnlocked_; }
    bool isCrossWallUnlocked() const { return crossWallUnlocked_; }
    bool isUnbeatableUnlocked() const { return unbeatableUnlocked_; }
    int crossWallCharges() const { return crossWallCharges_; }
    float unbeatableRemaining() const { return unbeatableTimer_; }
    const SkillTreeNode* skillTree() const { return skillRoot_; }
    char tileAt(int r, int c) const;
    Point pacmanPos() const { return pacmanPos_; }
    Point ghostPos(int index) const { return ghosts_[index]; }

private:
    void stepPacman();
    void stepGhosts();
    void checkCollisions();
    void checkSkillUnlocks();
    void updateSkillNodeFlag(const char* name, bool unlocked);
    bool canMoveTo(int r, int c, bool allowCrossWall) const;
    void resetPositions();
    void syncState();
    std::uint32_t nextRand();

    nse::GameConfig config_;
    nse::GameState state_;

    char grid_[kMapRows][kMapCols];
    DotLinkedList dots_;
    GridGraph graph_;

    Point pacmanPos_;
    nse::Direction direction_;
    nse::Direction nextDirection_;
    int lives_;
    bool won_;

    Point ghosts_[kGhostCount];
    Point ghostSpawns_[kGhostCount];

    float pacmanAccum_;
    float ghostAccum_;
    float invincibleTimer_;
    float unbeatableTimer_;

    bool accelerateUnlocked_;
    bool moreLifeUnlocked_;
    bool crossWallUnlocked_;
    bool unbeatableUnlocked_;
    int crossWallCharges_;

    SkillTreeNode* skillRoot_;
    std::uint32_t rngState_;
};

}  // namespace pacman
