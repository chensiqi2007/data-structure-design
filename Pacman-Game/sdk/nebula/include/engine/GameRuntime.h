#pragma once

#include "engine/GameRegistry.h"

#include <cstdint>
#include <memory>

namespace nse {

class GameRuntime {
public:
    static GameRuntime& instance();

    bool create(GameId id, const GameConfig& config);
    void destroy();
    bool reset(std::int32_t seed);
    bool input(const InputEvent& event);
    bool tick(float deltaSeconds);
    bool save(std::vector<std::uint8_t>& output) const;
    bool load(const std::vector<std::uint8_t>& input);

    GameId id() const;
    const GameState& state() const;
    bool active() const { return game_ != nullptr; }

private:
    GameRuntime();

    std::unique_ptr<IGame> game_;
    GameState emptyState_;
};

}  // namespace nse
