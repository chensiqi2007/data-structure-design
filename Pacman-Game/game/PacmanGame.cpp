#include "game/PacmanGame.h"

#include <cmath>
#include <cstring>

namespace pacman {

namespace {

constexpr std::uint32_t kSaveMagic = 0x5041434Du;  // "PACM"
constexpr std::uint32_t kSaveVersion = 1u;

void directionDelta(nse::Direction dir, int& dr, int& dc) {
    dr = 0;
    dc = 0;
    switch (dir) {
        case nse::Direction::Up:
            dr = -1;
            break;
        case nse::Direction::Down:
            dr = 1;
            break;
        case nse::Direction::Left:
            dc = -1;
            break;
        case nse::Direction::Right:
            dc = 1;
            break;
        case nse::Direction::None:
            break;
    }
}

void writeU32(std::vector<std::uint8_t>& out, std::uint32_t v) {
    out.push_back(static_cast<std::uint8_t>(v & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 8) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 16) & 0xFFu));
    out.push_back(static_cast<std::uint8_t>((v >> 24) & 0xFFu));
}

bool readU32(const std::vector<std::uint8_t>& in, std::size_t& offset, std::uint32_t& v) {
    if (offset + 4 > in.size()) {
        return false;
    }
    v = static_cast<std::uint32_t>(in[offset]) |
        (static_cast<std::uint32_t>(in[offset + 1]) << 8) |
        (static_cast<std::uint32_t>(in[offset + 2]) << 16) |
        (static_cast<std::uint32_t>(in[offset + 3]) << 24);
    offset += 4;
    return true;
}

}  // namespace

PacmanGame::PacmanGame()
    : pacmanPos_(10, 10),
      direction_(nse::Direction::None),
      nextDirection_(nse::Direction::None),
      lives_(3),
      won_(false),
      pacmanAccum_(0.0f),
      ghostAccum_(0.0f),
      invincibleTimer_(0.0f),
      unbeatableTimer_(0.0f),
      accelerateUnlocked_(false),
      moreLifeUnlocked_(false),
      crossWallUnlocked_(false),
      unbeatableUnlocked_(false),
      crossWallCharges_(0),
      skillRoot_(nullptr),
      rngState_(20261204u) {
    config_.gridWidth = kMapCols;
    config_.gridHeight = kMapRows;
    config_.stepSeconds = 0.14f;
    ghostSpawns_[0] = Point(1, 2);
    ghostSpawns_[1] = Point(1, 17);
    ghostSpawns_[2] = Point(19, 2);
    ghostSpawns_[3] = Point(19, 17);
    reset(config_.seed);
}

PacmanGame::~PacmanGame() {
    SkillTree::free(skillRoot_);
    skillRoot_ = nullptr;
    dots_.free();
}

nse::GameId PacmanGame::id() const {
    return kPacmanGameId;
}

bool PacmanGame::configure(const nse::GameConfig& config) {
    if (config.gridWidth != kMapCols || config.gridHeight != kMapRows) {
        return false;
    }
    if (!std::isfinite(config.stepSeconds) || config.stepSeconds <= 0.0f || config.stepSeconds > 1.0f) {
        return false;
    }
    config_ = config;
    return true;
}

void PacmanGame::reset(std::int32_t seed) {
    rngState_ = (seed == 0) ? 20261204u : static_cast<std::uint32_t>(seed);

    const auto& mapSrc = defaultMapData();
    dots_.init();
    for (int i = 0; i < kMapRows; ++i) {
        for (int j = 0; j < kMapCols; ++j) {
            grid_[i][j] = mapSrc[i][j];
            if (grid_[i][j] == kTileDot) {
                dots_.insert(Dot(i, j));
            }
        }
    }
    graph_.init(grid_);

    resetPositions();
    lives_ = 3;
    won_ = false;
    pacmanAccum_ = 0.0f;
    ghostAccum_ = 0.0f;
    invincibleTimer_ = 0.0f;
    unbeatableTimer_ = 0.0f;

    accelerateUnlocked_ = false;
    moreLifeUnlocked_ = false;
    crossWallUnlocked_ = false;
    unbeatableUnlocked_ = false;
    crossWallCharges_ = 0;

    SkillTree::free(skillRoot_);
    skillRoot_ = SkillTree::createSampleTree();

    state_.gridWidth = kMapCols;
    state_.gridHeight = kMapRows;
    state_.score = 0;
    state_.moves = 0;
    state_.alive = true;
    syncState();
}

void PacmanGame::resetPositions() {
    pacmanPos_ = Point(10, 10);
    direction_ = nse::Direction::None;
    nextDirection_ = nse::Direction::None;
    for (int i = 0; i < kGhostCount; ++i) {
        ghosts_[i] = ghostSpawns_[i];
    }
}

