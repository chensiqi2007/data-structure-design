#include "bridge/PacmanExports.h"

#include "ds/SkillTree.h"
#include "game/Leaderboard.h"
#include "game/PacmanGame.h"

namespace {

pacman::PacmanGame& gameInstance() {
    static pacman::PacmanGame g;
    return g;
}

pacman::Leaderboard& leaderboardInstance() {
    static pacman::Leaderboard lb;
    return lb;
}

}  // namespace

extern "C" {

void PAC_CALL pac_init(int32_t seed) {
    nse::GameConfig cfg;
    cfg.gridWidth = pacman::kMapCols;
    cfg.gridHeight = pacman::kMapRows;
    cfg.stepSeconds = 0.14f;
    gameInstance().configure(cfg);
    gameInstance().reset(seed);
}

void PAC_CALL pac_reset(int32_t seed) {
    gameInstance().reset(seed);
}

int32_t PAC_CALL pac_input_direction(int32_t direction) {
    if (direction < 1 || direction > 4) {
        return 0;
    }
    nse::InputEvent ev;
    ev.type = nse::InputType::Direction;
    ev.direction = static_cast<nse::Direction>(direction);
    return gameInstance().input(ev) ? 1 : 0;
}

void PAC_CALL pac_tick(float deltaSeconds) {
    gameInstance().tick(deltaSeconds);
}

int32_t PAC_CALL pac_entity_count(void) {
    return gameInstance().state().entityCount();
}

const float* PAC_CALL pac_positions_ptr(void) {
    const auto& pos = gameInstance().state().positions;
    return pos.empty() ? nullptr : pos.data();
}

const int32_t* PAC_CALL pac_colors_ptr(void) {
    const auto& col = gameInstance().state().colors;
    return col.empty() ? nullptr : col.data();
}

const uint8_t* PAC_CALL pac_flags_ptr(void) {
    const auto& flg = gameInstance().state().flags;
    return flg.empty() ? nullptr : flg.data();
}

int32_t PAC_CALL pac_grid_width(void) {
    return gameInstance().state().gridWidth;
}

int32_t PAC_CALL pac_grid_height(void) {
    return gameInstance().state().gridHeight;
}

int32_t PAC_CALL pac_score(void) {
    return gameInstance().state().score;
}

int32_t PAC_CALL pac_lives(void) {
    return gameInstance().lives();
}

int32_t PAC_CALL pac_dots_left(void) {
    return gameInstance().dotsLeft();
}

int32_t PAC_CALL pac_alive(void) {
    return gameInstance().state().alive ? 1 : 0;
}

int32_t PAC_CALL pac_won(void) {
    return gameInstance().won() ? 1 : 0;
}

int32_t PAC_CALL pac_skill_mask(void) {
    const auto& g = gameInstance();
    int32_t mask = 0;
    if (g.isAccelerateUnlocked()) mask |= 1;
    if (g.isMoreLifeUnlocked()) mask |= 2;
    if (g.isCrossWallUnlocked()) mask |= 4;
    if (g.isUnbeatableUnlocked()) mask |= 8;
    return mask;
}

int32_t PAC_CALL pac_cross_wall_charges(void) {
    return gameInstance().crossWallCharges();
}

float PAC_CALL pac_unbeatable_remaining(void) {
    return gameInstance().unbeatableRemaining();
}

int32_t PAC_CALL pac_skill_tree_count(void) {
    return pacman::SkillTree::count(gameInstance().skillTree());
}

int32_t PAC_CALL pac_skill_tree_depth(void) {
    return pacman::SkillTree::depth(gameInstance().skillTree());
}

int32_t PAC_CALL pac_skill_tree_leaf_count(void) {
    return pacman::SkillTree::leafCount(gameInstance().skillTree());
}

void PAC_CALL pac_lb_init_default(void) {
    leaderboardInstance().initDefault();
}

int32_t PAC_CALL pac_lb_add(const char* name, int32_t score) {
    return leaderboardInstance().addScore(name, score) ? 1 : 0;
}

int32_t PAC_CALL pac_lb_count(void) {
    return static_cast<int32_t>(leaderboardInstance().size());
}

const char* PAC_CALL pac_lb_name(int32_t index) {
    if (index < 0 || static_cast<std::size_t>(index) >= leaderboardInstance().size()) {
        return "";
    }
    return leaderboardInstance().at(static_cast<std::size_t>(index)).name;
}

int32_t PAC_CALL pac_lb_score(int32_t index) {
    if (index < 0 || static_cast<std::size_t>(index) >= leaderboardInstance().size()) {
        return 0;
    }
    return leaderboardInstance().at(static_cast<std::size_t>(index)).score;
}

}  // extern "C"
