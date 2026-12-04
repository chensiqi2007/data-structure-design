#include "ds/CircularQueue.hpp"
#include "ds/DotLinkedList.h"
#include "ds/GridGraph.h"
#include "ds/SeqList.hpp"
#include "ds/SkillTree.h"
#include "ds/Sorts.hpp"
#include "game/Leaderboard.h"
#include "game/PacmanGame.h"
#include "game/PacmanTypes.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

int gFailCount = 0;

void check(bool cond, const char* msg) {
    if (!cond) {
        std::printf("[FAIL] %s\n", msg);
        ++gFailCount;
    }
}

void testLinkedList() {
    pacman::DotLinkedList list;
    list.init();
    check(list.count() == 0, "DotLinkedList init count == 0");

    for (int i = 0; i < 10; ++i) {
        check(list.insert(pacman::Dot(i, i + 1)), "DotLinkedList insert");
    }
    check(list.count() == 10, "DotLinkedList count == 10");
    check(list.contains(pacman::Dot(5, 6)), "DotLinkedList contains existing");
    check(!list.contains(pacman::Dot(99, 99)), "DotLinkedList not contains missing");

    int visited = 0;
    list.forEach([&](pacman::Dot) { ++visited; });
    check(visited == 10, "DotLinkedList forEach visits all 10");

    check(list.remove(pacman::Dot(0, 1)), "DotLinkedList remove tail");
    check(list.remove(pacman::Dot(9, 10)), "DotLinkedList remove head");
    check(list.remove(pacman::Dot(5, 6)), "DotLinkedList remove middle");
    check(!list.remove(pacman::Dot(5, 6)), "DotLinkedList remove duplicate returns false");
    check(list.count() == 7, "DotLinkedList count == 7 after removals");

    list.free();
    check(list.count() == 0, "DotLinkedList count == 0 after free");
}

void testCircularQueue() {
    pacman::CircularQueue<int, 5> q;  // 容量 5，最多存 4 个
    q.init();
    check(q.empty(), "CircularQueue initially empty");
    check(!q.full(), "CircularQueue initially not full");

    for (int i = 1; i <= 4; ++i) {
        check(q.push(i * 10), "CircularQueue push within capacity");
    }
    check(q.full(), "CircularQueue full at 4 items");
    check(!q.push(50), "CircularQueue push when full returns false");

    int out = 0;
    check(q.pop(out) && out == 10, "CircularQueue pop 10");
    check(q.pop(out) && out == 20, "CircularQueue pop 20");
    check(q.size() == 2, "CircularQueue size == 2");

    // 绕回测试
    check(q.push(50), "CircularQueue wrap push 50");
    check(q.push(60), "CircularQueue wrap push 60");
    check(q.full(), "CircularQueue full again after wrap");

    int expected[4] = {30, 40, 50, 60};
    for (int i = 0; i < 4; ++i) {
        check(q.pop(out) && out == expected[i], "CircularQueue FIFO order after wrap");
    }
    check(q.empty(), "CircularQueue empty after draining");
    check(!q.pop(out), "CircularQueue pop empty returns false");
}

void testGridGraphBfs() {
    pacman::GridGraph graph;
    graph.initFromStrings(pacman::defaultMapData());

    pacman::Point path[pacman::kMapRows * pacman::kMapCols];
    int pathLen = 0;

    // 起点终点相同
    int len = graph.bfsPath(pacman::Point(10, 10), pacman::Point(10, 10), path, &pathLen);
    check(len == 1 && pathLen == 1, "GridGraph BFS same start/target len == 1");

    // 可达路径（相邻格）
    len = graph.bfsPath(pacman::Point(10, 10), pacman::Point(10, 12), path, &pathLen);
    check(len == 3 && pathLen == 3, "GridGraph BFS straight 2-step len == 3");
    check(path[0] == pacman::Point(10, 10) && path[2] == pacman::Point(10, 12),
          "GridGraph BFS endpoints match");

    // 不可达路径（终点在墙上）
    len = graph.bfsPath(pacman::Point(10, 10), pacman::Point(0, 0), path, &pathLen);
    check(len == 0 && pathLen == 0, "GridGraph BFS wall target returns 0");

    // 广度优先遍历序列
    pacman::Point order[pacman::kMapRows * pacman::kMapCols];
    const int visitedCount = graph.bfsTraverseOrder(pacman::Point(10, 10), order, pacman::kMapRows * pacman::kMapCols);
    check(visitedCount > 50, "GridGraph BFS traverse visits reachable map");
    check(order[0] == pacman::Point(10, 10), "GridGraph BFS traverse starts at origin");
}