bool PacmanGame::input(const nse::InputEvent& event) {
    if (!state_.alive) {
        return false;
    }
    if (event.type != nse::InputType::Direction || event.direction == nse::Direction::None) {
        return false;
    }
    nextDirection_ = event.direction;
    if (direction_ == nse::Direction::None) {
        direction_ = nextDirection_;
    }
    return true;
}

void PacmanGame::tick(float deltaSeconds) {
    if (!state_.alive || !std::isfinite(deltaSeconds) || deltaSeconds <= 0.0f) {
        return;
    }
    if (deltaSeconds > 0.25f) {
        deltaSeconds = 0.25f;
    }

    if (invincibleTimer_ > 0.0f) {
        invincibleTimer_ -= deltaSeconds;
        if (invincibleTimer_ < 0.0f) {
            invincibleTimer_ = 0.0f;
        }
    }
    if (unbeatableTimer_ > 0.0f) {
        unbeatableTimer_ -= deltaSeconds;
        if (unbeatableTimer_ < 0.0f) {
            unbeatableTimer_ = 0.0f;
        }
    }

    const float pacStep = accelerateUnlocked_ ? (config_.stepSeconds * 0.62f) : config_.stepSeconds;
    const float ghostStep = config_.stepSeconds * 2.0f;

    pacmanAccum_ += deltaSeconds;
    while (pacmanAccum_ >= pacStep && state_.alive) {
        pacmanAccum_ -= pacStep;
        stepPacman();
        checkCollisions();
    }

    ghostAccum_ += deltaSeconds;
    while (ghostAccum_ >= ghostStep && state_.alive) {
        ghostAccum_ -= ghostStep;
        stepGhosts();
        checkCollisions();
    }

    if (dots_.count() == 0 && state_.alive) {
        state_.alive = false;
        won_ = true;
    }

    syncState();
}

bool PacmanGame::canMoveTo(int r, int c, bool allowCrossWall) const {
    if (r < 0 || r >= kMapRows || c < 0 || c >= kMapCols) {
        return false;
    }
    if (grid_[r][c] != kTileWall) {
        return true;
    }
    // 穿墙技能仅允许穿过内部墙体，不允许穿出地图最外层边界
    if (allowCrossWall && r > 0 && r < kMapRows - 1 && c > 0 && c < kMapCols - 1) {
        return true;
    }
    return false;
}

void PacmanGame::stepPacman() {
    int dr = 0;
    int dc = 0;
    bool moved = false;

    if (nextDirection_ != nse::Direction::None) {
        directionDelta(nextDirection_, dr, dc);
        const int nr = pacmanPos_.r + dr;
        const int nc = pacmanPos_.c + dc;
        if (canMoveTo(nr, nc, crossWallCharges_ > 0)) {
            direction_ = nextDirection_;
            pacmanPos_ = Point(nr, nc);
            moved = true;
        }
    }

    if (!moved && direction_ != nse::Direction::None) {
        directionDelta(direction_, dr, dc);
        const int nr = pacmanPos_.r + dr;
        const int nc = pacmanPos_.c + dc;
        if (canMoveTo(nr, nc, crossWallCharges_ > 0)) {
            pacmanPos_ = Point(nr, nc);
            moved = true;
        }
    }

    if (!moved) {
        return;
    }

    ++state_.moves;

    if (grid_[pacmanPos_.r][pacmanPos_.c] == kTileWall && crossWallCharges_ > 0) {
        --crossWallCharges_;
    }

    if (grid_[pacmanPos_.r][pacmanPos_.c] == kTileDot) {
        if (dots_.remove(Dot(pacmanPos_.r, pacmanPos_.c))) {
            grid_[pacmanPos_.r][pacmanPos_.c] = kTileEmpty;
            state_.score += 10;
            checkSkillUnlocks();
        }
    }
}

void PacmanGame::stepGhosts() {
    static const int kDr[4] = {-1, 1, 0, 0};
    static const int kDc[4] = {0, 0, -1, 1};
    Point path[kMapRows * kMapCols];

    for (int i = 0; i < kGhostCount; ++i) {
        // 15% 概率轻微随机游走避免 4 个幽灵完全重叠，其余 85% 严格执行 BFS 最短路径追踪
        const bool randomStep = (nextRand() % 100u) < 15u;
        if (!randomStep) {
            int pathLen = 0;
            if (graph_.bfsPath(ghosts_[i], pacmanPos_, path, &pathLen) > 0 && pathLen > 1) {
                ghosts_[i] = path[1];
                continue;
            }
        }

        Point candidates[4];
        int candCount = 0;
        for (int d = 0; d < 4; ++d) {
            const int nr = ghosts_[i].r + kDr[d];
            const int nc = ghosts_[i].c + kDc[d];
            if (canMoveTo(nr, nc, false)) {
                candidates[candCount++] = Point(nr, nc);
            }
        }
        if (candCount > 0) {
            ghosts_[i] = candidates[nextRand() % static_cast<std::uint32_t>(candCount)];
        }
    }
}

