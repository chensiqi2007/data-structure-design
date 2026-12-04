#pragma once

#include "ds/SeqList.hpp"
#include "ds/Sorts.hpp"

#include <cstddef>

namespace pacman {

constexpr std::size_t kLeaderboardCapacity = 16;

class Leaderboard {
public:
    Leaderboard();

    void initDefault();
    bool addScore(const char* name, int score);
    void sort();

    bool loadFromFile(const char* path);
    bool saveToFile(const char* path) const;

    std::size_t size() const { return list_.size(); }
    const LeaderboardEntry& at(std::size_t index) const { return list_[index]; }
    const LeaderboardEntry* data() const { return list_.data(); }

private:
    SeqList<LeaderboardEntry, kLeaderboardCapacity> list_;
};

}  // namespace pacman
