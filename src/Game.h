#pragma once
#include <SFML/Graphics.hpp>
#include <deque>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include "Board.h"
#include "Piece.h"
#include "SoundPlayer.h"

// Состояния конечного автомата игры.
enum class GameState
{
    Ready,     // главное меню
    Playing,   // идёт игра
    Paused,    // пауза
    EnterName, // игра окончена, результат попал в таблицу — ввод имени
    GameOver,  // игра окончена, показана таблица лидеров
    Leaders    // просмотр таблицы лидеров из меню
};

// Одна строка таблицы рекордов.
struct ScoreEntry
{
    sf::String name;
    int score = 0;
    int lines = 0;
    int level = 1;
};

// Основной класс приложения: игровой цикл, ввод, обновление, отрисовка.
class Game
{
public:
    Game();
    void run();

    // Служебный режим: сохраняет снимки всех экранов в PNG (используется
    // при подготовке иллюстраций и при тестировании интерфейса).
    void createScreenshots(const std::string& directory);

private:
    // Геометрия окна: поле 10x20 клеток по 30 пикселей.
    static constexpr int WindowWidth = 480;
    static constexpr int WindowHeight = 640;
    static constexpr int CellSize = 30;
    static constexpr int BoardOffsetX = 20;
    static constexpr int BoardOffsetY = 20;
    static constexpr int MaxLevel = 15;
    static constexpr int MaxScores = 7;
    static constexpr int MaxNameLength = 14;
    static constexpr int NextPreviewCount = 2;
    static constexpr int VentEveryLines = 8;
    static constexpr int MaxGroundResets = 15;
    static constexpr float LockDelay = 0.45f;
    static constexpr float RhythmWindow = 5.f;

    void handleEvents();
    void handleKey(sf::Keyboard::Key key);
    void handleText(sf::Uint32 unicode);
    void toggleFullscreen();
    void applyWindowView();
    void update(float dt);
    void render();
    void drawScene();
    void draw(const sf::Drawable& object);

    void startNewGame();
    void spawnPiece();
    void lockActivePiece();
    bool moveActive(int dx, int dy);
    void rotateActive(bool clockwise);
    void hardDrop();
    float dropInterval() const;
    void updateLockDelay(float dt);
    void refreshGroundState();
    void applyLineClear(int removed);
    void triggerVentilation();
    void applySecondChance();
    void finishGame();
    void setStatus(const std::wstring& text);

    // Генератор «мешок из 7» и очередь следующих фигур.
    PieceType nextFromBag();
    void resetQueue();
    void swapNextPieces();
    void exchangeWithBank();

    // Таблица лидеров.
    void loadScores();
    void saveScores();
    bool scoreQualifies() const;
    void submitScore();

    // Отрисовка.
    void drawBoard();
    void drawGhost();
    void drawPiece(const Piece& piece, float originX, float originY);
    void drawPreviewPiece(const Piece& piece, float originX, float originY,
                          float cellSize);
    void drawCell(float px, float py, PieceType type);
    void drawGhostCell(float px, float py, PieceType type);
    void drawSidePanel();
    void drawNextPieces();
    void drawBank();
    void drawStatus();
    void drawText(const std::wstring& str, float x, float y,
                  unsigned size, sf::Color color = sf::Color::White);
    void drawCenteredText(const std::wstring& str, float y,
                          unsigned size, sf::Color color = sf::Color::White);
    float textWidth(const std::wstring& str, unsigned size) const;
    void drawOverlay();
    void drawNameInput();
    void drawLeaderboard(float topY);
    Piece ghostPiece() const;

    sf::RenderWindow window_;
    // Обычно отрисовка идёт в окно; в режиме снимков — в RenderTexture.
    sf::RenderTarget* target_;
    bool fullscreen_ = false;
    sf::Font font_;
    Board board_;
    Piece active_;
    std::mt19937 rng_;
    std::vector<PieceType> bag_;
    std::deque<PieceType> nextQueue_;
    std::optional<PieceType> bankType_;
    bool bankUsed_;
    GameState state_;
    int score_;
    int level_;
    int lines_;
    int highScore_;
    int combo_;
    float dropTimer_;

    // Задержка фиксации: после касания поверхности игрок ещё может
    // сдвинуть или повернуть фигуру в течение LockDelay.
    bool grounded_;
    float groundTimer_;
    int groundResets_;

    // Ритм: три очистки линий за RhythmWindow секунд повышают уровень.
    std::deque<float> clearTimes_;
    float gameTime_;
    int nextVentAt_;
    bool secondChanceUsed_;

    // Автоповтор клавиш «влево/вправо» и «вниз».
    int hDir_;
    float hTimer_;
    float downTimer_;

    // Таблица лидеров и ввод имени.
    std::vector<ScoreEntry> scores_;
    sf::String nameInput_;
    int lastRank_;
    float blinkTimer_;

    // Короткое сообщение о событии (комбо, проветривание, второй шанс).
    std::wstring statusText_;
    float statusTimer_;

    SoundPlayer sound_;
};
