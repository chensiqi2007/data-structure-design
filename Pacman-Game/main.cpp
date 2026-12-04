#include "game/Leaderboard.h"
#include "game/PacmanGame.h"
#include "ui/ConsoleUI.h"

#include <cstdio>
#include <cstring>

#if defined(_WIN32)
#include <conio.h>
#include <windows.h>
#endif

namespace {

nse::Direction pollInput(bool& quitRequested) {
#if defined(_WIN32)
    nse::Direction dir = nse::Direction::None;
    while (_kbhit()) {
        int ch = _getch();
        if (ch == 0 || ch == 224) {
            int ext = _getch();
            if (ext == 72) dir = nse::Direction::Up;
            else if (ext == 80) dir = nse::Direction::Down;
            else if (ext == 75) dir = nse::Direction::Left;
            else if (ext == 77) dir = nse::Direction::Right;
        } else {
            if (ch == 'w' || ch == 'W') dir = nse::Direction::Up;
            else if (ch == 's' || ch == 'S') dir = nse::Direction::Down;
            else if (ch == 'a' || ch == 'A') dir = nse::Direction::Left;
            else if (ch == 'd' || ch == 'D') dir = nse::Direction::Right;
            else if (ch == 'q' || ch == 'Q' || ch == 27) quitRequested = true;
        }
    }
    return dir;
#else
    (void)quitRequested;
    return nse::Direction::None;
#endif
}

}  // namespace

int main() {
    pacman::ConsoleUI::setupConsole();

    char playerName[pacman::kNameLen] = "You";
    std::printf("Enter player name (default: You): ");
    char inputBuf[64] = {0};
    if (std::fgets(inputBuf, sizeof(inputBuf), stdin) != nullptr) {
        std::size_t len = std::strlen(inputBuf);
        while (len > 0 && (inputBuf[len - 1] == '\n' || inputBuf[len - 1] == '\r' || inputBuf[len - 1] == ' ')) {
            inputBuf[--len] = '\0';
        }
        if (len > 0) {
            std::strncpy(playerName, inputBuf, pacman::kNameLen - 1);
            playerName[pacman::kNameLen - 1] = '\0';
        }
    }

    pacman::PacmanGame game;
    nse::GameConfig cfg;
    cfg.gridWidth = pacman::kMapCols;
    cfg.gridHeight = pacman::kMapRows;
    cfg.stepSeconds = 0.12f;
    game.configure(cfg);
    game.reset(20261204);

    pacman::ConsoleUI::clearScreen();
    pacman::ConsoleUI::hideCursor(true);

    bool quitRequested = false;
    while (game.state().alive && !quitRequested) {
        const nse::Direction dir = pollInput(quitRequested);
        if (dir != nse::Direction::None) {
            nse::InputEvent ev;
            ev.type = nse::InputType::Direction;
            ev.direction = dir;
            game.input(ev);
        }

        game.tick(0.06f);
        pacman::ConsoleUI::drawGameFrame(game, playerName);

#if defined(_WIN32)
        Sleep(60);
#endif
    }

    pacman::ConsoleUI::hideCursor(false);
    std::printf("\n%s!\n", game.won() ? "You Win" : "Game Over");

    const char* lbPath = "leaderboard.txt";
    pacman::Leaderboard lb;
    lb.loadFromFile(lbPath);
    lb.addScore(playerName, game.state().score);
    lb.saveToFile(lbPath);

    pacman::ConsoleUI::drawLeaderboard(lb);
    pacman::ConsoleUI::drawSkillTree(game.skillTree());
    pacman::ConsoleUI::restoreDefaultColor();
    return 0;
}
