#pragma once

#include "ds/SkillTree.h"
#include "game/Leaderboard.h"
#include "game/PacmanGame.h"

namespace pacman {

class ConsoleUI {
public:
    static void setupConsole();
    static void hideCursor(bool hide);
    static void clearScreen();
    static void resetCursorTopLeft();
    static void restoreDefaultColor();

    static void drawGameFrame(const PacmanGame& game, const char* playerName);
    static void drawLeaderboard(const Leaderboard& lb);
    static void drawSkillTree(const SkillTreeNode* root);
};

}  // namespace pacman
