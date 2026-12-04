#pragma once

#include "engine/GameTypes.h"

#include <cstdint>
#include <vector>

namespace nse {

class IGame {
public:
    virtual ~IGame() {}

    virtual GameId id() const = 0;
    virtual bool configure(const GameConfig& config) = 0;
    virtual void reset(std::int32_t seed) = 0;
    virtual bool input(const InputEvent& event) = 0;
    virtual void tick(float deltaSeconds) = 0;
    virtual const GameState& state() const = 0;
    virtual bool save(std::vector<std::uint8_t>& output) const = 0;
    virtual bool load(const std::vector<std::uint8_t>& input) = 0;
};

}  // namespace nse