void PacmanGame::checkCollisions() {
    if (!state_.alive) {
        return;
    }
    for (int i = 0; i < kGhostCount; ++i) {
        if (ghosts_[i] == pacmanPos_) {
            if (unbeatableTimer_ > 0.0f) {
                ghosts_[i] = ghostSpawns_[i];
                state_.score += 50;
                checkSkillUnlocks();
                continue;
            }
            if (invincibleTimer_ > 0.0f) {
                return;
            }
            --lives_;
            if (lives_ <= 0) {
                lives_ = 0;
                state_.alive = false;
                won_ = false;
                return;
            }
            resetPositions();
            invincibleTimer_ = 1.5f;
            return;
        }
    }
}

void PacmanGame::updateSkillNodeFlag(const char* name, bool unlocked) {
    if (skillRoot_ == nullptr || name == nullptr) {
        return;
    }
    SkillTreeNode* stack[32];
    int top = 0;
    stack[top++] = skillRoot_;
    while (top > 0) {
        SkillTreeNode* node = stack[--top];
        if (std::strcmp(node->name, name) == 0) {
            node->unlocked = unlocked;
            return;
        }
        if (node->right != nullptr && top < 32) {
            stack[top++] = node->right;
        }
        if (node->left != nullptr && top < 32) {
            stack[top++] = node->left;
        }
    }
}

void PacmanGame::checkSkillUnlocks() {
    if (!accelerateUnlocked_ && state_.score >= 100) {
        accelerateUnlocked_ = true;
        updateSkillNodeFlag("Accelerate", true);
    }
    if (!moreLifeUnlocked_ && state_.score >= 250) {
        moreLifeUnlocked_ = true;
        ++lives_;
        updateSkillNodeFlag("More One Life", true);
    }
    if (!crossWallUnlocked_ && state_.score >= 400) {
        crossWallUnlocked_ = true;
        crossWallCharges_ = 1;
        updateSkillNodeFlag("Cross Wall", true);
    }
    if (!unbeatableUnlocked_ && state_.score >= 600) {
        unbeatableUnlocked_ = true;
        unbeatableTimer_ = 5.0f;
        updateSkillNodeFlag("Unbeatable", true);
    }
}

char PacmanGame::tileAt(int r, int c) const {
    if (r < 0 || r >= kMapRows || c < 0 || c >= kMapCols) {
        return kTileWall;
    }
    return grid_[r][c];
}

void PacmanGame::syncState() {
    state_.ids.clear();
    state_.positions.clear();
    state_.colors.clear();
    state_.flags.clear();

    std::int32_t nextId = 1;
    // 1. 墙体
    for (int r = 0; r < kMapRows; ++r) {
        for (int c = 0; c < kMapCols; ++c) {
            if (grid_[r][c] == kTileWall) {
                state_.ids.push_back(nextId++);
                state_.positions.push_back(static_cast<float>(c));
                state_.positions.push_back(static_cast<float>(r));
                state_.colors.push_back(0);
                state_.flags.push_back(kFlagWall);
            }
        }
    }

    // 2. 豆子（直接遍历单链表）
    dots_.forEach([&](Dot d) {
        state_.ids.push_back(nextId++);
        state_.positions.push_back(static_cast<float>(d.c));
        state_.positions.push_back(static_cast<float>(d.r));
        state_.colors.push_back(1);
        state_.flags.push_back(kFlagDot);
    });

    // 3. Pacman（无敌状态颜色为 5，普通为 2）
    state_.ids.push_back(nextId++);
    state_.positions.push_back(static_cast<float>(pacmanPos_.c));
    state_.positions.push_back(static_cast<float>(pacmanPos_.r));
    state_.colors.push_back(unbeatableTimer_ > 0.0f ? 5 : 2);
    state_.flags.push_back(kFlagPacman);

    // 4. 4 个幽灵（颜色 0..3）
    for (int i = 0; i < kGhostCount; ++i) {
        state_.ids.push_back(nextId++);
        state_.positions.push_back(static_cast<float>(ghosts_[i].c));
        state_.positions.push_back(static_cast<float>(ghosts_[i].r));
        state_.colors.push_back(i);
        state_.flags.push_back(kFlagGhost);
    }
}

const nse::GameState& PacmanGame::state() const {
    return state_;
}

