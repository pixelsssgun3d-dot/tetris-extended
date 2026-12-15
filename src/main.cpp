#include "Game.h"
#include <string>

// Обычный запуск: tetris
// Служебный режим получения снимков: tetris --shots C:/path/to/images
int main(int argc, char* argv[])
{
    if (argc >= 3 && std::string(argv[1]) == "--shots")
    {
        Game game;
        game.createScreenshots(argv[2]);
        return 0;
    }

    Game game;
    game.run();
    return 0;
}
