#include "game/Leaderboard.h"

#include <cstdio>
#include <cstring>

namespace pacman {

Leaderboard::Leaderboard() {
    initDefault();
}

void Leaderboard::initDefault() {
    list_.init();
    list_.append(LeaderboardEntry("Alice", 120));
    list_.append(LeaderboardEntry("Bob", 200));
    list_.append(LeaderboardEntry("Carol", 150));
    list_.append(LeaderboardEntry("Test", 0));
    sort();
}

bool Leaderboard::addScore(const char* name, int score) {
    if (name == nullptr || name[0] == '\0') {
        name = "You";
    }
    LeaderboardEntry entry(name, score);

    // 若玩家已存在且本次分数更高则更新，否则作为新记录插入/淘汰末位
    for (std::size_t i = 0; i < list_.size(); ++i) {
        if (std::strcmp(list_[i].name, entry.name) == 0) {
            if (score > list_[i].score) {
                list_[i].score = score;
            }
            sort();
            return true;
        }
    }

    if (!list_.full()) {
        list_.append(entry);
        sort();
        return true;
    }

    sort();
    const std::size_t last = list_.size() - 1;
    if (leaderboardComesBefore(entry, list_[last])) {
        list_[last] = entry;
        sort();
        return true;
    }
    return false;
}

void Leaderboard::sort() {
    sortLeaderboard(list_.data(), list_.size());
}

bool Leaderboard::loadFromFile(const char* path) {
    if (path == nullptr) {
        return false;
    }
    std::FILE* fp = std::fopen(path, "r");
    if (fp == nullptr) {
        return false;
    }

    SeqList<LeaderboardEntry, kLeaderboardCapacity> loaded;
    loaded.init();
    char nameBuf[64];
    int scoreVal = 0;
    while (std::fscanf(fp, "%63s %d", nameBuf, &scoreVal) == 2) {
        if (!loaded.full()) {
            loaded.append(LeaderboardEntry(nameBuf, scoreVal));
        }
    }
    std::fclose(fp);

    if (loaded.size() == 0) {
        return false;
    }
    list_ = loaded;
    sort();
    return true;
}

bool Leaderboard::saveToFile(const char* path) const {
    if (path == nullptr) {
        return false;
    }
    std::FILE* fp = std::fopen(path, "w");
    if (fp == nullptr) {
        return false;
    }
    for (std::size_t i = 0; i < list_.size(); ++i) {
        std::fprintf(fp, "%s %d\n", list_[i].name, list_[i].score);
    }
    std::fclose(fp);
    return true;
}

}  // namespace pacman
