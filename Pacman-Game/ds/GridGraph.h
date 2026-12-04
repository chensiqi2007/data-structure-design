#pragma once

namespace pacman {

constexpr int kMapRows = 21;
constexpr int kMapCols = 20;
constexpr char kTileWall = '#';
constexpr char kTileDot = '.';
constexpr char kTileEmpty = ' ';
constexpr char kTilePacman = 'P';
constexpr char kTileGhost = 'G';

struct Point {
    int r;
    int c;

    Point() : r(0), c(0) {}
    Point(int row, int col) : r(row), c(col) {}

    bool operator==(const Point& other) const {
        return r == other.r && c == other.c;
    }
};

class GridGraph {
public:
    GridGraph();

    void init(const char grid[kMapRows][kMapCols]);
    void initFromStrings(const char grid[kMapRows][kMapCols + 1]);

    // BFS 查找最短路径，返回路径长度（不可达返回 0）
    int bfsPath(Point start, Point target, Point* path, int* pathLen) const;

    // 广度优先遍历，输出从 start 可达的所有格子顺序，返回访问数量
    int bfsTraverseOrder(Point start, Point* order, int maxOrder) const;

private:
    bool inBounds(int r, int c) const;
    bool isWalkable(int r, int c) const;

    int bfsCore(Point start,
                Point target,
                int vis[kMapRows][kMapCols],
                Point pre[kMapRows][kMapCols]) const;

    static int backtrackPath(Point start,
                             Point target,
                             const Point pre[kMapRows][kMapCols],
                             Point* path);

    char grid_[kMapRows][kMapCols];
};

}  // namespace pacman
