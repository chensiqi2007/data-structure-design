#pragma once

#include "engine/IGame.h"

#include <cstddef>
#include <memory>
#include <vector>

namespace nse {

class GameRegistry {
public:
    static GameRegistry& instance();

    std::size_t count() const;
    const GameDescriptor& descriptor(std::size_t index) const;
    GameId id(std::size_t index) const;
    std::size_t indexOf(GameId id) const;
    std::unique_ptr<IGame> create(GameId id) const;

private:
    GameRegistry();

    std::vector<GameDescriptor> descriptors_;
};

}  // namespace nse
