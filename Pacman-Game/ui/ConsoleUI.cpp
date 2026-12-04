#include "ui/ConsoleUI.h"

#include <cstdio>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace pacman {

namespace {

#if defined(_WIN32)
HANDLE consoleHandle() {
    return GetStdHandle(STD_OUTPUT_HANDLE);
}

void setColor(WORD attrs) {
    SetConsoleTextAttribute(consoleHandle(), attrs);
}

constexpr WORD kColorDefault = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;
constexpr WORD kColorBlue = FOREGROUND_BLUE | FOREGROUND_INTENSITY;
constexpr WORD kColorWhite = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
constexpr WORD kColorYellow = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
constexpr WORD kColorCyan = FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
constexpr WORD kColorGreen = FOREGROUND_GREEN | FOREGROUND_INTENSITY;
constexpr WORD kColorRed = FOREGROUND_RED | FOREGROUND_INTENSITY;
#else
void setColor(int) {}
constexpr int kColorDefault = 0;
constexpr int kColorBlue = 0;
constexpr int kColorWhite = 0;
constexpr int kColorYellow = 0;
constexpr int kColorCyan = 0;
constexpr int kColorGreen = 0;
constexpr int kColorRed = 0;
#endif

void printSkillNodeRecursive(const SkillTreeNode* node, int depth, bool isRoot) {
    if (node == nullptr) {
        return;
    }
    for (int i = 0; i < depth; ++i) {
        setColor(kColorDefault);
        std::printf("| ");
    }
    if (depth > 0) {
        setColor(kColorBlue);
        std::printf("|-");
    }
    if (isRoot) {
        setColor(kColorCyan);
    } else if (node->unlocked) {
        setColor(kColorGreen);
    } else {
        setColor(kColorWhite);
    }
    std::printf("%s", node->name);
    if (!isRoot && node->left == nullptr && node->right == nullptr && node->unlocked) {
        std::printf(" [UNLOCKED]");
    }
    std::printf("\n");

    if (node->left != nullptr) {
        printSkillNodeRecursive(node->left, depth + 1, false);
    }
    if (node->right != nullptr) {
        printSkillNodeRecursive(node->right, depth + 1, false);
    }
}

}  // namespace

void ConsoleUI::setupConsole() {
#if defined(_WIN32)
    CONSOLE_FONT_INFOEX fontInfo;
    fontInfo.cbSize = sizeof(fontInfo);
    if (GetCurrentConsoleFontEx(consoleHandle(), FALSE, &fontInfo)) {
        wcscpy_s(fontInfo.FaceName, L"Consolas");
        fontInfo.dwFontSize.Y = 16;
        SetCurrentConsoleFontEx(consoleHandle(), FALSE, &fontInfo);
    }
#endif
}

void ConsoleUI::hideCursor(bool hide) {
#if defined(_WIN32)
    CONSOLE_CURSOR_INFO info;
    if (GetConsoleCursorInfo(consoleHandle(), &info)) {
        info.bVisible = hide ? FALSE : TRUE;
        SetConsoleCursorInfo(consoleHandle(), &info);
    }
#else
    (void)hide;
#endif
}

void ConsoleUI::clearScreen() {
#if defined(_WIN32)
    COORD topLeft = {0, 0};
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    DWORD written = 0;
    if (GetConsoleScreenBufferInfo(consoleHandle(), &csbi)) {
        const DWORD cells = static_cast<DWORD>(csbi.dwSize.X) * static_cast<DWORD>(csbi.dwSize.Y);
        FillConsoleOutputCharacterA(consoleHandle(), ' ', cells, topLeft, &written);
        FillConsoleOutputAttribute(consoleHandle(), kColorDefault, cells, topLeft, &written);
        SetConsoleCursorPosition(consoleHandle(), topLeft);
    }
#endif
}

void ConsoleUI::resetCursorTopLeft() {
#if defined(_WIN32)
    COORD topLeft = {0, 0};
    SetConsoleCursorPosition(consoleHandle(), topLeft);
#endif
}

void ConsoleUI::restoreDefaultColor() {
    setColor(kColorDefault);
}