bool PacmanGame::save(std::vector<std::uint8_t>& output) const {
    output.clear();
    writeU32(output, kSaveMagic);
    writeU32(output, kSaveVersion);
    writeU32(output, static_cast<std::uint32_t>(pacmanPos_.r));
    writeU32(output, static_cast<std::uint32_t>(pacmanPos_.c));
    writeU32(output, static_cast<std::uint32_t>(state_.score));
    writeU32(output, static_cast<std::uint32_t>(lives_));
    writeU32(output, static_cast<std::uint32_t>(state_.alive ? 1 : 0));
    writeU32(output, static_cast<std::uint32_t>(won_ ? 1 : 0));
    for (int i = 0; i < kGhostCount; ++i) {
        writeU32(output, static_cast<std::uint32_t>(ghosts_[i].r));
        writeU32(output, static_cast<std::uint32_t>(ghosts_[i].c));
    }
    const std::uint32_t skillMask =
        (accelerateUnlocked_ ? 1u : 0u) |
        (moreLifeUnlocked_ ? 2u : 0u) |
        (crossWallUnlocked_ ? 4u : 0u) |
        (unbeatableUnlocked_ ? 8u : 0u);
    writeU32(output, skillMask);
    writeU32(output, static_cast<std::uint32_t>(crossWallCharges_));
    writeU32(output, static_cast<std::uint32_t>(dots_.count()));
    dots_.forEach([&](Dot d) {
        writeU32(output, static_cast<std::uint32_t>(d.r));
        writeU32(output, static_cast<std::uint32_t>(d.c));
    });
    return true;
}

bool PacmanGame::load(const std::vector<std::uint8_t>& input) {
    std::size_t off = 0;
    std::uint32_t magic = 0, version = 0;
    if (!readU32(input, off, magic) || !readU32(input, off, version) ||
        magic != kSaveMagic || version != kSaveVersion) {
        return false;
    }

    std::uint32_t pr = 0, pc = 0, sc = 0, lv = 0, al = 0, wn = 0;
    if (!readU32(input, off, pr) || !readU32(input, off, pc) ||
        !readU32(input, off, sc) || !readU32(input, off, lv) ||
        !readU32(input, off, al) || !readU32(input, off, wn)) {
        return false;
    }

    Point loadedGhosts[kGhostCount];
    for (int i = 0; i < kGhostCount; ++i) {
        std::uint32_t gr = 0, gc = 0;
        if (!readU32(input, off, gr) || !readU32(input, off, gc)) {
            return false;
        }
        loadedGhosts[i] = Point(static_cast<int>(gr), static_cast<int>(gc));
    }

    std::uint32_t skillMask = 0, charges = 0, dotCount = 0;
    if (!readU32(input, off, skillMask) || !readU32(input, off, charges) ||
        !readU32(input, off, dotCount)) {
        return false;
    }

    const auto& mapSrc = defaultMapData();
    for (int r = 0; r < kMapRows; ++r) {
        for (int c = 0; c < kMapCols; ++c) {
            grid_[r][c] = (mapSrc[r][c] == kTileWall) ? kTileWall : kTileEmpty;
        }
    }
    dots_.init();
    for (std::uint32_t i = 0; i < dotCount; ++i) {
        std::uint32_t dr = 0, dc = 0;
        if (!readU32(input, off, dr) || !readU32(input, off, dc)) {
            return false;
        }
        if (dr < static_cast<std::uint32_t>(kMapRows) &&
            dc < static_cast<std::uint32_t>(kMapCols)) {
            grid_[dr][dc] = kTileDot;
            dots_.insert(Dot(static_cast<int>(dr), static_cast<int>(dc)));
        }
    }

    pacmanPos_ = Point(static_cast<int>(pr), static_cast<int>(pc));
    state_.score = static_cast<int>(sc);
    lives_ = static_cast<int>(lv);
    state_.alive = (al != 0);
    won_ = (wn != 0);
    for (int i = 0; i < kGhostCount; ++i) {
        ghosts_[i] = loadedGhosts[i];
    }

    accelerateUnlocked_ = (skillMask & 1u) != 0;
    moreLifeUnlocked_ = (skillMask & 2u) != 0;
    crossWallUnlocked_ = (skillMask & 4u) != 0;
    unbeatableUnlocked_ = (skillMask & 8u) != 0;
    crossWallCharges_ = static_cast<int>(charges);

    updateSkillNodeFlag("Accelerate", accelerateUnlocked_);
    updateSkillNodeFlag("More One Life", moreLifeUnlocked_);
    updateSkillNodeFlag("Cross Wall", crossWallUnlocked_);
    updateSkillNodeFlag("Unbeatable", unbeatableUnlocked_);

    syncState();
    return true;
}

std::uint32_t PacmanGame::nextRand() {
    rngState_ ^= rngState_ << 13;
    rngState_ ^= rngState_ >> 17;
    rngState_ ^= rngState_ << 5;
    return rngState_;
}

}  // namespace pacman
