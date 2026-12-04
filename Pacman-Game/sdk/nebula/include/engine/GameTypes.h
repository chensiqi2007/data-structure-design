#pragma once

#include <cstdint>
#include <vector>

namespace nse {

enum class GameId : std::int32_t {
    None = 0,
    Snake = 1,
    Match3 = 2
};

enum class InputType : std::int32_t {
    None = 0,
    Direction = 1,
    Select = 2,
    Action = 3
};

enum class Direction : std::int32_t {
    None = 0,
    Up = 1,
    Down = 2,
    Left = 3,
    Right = 4
};

struct InputEvent {
    InputType type;
    Direction direction;
    std::int32_t x;
    std::int32_t y;

    InputEvent()
        : type(InputType::None),
          direction(Direction::None),
          x(0),
          y(0) {}
};

struct GameConfig {
    std::int32_t gridWidth;
    std::int32_t gridHeight;
    std::int32_t seed;
    float stepSeconds;
    std::int32_t colorCount;
    std::int32_t maxBody;

    GameConfig()
        : gridWidth(24),
          gridHeight(18),
          seed(20261204),
          stepSeconds(0.12f),
          colorCount(5),
          maxBody(1024) {}
};

struct GameState {
    std::vector<std::int32_t> ids;
    std::vector<float> positions;
    std::vector<std::int32_t> colors;
    std::vector<std::uint8_t> flags;
    std::int32_t gridWidth;
    std::int32_t gridHeight;
    std::int32_t score;
    std::int32_t moves;
    bool alive;

    GameState()
        : gridWidth(0),
          gridHeight(0),
          score(0),
          moves(0),
          alive(false) {}

    std::int32_t entityCount() const { return static_cast<std::int32_t>(ids.size()); }
};

struct GameDescriptor {
    GameId id;
    const char* codeName;
    const char* displayName;
    const char* category;
    std::int32_t defaultWidth;
    std::int32_t defaultHeight;
};

}  // namespace nse