void testSeqListAndSorts() {
    pacman::SeqList<pacman::LeaderboardEntry, 8> list;
    list.init();
    check(list.empty(), "SeqList init empty");

    list.append(pacman::LeaderboardEntry("Alice", 120));
    list.append(pacman::LeaderboardEntry("Bob", 200));
    list.append(pacman::LeaderboardEntry("Carol", 150));
    list.insert(1, pacman::LeaderboardEntry("Dave", 200));
    check(list.size() == 4, "SeqList size == 4");

    pacman::LeaderboardEntry copy1[4], copy2[4], copy3[4];
    for (int i = 0; i < 4; ++i) {
        copy1[i] = list[i];
        copy2[i] = list[i];
        copy3[i] = list[i];
    }

    pacman::bubbleSort(copy1, 4);
    pacman::selectionSort(copy2, 4);
    pacman::quickSort(copy3, 4);

    // 期望顺序: Bob(200), Dave(200), Carol(150), Alice(120)
    check(std::strcmp(copy1[0].name, "Bob") == 0 && copy1[0].score == 200, "Sort #1 Bob");
    check(std::strcmp(copy1[1].name, "Dave") == 0 && copy1[1].score == 200, "Sort #2 Dave");
    check(std::strcmp(copy1[2].name, "Carol") == 0 && copy1[2].score == 150, "Sort #3 Carol");
    check(std::strcmp(copy1[3].name, "Alice") == 0 && copy1[3].score == 120, "Sort #4 Alice");

    for (int i = 0; i < 4; ++i) {
        check(std::strcmp(copy1[i].name, copy2[i].name) == 0 && copy1[i].score == copy2[i].score,
              "bubbleSort matches selectionSort");
        check(std::strcmp(copy1[i].name, copy3[i].name) == 0 && copy1[i].score == copy3[i].score,
              "bubbleSort matches quickSort");
    }

    // 排行榜文件持久化测试
    pacman::Leaderboard lb;
    lb.addScore("Tester", 350);
    const char* tmpPath = "test_lb_tmp.txt";
    check(lb.saveToFile(tmpPath), "Leaderboard saveToFile");
    pacman::Leaderboard lbLoaded;
    check(lbLoaded.loadFromFile(tmpPath), "Leaderboard loadFromFile");
    check(std::strcmp(lbLoaded.at(0).name, "Tester") == 0 && lbLoaded.at(0).score == 350,
          "Leaderboard loaded top entry matches");
    std::remove(tmpPath);
}

void testSkillTree() {
    check(pacman::SkillTree::count(nullptr) == 0, "SkillTree empty count == 0");
    check(pacman::SkillTree::depth(nullptr) == 0, "SkillTree empty depth == 0");
    check(pacman::SkillTree::leafCount(nullptr) == 0, "SkillTree empty leafCount == 0");

    pacman::SkillTreeNode* root = pacman::SkillTree::createSampleTree();
    check(pacman::SkillTree::count(root) == 7, "SkillTree sample count == 7");
    check(pacman::SkillTree::depth(root) == 3, "SkillTree sample depth == 3");
    check(pacman::SkillTree::leafCount(root) == 4, "SkillTree sample leafCount == 4");

    int preCount = 0;
    pacman::SkillTree::preorder(root, [&](const pacman::SkillTreeNode* node) {
        if (preCount == 0) {
            check(std::strcmp(node->name, "RootSkill") == 0, "SkillTree preorder starts with RootSkill");
        }
        ++preCount;
    });
    check(preCount == 7, "SkillTree preorder visits 7 nodes");

    pacman::SkillTree::free(root);
}

void testPacmanGame() {
    pacman::PacmanGame game;
    nse::GameConfig badCfg;
    badCfg.gridWidth = 10;
    badCfg.gridHeight = 10;
    check(!game.configure(badCfg), "PacmanGame rejects invalid grid dimensions");

    nse::GameConfig cfg;
    cfg.gridWidth = pacman::kMapCols;
    cfg.gridHeight = pacman::kMapRows;
    cfg.stepSeconds = 0.1f;
    check(game.configure(cfg), "PacmanGame accepts valid config");
    game.reset(12345);

    int expectedDots = 0;
    const auto& mapSrc = pacman::defaultMapData();
    for (int r = 0; r < pacman::kMapRows; ++r) {
        for (int c = 0; c < pacman::kMapCols; ++c) {
            if (mapSrc[r][c] == pacman::kTileDot) {
                ++expectedDots;
            }
        }
    }
    check(game.dotsLeft() == expectedDots, "PacmanGame initial dotsLeft matches map '.' count");
    check(game.lives() == 3, "PacmanGame initial lives == 3");
    check(game.state().alive, "PacmanGame initially alive");

    // 移动吃豆测试
    nse::InputEvent moveRight;
    moveRight.type = nse::InputType::Direction;
    moveRight.direction = nse::Direction::Right;
    check(game.input(moveRight), "PacmanGame accepts Right direction");
    game.tick(0.11f);
    check(game.state().score == 10, "PacmanGame eating first dot scores 10");
    check(game.dotsLeft() == expectedDots - 1, "PacmanGame dotsLeft decrements after eating");

    // save & load 一致性
    std::vector<std::uint8_t> saved;
    check(game.save(saved), "PacmanGame save succeeds");
    pacman::PacmanGame loaded;
    check(loaded.load(saved), "PacmanGame load succeeds");
    check(loaded.state().score == game.state().score, "Loaded score matches");
    check(loaded.dotsLeft() == game.dotsLeft(), "Loaded dotsLeft matches");
    check(loaded.pacmanPos() == game.pacmanPos(), "Loaded pacmanPos matches");
}

}  // namespace

int main() {
    testLinkedList();
    testCircularQueue();
    testGridGraphBfs();
    testSeqListAndSorts();
    testSkillTree();
    testPacmanGame();

    if (gFailCount == 0) {
        std::printf("[PASS] All data structure tests passed.\n");
        return 0;
    }
    std::printf("[FAIL] %d test(s) failed.\n", gFailCount);
    return 1;
}
