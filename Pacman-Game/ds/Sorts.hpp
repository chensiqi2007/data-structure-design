#pragma once

#include <cstddef>
#include <cstring>

namespace pacman {

constexpr std::size_t kNameLen = 16;

struct LeaderboardEntry {
    char name[kNameLen];
    int score;

    LeaderboardEntry() : score(0) {
        name[0] = '\0';
    }

    LeaderboardEntry(const char* playerName, int playerScore) : score(playerScore) {
        if (playerName != nullptr) {
            std::strncpy(name, playerName, kNameLen - 1);
            name[kNameLen - 1] = '\0';
        } else {
            name[0] = '\0';
        }
    }
};

// 返回 true 表示 a 应排在 b 前面（分数降序，同分按名字字典序升序）
inline bool leaderboardComesBefore(const LeaderboardEntry& a, const LeaderboardEntry& b) {
    if (a.score != b.score) {
        return a.score > b.score;
    }
    return std::strcmp(a.name, b.name) < 0;
}

template <typename T>
inline void swapEntry(T& a, T& b) {
    T tmp = a;
    a = b;
    b = tmp;
}

// 1. 冒泡排序
inline void bubbleSort(LeaderboardEntry* arr, std::size_t n) {
    if (arr == nullptr || n < 2) {
        return;
    }
    for (std::size_t i = 0; i + 1 < n; ++i) {
        bool swapped = false;
        for (std::size_t j = 0; j + 1 < n - i; ++j) {
            if (leaderboardComesBefore(arr[j + 1], arr[j])) {
                swapEntry(arr[j], arr[j + 1]);
                swapped = true;
            }
        }
        if (!swapped) {
            break;
        }
    }
}

// 2. 选择排序
inline void selectionSort(LeaderboardEntry* arr, std::size_t n) {
    if (arr == nullptr || n < 2) {
        return;
    }
    for (std::size_t i = 0; i + 1 < n; ++i) {
        std::size_t best = i;
        for (std::size_t j = i + 1; j < n; ++j) {
            if (leaderboardComesBefore(arr[j], arr[best])) {
                best = j;
            }
        }
        if (best != i) {
            swapEntry(arr[i], arr[best]);
        }
    }
}

namespace detail {
inline void quickSortRange(LeaderboardEntry* arr, int left, int right) {
    if (left >= right) {
        return;
    }
    const LeaderboardEntry pivot = arr[left + (right - left) / 2];
    int i = left;
    int j = right;
    while (i <= j) {
        while (leaderboardComesBefore(arr[i], pivot)) {
            ++i;
        }
        while (leaderboardComesBefore(pivot, arr[j])) {
            --j;
        }
        if (i <= j) {
            swapEntry(arr[i], arr[j]);
            ++i;
            --j;
        }
    }
    if (left < j) {
        quickSortRange(arr, left, j);
    }
    if (i < right) {
        quickSortRange(arr, i, right);
    }
}
}  // namespace detail

// 3. 快速排序
inline void quickSort(LeaderboardEntry* arr, std::size_t n) {
    if (arr == nullptr || n < 2) {
        return;
    }
    detail::quickSortRange(arr, 0, static_cast<int>(n - 1));
}

// 游戏默认排序入口（使用快速排序）
inline void sortLeaderboard(LeaderboardEntry* arr, std::size_t n) {
    quickSort(arr, n);
}

}  // namespace pacman
