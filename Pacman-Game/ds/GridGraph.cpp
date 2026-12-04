#include "ds/GridGraph.h"
#include "ds/CircularQueue.hpp"

namespace pacman {

namespace {
constexpr int kDirDr[4] = {-1, 1, 0, 0};
constexpr int kDirDc[4] = {0, 0, -1, 1};
}  // namespace

GridGraph::GridGraph() {
    for (int i = 0; i < kMapRows; ++i) {
        for (int j = 0; j < kMapCols; ++j) {
            grid_[i][j] = kTileWall;
        }
    }
}

void GridGraph::init(const char grid[kMapRows][kMapCols]) {
    for (int i = 0; i < kMapRows; ++i) {
        for (int j = 0; j < kMapCols; ++j) {
            grid_[i][j] = grid[i][j];
        }
    }
}

void GridGraph::initFromStrings(const char grid[kMapRows][kMapCols + 1]) {
    for (int i = 0; i < kMapRows; ++i) {
        for (int j = 0; j < kMapCols; ++j) {
            grid_[i][j] = grid[i][j];
        }
    }
}

bool GridGraph::inBounds(int r, int c) const {
    return r >= 0 && r < kMapRows && c >= 0 && c < kMapCols;
}

bool GridGraph::isWalkable(int r, int c) const {
    return inBounds(r, c) && grid_[r][c] != kTileWall;
}

int GridGraph::bfsCore(Point start,
                       Point target,
                       int vis[kMapRows][kMapCols],
                       Point pre[kMapRows][kMapCols]) const {
    if (!isWalkable(start.r, start.c) || !isWalkable(target.r, target.c)) {
        return 0;
    }

    CircularQueue<Point, kMapRows * kMapCols + 1> q;
    q.init();
    q.push(start);
    vis[start.r][start.c] = 1;

    Point p;
    while (!q.empty()) {
        q.pop(p);
        if (p == target) {
            return 1;
        }

        for (int d = 0; d < 4; ++d) {
            const int nr = p.r + kDirDr[d];
            const int nc = p.c + kDirDc[d];
            if (isWalkable(nr, nc) && vis[nr][nc] == 0) {
                vis[nr][nc] = 1;
                pre[nr][nc] = p;
                q.push(Point(nr, nc));
            }
        }
    }
    return 0;
}

int GridGraph::backtrackPath(Point start,
                             Point target,
                             const Point pre[kMapRows][kMapCols],
                             Point* path) {
    Point tmp[kMapRows * kMapCols];
    int len = 0;
    Point cur = target;
    while (!(cur == start)) {
        tmp[len++] = cur;
        cur = pre[cur.r][cur.c];
        if (len >= kMapRows * kMapCols) {
            return 0;
        }
    }
    tmp[len++] = start;
    if (path != nullptr) {
        for (int i = 0; i < len; ++i) {
            path[i] = tmp[len - 1 - i];
        }
    }
    return len;
}

int GridGraph::bfsPath(Point start, Point target, Point* path, int* pathLen) const {
    if (!isWalkable(start.r, start.c) || !isWalkable(target.r, target.c)) {
        if (pathLen != nullptr) {
            *pathLen = 0;
        }
        return 0;
    }
    if (start == target) {
        if (path != nullptr) {
            path[0] = start;
        }
        if (pathLen != nullptr) {
            *pathLen = 1;
        }
        return 1;
    }

    int vis[kMapRows][kMapCols] = {{0}};
    Point pre[kMapRows][kMapCols];
    for (int i = 0; i < kMapRows; ++i) {
        for (int j = 0; j < kMapCols; ++j) {
            pre[i][j] = Point(-1, -1);
        }
    }

    const int found = bfsCore(start, target, vis, pre);
    if (!found) {
        if (pathLen != nullptr) {
            *pathLen = 0;
        }
        return 0;
    }

    const int len = backtrackPath(start, target, pre, path);
    if (pathLen != nullptr) {
        *pathLen = len;
    }
    return len;
}

int GridGraph::bfsTraverseOrder(Point start, Point* order, int maxOrder) const {
    if (!isWalkable(start.r, start.c) || maxOrder <= 0) {
        return 0;
    }
    int vis[kMapRows][kMapCols] = {{0}};
    CircularQueue<Point, kMapRows * kMapCols + 1> q;
    q.init();
    q.push(start);
    vis[start.r][start.c] = 1;

    int count = 0;
    Point p;
    while (!q.empty()) {
        q.pop(p);
        if (order != nullptr && count < maxOrder) {
            order[count] = p;
        }
        ++count;

        for (int d = 0; d < 4; ++d) {
            const int nr = p.r + kDirDr[d];
            const int nc = p.c + kDirDc[d];
            if (isWalkable(nr, nc) && vis[nr][nc] == 0) {
                vis[nr][nc] = 1;
                q.push(Point(nr, nc));
            }
        }
    }
    return count;
}

}  // namespace pacman