void ConsoleUI::drawGameFrame(const PacmanGame& game, const char* playerName) {
    resetCursorTopLeft();

#if defined(_WIN32)
    const WORD ghostColors[kGhostCount] = {
        kColorRed,
        kColorBlue,
        kColorYellow,
        kColorWhite
    };
#else
    const int ghostColors[kGhostCount] = {0, 0, 0, 0};
#endif

    const Point pac = game.pacmanPos();
    for (int r = 0; r < kMapRows; ++r) {
        for (int c = 0; c < kMapCols; ++c) {
            int ghostIdx = -1;
            for (int g = 0; g < kGhostCount; ++g) {
                const Point gp = game.ghostPos(g);
                if (gp.r == r && gp.c == c) {
                    ghostIdx = g;
                    break;
                }
            }

            if (ghostIdx >= 0) {
                setColor(ghostColors[ghostIdx]);
                std::printf("G");
            } else if (pac.r == r && pac.c == c) {
                setColor(game.unbeatableRemaining() > 0.0f ? kColorCyan : kColorYellow);
                std::printf("C");
            } else {
                const char tile = game.tileAt(r, c);
                if (tile == kTileWall) {
                    setColor(kColorBlue);
                    const bool up = (r > 0 && game.tileAt(r - 1, c) == kTileWall);
                    const bool down = (r + 1 < kMapRows && game.tileAt(r + 1, c) == kTileWall);
                    const bool left = (c > 0 && game.tileAt(r, c - 1) == kTileWall);
                    const bool right = (c + 1 < kMapCols && game.tileAt(r, c + 1) == kTileWall);
                    if (up || down) {
                        std::printf("|");
                    } else if (left || right) {
                        std::printf("-");
                    } else {
                        std::printf("+");
                    }
                } else if (tile == kTileDot) {
                    setColor(kColorWhite);
                    std::printf(".");
                } else {
                    std::printf(" ");
                }
            }
        }
        std::printf("\n");
    }

    setColor(kColorDefault);
    std::printf("\nDots left: %-4d\n", game.dotsLeft());
    std::printf("Name: %-10s  Score: %-4d  Lives: %-2d\n",
                playerName != nullptr ? playerName : "You",
                game.state().score,
                game.lives());
    std::printf("Skills: %s%s%s%s                    \n",
                game.isAccelerateUnlocked() ? "[Accelerate] " : "",
                game.isMoreLifeUnlocked() ? "[+1 Life] " : "",
                game.crossWallCharges() > 0 ? "[CrossWall] " : "",
                game.unbeatableRemaining() > 0.0f ? "[Unbeatable] " : "");
    std::printf("Controls: WASD / Arrow Keys, Q to Quit          \n");
}

void ConsoleUI::drawLeaderboard(const Leaderboard& lb) {
    setColor(kColorBlue);
    std::printf("\n+======== Leaderboard ========+\n");
    for (std::size_t i = 0; i < lb.size(); ++i) {
        setColor(kColorBlue);
        std::printf("| ");
        setColor(i == 0 ? kColorYellow : kColorDefault);
        std::printf("%-16s | %6d", lb.at(i).name, lb.at(i).score);
        setColor(kColorBlue);
        std::printf(" |\n");
    }
    std::printf("+=============================+\n");
    setColor(kColorDefault);
}

void ConsoleUI::drawSkillTree(const SkillTreeNode* root) {
    setColor(kColorBlue);
    std::printf("\n+====== Skill Tree ======+\n");
    if (root != nullptr) {
        printSkillNodeRecursive(root, 0, true);
    }
    setColor(kColorBlue);
    std::printf("+========================+\n");

    setColor(kColorWhite);
    std::printf("Total Skills: ");
    setColor(kColorGreen);
    std::printf("%d\n", SkillTree::count(root));

    setColor(kColorWhite);
    std::printf("Skills Level(Tree Depth): ");
    setColor(kColorGreen);
    std::printf("%d\n", SkillTree::depth(root));

    setColor(kColorWhite);
    std::printf("Real Powerful Skills(Leaf count): ");
    setColor(kColorGreen);
    std::printf("%d\n", SkillTree::leafCount(root));

    setColor(kColorDefault);
}

}  // namespace pacman
