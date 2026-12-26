#include "Game.h"
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <filesystem>
#include <fstream>

namespace
{
// Цвета фигур в порядке перечисления PieceType.
const sf::Color kPieceColors[7] = {
    sf::Color(0, 220, 220),   // I
    sf::Color(60, 80, 230),   // J
    sf::Color(240, 150, 30),  // L
    sf::Color(240, 220, 40),  // O
    sf::Color(60, 200, 70),   // S
    sf::Color(170, 70, 210),  // T
    sf::Color(230, 50, 50)    // Z
};

// Базовые очки за одновременное удаление 1, 2, 3 или 4 линий.
// Итоговое значение умножается на номер текущего комбо.
const int kLineScore[5] = { 0, 100, 400, 1600, 4000 };

const float kRepeatDelay = 0.16f;    // пауза перед автоповтором движения
const float kRepeatRate = 0.045f;    // шаг автоповтора движения
const float kSoftDropRate = 0.045f;  // шаг ускоренного падения
}

Game::Game()
    : window_(sf::VideoMode(WindowWidth, WindowHeight), L"Тетрис",
              sf::Style::Titlebar | sf::Style::Close),
      target_(&window_),
      active_(PieceType::I),
      rng_(std::random_device{}()),
      bankUsed_(false),
      state_(GameState::Ready),
      score_(0), level_(1), lines_(0), highScore_(0), combo_(0), dropTimer_(0.f),
      grounded_(false), groundTimer_(0.f), groundResets_(0),
      gameTime_(0.f), nextVentAt_(VentEveryLines), secondChanceUsed_(false),
      hDir_(0), hTimer_(0.f), downTimer_(0.f),
      lastRank_(-1), blinkTimer_(0.f), statusTimer_(0.f)
{
    window_.setFramerateLimit(60);

    // Шрифт нужен для подписей интерфейса. Пробуем несколько стандартных путей.
    const char* fontPaths[] = {
        "C:/Windows/Fonts/arial.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "arial.ttf"
    };
    for (const char* path : fontPaths)
    {
        if (font_.loadFromFile(path))
            break;
    }

    loadScores();
    resetQueue();
}

PieceType Game::nextFromBag()
{
    if (bag_.empty())
    {
        bag_ = { PieceType::I, PieceType::J, PieceType::L, PieceType::O,
                 PieceType::S, PieceType::T, PieceType::Z };
        std::shuffle(bag_.begin(), bag_.end(), rng_);
    }
    const PieceType type = bag_.back();
    bag_.pop_back();
    return type;
}

void Game::resetQueue()
{
    bag_.clear();
    nextQueue_.clear();
    for (int i = 0; i < NextPreviewCount; ++i)
        nextQueue_.push_back(nextFromBag());
}

void Game::run()
{
    sf::Clock clock;
    while (window_.isOpen())
    {
        handleEvents();
        // Ограничиваем dt, чтобы после «зависания» окна фигура не падала рывком.
        update(std::min(clock.restart().asSeconds(), 0.1f));
        render();
    }
}

// --------------------------------------------------------------- события

void Game::handleEvents()
{
    sf::Event event;
    while (window_.pollEvent(event))
    {
        if (event.type == sf::Event::Closed)
            window_.close();
        else if (event.type == sf::Event::KeyPressed)
            handleKey(event.key.code);
        else if (event.type == sf::Event::TextEntered)
            handleText(event.text.unicode);
    }
}

void Game::handleKey(sf::Keyboard::Key key)
{
    // Переключение полноэкранного режима доступно в любом состоянии игры.
    if (key == sf::Keyboard::F11)
    {
        toggleFullscreen();
        return;
    }

    if (state_ == GameState::EnterName)
    {
        if (key == sf::Keyboard::Enter)
            submitScore();
        else if (key == sf::Keyboard::Escape)
            state_ = GameState::GameOver;
        return;
    }

    if (state_ == GameState::Ready)
    {
        if (key == sf::Keyboard::Enter)
            startNewGame();
        else if (key == sf::Keyboard::T)
            state_ = GameState::Leaders;
        return;
    }

    if (state_ == GameState::Leaders)
    {
        if (key == sf::Keyboard::Enter || key == sf::Keyboard::Escape ||
            key == sf::Keyboard::T)
            state_ = GameState::Ready;
        return;
    }

    if (state_ == GameState::GameOver)
    {
        if (key == sf::Keyboard::Enter)
            startNewGame();
        else if (key == sf::Keyboard::T)
            state_ = GameState::Leaders;
        else if (key == sf::Keyboard::Escape)
            window_.close();
        return;
    }

    if (state_ == GameState::Paused)
    {
        if (key == sf::Keyboard::P || key == sf::Keyboard::Escape ||
            key == sf::Keyboard::Enter)
        {
            state_ = GameState::Playing;
            hDir_ = 0;
            downTimer_ = 0.f;
        }
        else if (key == sf::Keyboard::R)
        {
            startNewGame();
        }
        return;
    }

    // Ниже — обработка клавиш в состоянии Playing.
    if (key == sf::Keyboard::P || key == sf::Keyboard::Escape)
    {
        state_ = GameState::Paused;
        hDir_ = 0;
        downTimer_ = 0.f;
        return;
    }
    if (key == sf::Keyboard::R)
    {
        startNewGame();
        return;
    }

    switch (key)
    {
    case sf::Keyboard::Left:
        moveActive(-1, 0);
        hDir_ = -1;
        hTimer_ = 0.f;
        break;
    case sf::Keyboard::Right:
        moveActive(1, 0);
        hDir_ = 1;
        hTimer_ = 0.f;
        break;
    case sf::Keyboard::Down:
        if (moveActive(0, 1))
            dropTimer_ = 0.f;
        downTimer_ = 0.f;
        break;
    case sf::Keyboard::Up:
    case sf::Keyboard::X:
        rotateActive(true);
        break;
    case sf::Keyboard::Z:
        rotateActive(false);
        break;
    case sf::Keyboard::Space:
        hardDrop();
        break;
    case sf::Keyboard::E:
        // Перестановка двух ближайших фигур в очереди.
        swapNextPieces();
        break;
    case sf::Keyboard::C:
        // Однократный за партию обмен с резервным слотом («банком»).
        exchangeWithBank();
        break;
    default:
        break;
    }
}

void Game::handleText(sf::Uint32 unicode)
{
    if (state_ != GameState::EnterName)
        return;

    if (unicode == 8) // Backspace
    {
        if (nameInput_.getSize() > 0)
            nameInput_.erase(nameInput_.getSize() - 1);
        return;
    }
    if (unicode < 32 || unicode == 127)
        return;
    if (static_cast<int>(nameInput_.getSize()) >= MaxNameLength)
        return;

    nameInput_ += unicode;
}

void Game::toggleFullscreen()
{
    fullscreen_ = !fullscreen_;
    if (fullscreen_)
    {
        const sf::VideoMode desktop = sf::VideoMode::getDesktopMode();
        window_.create(desktop, L"Тетрис", sf::Style::Fullscreen);
    }
    else
    {
        window_.create(sf::VideoMode(WindowWidth, WindowHeight), L"Тетрис",
                       sf::Style::Titlebar | sf::Style::Close);
    }
    window_.setFramerateLimit(60);
}

void Game::applyWindowView()
{
    // Логическое разрешение остаётся 480x640; в полноэкранном режиме
    // изображение масштабируется с сохранением пропорций (letterbox).
    sf::View view(sf::FloatRect(0.f, 0.f,
                                static_cast<float>(WindowWidth),
                                static_cast<float>(WindowHeight)));
    const sf::Vector2u screen = window_.getSize();
    if (screen.x == 0 || screen.y == 0)
        return;

    const float virtualRatio = static_cast<float>(WindowWidth) /
                               static_cast<float>(WindowHeight);
    const float screenRatio = static_cast<float>(screen.x) /
                              static_cast<float>(screen.y);
    float viewportWidth = 1.f;
    float viewportHeight = 1.f;
    if (screenRatio > virtualRatio)
        viewportWidth = virtualRatio / screenRatio;
    else
        viewportHeight = screenRatio / virtualRatio;

    view.setViewport(sf::FloatRect((1.f - viewportWidth) / 2.f,
                                   (1.f - viewportHeight) / 2.f,
                                   viewportWidth, viewportHeight));
    window_.setView(view);
}

// ----------------------------------------------------------- игровой цикл

void Game::update(float dt)
{
    blinkTimer_ += dt;
    if (statusTimer_ > 0.f)
    {
        statusTimer_ -= dt;
        if (statusTimer_ <= 0.f)
            statusText_.clear();
    }
    if (state_ != GameState::Playing)
        return;

    gameTime_ += dt;

    // Горизонтальный автоповтор: сразу по нажатию, затем серия с ускорением.
    const bool left = sf::Keyboard::isKeyPressed(sf::Keyboard::Left);
    const bool right = sf::Keyboard::isKeyPressed(sf::Keyboard::Right);
    const int dir = (left == right) ? 0 : (left ? -1 : 1);
    if (dir != 0)
    {
        if (dir != hDir_)
        {
            hDir_ = dir;
            hTimer_ = 0.f;
            moveActive(dir, 0);
        }
        else
        {
            hTimer_ += dt;
            if (hTimer_ >= kRepeatDelay)
            {
                moveActive(dir, 0);
                hTimer_ -= kRepeatRate;
            }
        }
    }
    else
    {
        hDir_ = 0;
        hTimer_ = 0.f;
    }

    // Мягкое падение при удержании стрелки вниз.
    if (sf::Keyboard::isKeyPressed(sf::Keyboard::Down))
    {
        downTimer_ += dt;
        if (downTimer_ >= kSoftDropRate)
        {
            downTimer_ = 0.f;
            if (moveActive(0, 1))
                dropTimer_ = 0.f;
        }
    }
    else
    {
        downTimer_ = 0.f;
    }

    // Гравитация: накапливаем время и опускаем фигуру на клетку.
    dropTimer_ += dt;
    while (state_ == GameState::Playing && dropTimer_ >= dropInterval())
    {
        dropTimer_ -= dropInterval();
        if (!moveActive(0, 1))
        {
            // Фигура «легла»: запускаем задержку фиксации один раз.
            if (!grounded_)
            {
                grounded_ = true;
                groundTimer_ = 0.f;
                groundResets_ = 0;
            }
        }
    }

    // Задержка фиксации: у игрока есть LockDelay секунд на исправление положения.
    updateLockDelay(dt);
}

void Game::startNewGame()
{
    board_.clear();
    score_ = 0;
    level_ = 1;
    lines_ = 0;
    combo_ = 0;
    dropTimer_ = 0.f;
    grounded_ = false;
    groundTimer_ = 0.f;
    groundResets_ = 0;
    gameTime_ = 0.f;
    nextVentAt_ = VentEveryLines;
    secondChanceUsed_ = false;
    bankType_.reset();
    bankUsed_ = false;
    clearTimes_.clear();
    hDir_ = 0;
    hTimer_ = 0.f;
    downTimer_ = 0.f;
    lastRank_ = -1;
    statusText_.clear();
    statusTimer_ = 0.f;
    resetQueue();
    state_ = GameState::Playing;
    spawnPiece();
}

void Game::spawnPiece()
{
    active_ = Piece(nextQueue_.front());
    nextQueue_.pop_front();
    nextQueue_.push_back(nextFromBag());
    active_.setPosition((Board::Width - active_.boxSize()) / 2, 0);

    grounded_ = false;
    groundTimer_ = 0.f;
    groundResets_ = 0;
    dropTimer_ = 0.f;

    // Если новая фигура не помещается на поле, даём второй шанс.
    if (!board_.fits(active_))
        applySecondChance();
}

bool Game::moveActive(int dx, int dy)
{
    Piece moved = active_;
    moved.move(dx, dy);
    if (!board_.fits(moved))
        return false;
    active_ = moved;
    refreshGroundState();
    return true;
}

void Game::rotateActive(bool clockwise)
{
    if (active_.type() == PieceType::O)
        return;

    Piece rotated = active_;
    if (clockwise)
        rotated.rotateClockwise();
    else
        rotated.rotateCounterClockwise();

    // «Кики»: если после поворота фигура пересекает стену или блок,
    // пробуем сдвинуть её. Сначала по горизонтали, затем по вертикали.
    const Cell kicks[] = {
        {  0,  0 }, { -1,  0 }, {  1,  0 }, { -2,  0 }, {  2,  0 },
        {  0, -1 }, { -1, -1 }, {  1, -1 },
        {  0,  1 }
    };
    for (const Cell& kick : kicks)
    {
        Piece candidate = rotated;
        candidate.move(kick.x, kick.y);
        if (board_.fits(candidate))
        {
            active_ = candidate;
            refreshGroundState();
            return;
        }
    }
}

void Game::hardDrop()
{
    while (moveActive(0, 1))
        score_ += 2; // 2 очка за каждую клетку мгновенного сброса
    lockActivePiece();
}

void Game::lockActivePiece()
{
    board_.lock(active_);
    const int removed = board_.clearFullLines();
    if (removed > 0)
        applyLineClear(removed);
    else
        combo_ = 0; // серия очисток прервана

    grounded_ = false;
    groundTimer_ = 0.f;
    groundResets_ = 0;
    dropTimer_ = 0.f;
    spawnPiece();
}

void Game::refreshGroundState()
{
    Piece below = active_;
    below.move(0, 1);
    if (board_.fits(below))
    {
        // Под фигурой есть свободное место — падение продолжается.
        grounded_ = false;
        groundTimer_ = 0.f;
        groundResets_ = 0;
        return;
    }

    // Фигура на поверхности: запускаем или продлеваем задержку фиксации.
    if (!grounded_)
    {
        grounded_ = true;
        groundTimer_ = 0.f;
        groundResets_ = 0;
    }
    else if (groundResets_ < MaxGroundResets)
    {
        ++groundResets_;
        groundTimer_ = 0.f;
    }
}

void Game::updateLockDelay(float dt)
{
    if (!grounded_ || state_ != GameState::Playing)
        return;

    groundTimer_ += dt;
    if (groundTimer_ >= LockDelay)
        lockActivePiece();
}

void Game::applyLineClear(int removed)
{
    ++combo_;

    const int index = std::min(removed, 4);
    score_ += kLineScore[index] * combo_;
    lines_ += removed;

    // Уровень растёт от количества линий и от ритма игры.
    const int lineLevel = std::min(MaxLevel, lines_ / 10 + 1);
    if (lineLevel > level_)
        level_ = lineLevel;

    clearTimes_.push_back(gameTime_);
    while (!clearTimes_.empty() &&
           gameTime_ - clearTimes_.front() > RhythmWindow)
    {
        clearTimes_.pop_front();
    }

    if (static_cast<int>(clearTimes_.size()) >= 3)
    {
        clearTimes_.clear();
        if (level_ < MaxLevel)
        {
            ++level_;
            setStatus(L"Ритм! Уровень " + std::to_wstring(level_));
        }
    }
    else if (combo_ > 1)
    {
        setStatus(L"Комбо ×" + std::to_wstring(combo_));
    }
    else
    {
        setStatus(L"Очищено линий: " + std::to_wstring(removed));
    }

    sound_.playLineClear();

    // «Проветривание» каждые VentEveryLines очищенных линий.
    while (lines_ >= nextVentAt_)
    {
        triggerVentilation();
        nextVentAt_ += VentEveryLines;
    }
}

void Game::triggerVentilation()
{
    std::vector<int> columns;
    for (int x = 0; x < Board::Width; ++x)
    {
        bool occupied = false;
        for (int y = 0; y < Board::Height; ++y)
        {
            if (board_.cellAt(x, y) != 0)
            {
                occupied = true;
                break;
            }
        }
        if (occupied)
            columns.push_back(x);
    }
    if (columns.empty())
        return;

    std::uniform_int_distribution<int> dist(
        0, static_cast<int>(columns.size()) - 1);
    const int column = columns[static_cast<std::size_t>(dist(rng_))];
    if (board_.ventilateColumn(column))
    {
        sound_.playVentilation();
        setStatus(L"Проветривание столбца " + std::to_wstring(column + 1));
    }
}

void Game::applySecondChance()
{
    if (secondChanceUsed_)
    {
        finishGame();
        return;
    }

    secondChanceUsed_ = true;
    // Наказание за переполнение: два нижних ряда убираются, счёт делится.
    board_.dropBottomRows(2);
    score_ /= 2;
    level_ = 1;
    combo_ = 0;
    setStatus(L"Второй шанс: два ряда убраны, счёт уменьшен");

    if (!board_.fits(active_))
        finishGame();
}

void Game::finishGame()
{
    highScore_ = std::max(highScore_, score_);
    if (scoreQualifies())
    {
        nameInput_ = sf::String(L"Игрок");
        state_ = GameState::EnterName;
    }
    else
    {
        state_ = GameState::GameOver;
    }
}

void Game::setStatus(const std::wstring& text)
{
    statusText_ = text;
    statusTimer_ = 2.5f;
}

void Game::swapNextPieces()
{
    if (nextQueue_.size() < 2)
        return;
    std::swap(nextQueue_[0], nextQueue_[1]);
    setStatus(L"Следующие фигуры переставлены");
}

void Game::exchangeWithBank()
{
    if (bankUsed_)
    {
        setStatus(L"Банк уже использован в этой партии");
        return;
    }
    if (nextQueue_.empty())
        return;

    bankUsed_ = true;
    if (!bankType_)
    {
        bankType_ = nextQueue_.front();
        nextQueue_.pop_front();
        nextQueue_.push_back(nextFromBag());
        setStatus(L"Фигура отложена в банк");
    }
    else
    {
        std::swap(*bankType_, nextQueue_.front());
        setStatus(L"Обмен с банком выполнен");
    }
}

float Game::dropInterval() const
{
    // Базовая скорость зависит от уровня: чем выше уровень, тем быстрее падение.
    const float base = std::max(0.1f, 0.8f - 0.05f * static_cast<float>(level_ - 1));
    return std::max(0.05f, base);
}

// ---------------------------------------------------------- таблица лидеров

void Game::loadScores()
{
    scores_.clear();
    std::ifstream in("scores.txt", std::ios::binary);
    std::string line;
    while (std::getline(in, line))
    {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;

        const std::size_t p1 = line.find('\t');
        const std::size_t p2 = (p1 == std::string::npos)
                                   ? std::string::npos
                                   : line.find('\t', p1 + 1);
        const std::size_t p3 = (p2 == std::string::npos)
                                   ? std::string::npos
                                   : line.find('\t', p2 + 1);
        if (p1 == std::string::npos || p2 == std::string::npos ||
            p3 == std::string::npos)
            continue;

        try
        {
            ScoreEntry entry;
            entry.name = sf::String::fromUtf8(
                line.data(), line.data() + static_cast<std::ptrdiff_t>(p1));
            entry.score = std::stoi(line.substr(p1 + 1, p2 - p1 - 1));
            entry.lines = std::stoi(line.substr(p2 + 1, p3 - p2 - 1));
            entry.level = std::stoi(line.substr(p3 + 1));
            if (entry.score > 0)
                scores_.push_back(entry);
        }
        catch (...)
        {
            // Повреждённая строка файла просто пропускается.
        }
    }

    std::stable_sort(scores_.begin(), scores_.end(),
                     [](const ScoreEntry& a, const ScoreEntry& b) {
                         return a.score > b.score;
                     });
    if (static_cast<int>(scores_.size()) > MaxScores)
        scores_.resize(static_cast<std::size_t>(MaxScores));
    highScore_ = scores_.empty() ? 0 : scores_.front().score;
}

void Game::saveScores()
{
    std::ofstream out("scores.txt", std::ios::binary | std::ios::trunc);
    if (!out)
        return;
    for (const ScoreEntry& entry : scores_)
    {
        const std::basic_string<sf::Uint8> utf8 = entry.name.toUtf8();
        out.write(reinterpret_cast<const char*>(utf8.data()),
                  static_cast<std::streamsize>(utf8.size()));
        out << '\t' << entry.score << '\t' << entry.lines << '\t'
            << entry.level << '\n';
    }
}

bool Game::scoreQualifies() const
{
    if (score_ <= 0)
        return false;
    if (static_cast<int>(scores_.size()) < MaxScores)
        return true;
    return score_ > scores_.back().score;
}

void Game::submitScore()
{
    // Обрезаем пробелы по краям введённого имени.
    sf::String trimmed = nameInput_;
    while (!trimmed.isEmpty() && trimmed[trimmed.getSize() - 1] == ' ')
        trimmed.erase(trimmed.getSize() - 1);
    std::size_t first = 0;
    while (first < trimmed.getSize() && trimmed[first] == ' ')
        ++first;
    trimmed.erase(0, first);

    ScoreEntry entry;
    entry.name = trimmed.isEmpty() ? sf::String(L"Игрок") : trimmed;
    entry.score = score_;
    entry.lines = lines_;
    entry.level = level_;

    std::size_t rank = 0;
    while (rank < scores_.size() && scores_[rank].score >= entry.score)
        ++rank;
    scores_.insert(scores_.begin() + static_cast<std::ptrdiff_t>(rank), entry);
    if (static_cast<int>(scores_.size()) > MaxScores)
        scores_.pop_back();

    lastRank_ = (static_cast<int>(rank) < MaxScores) ? static_cast<int>(rank) : -1;
    highScore_ = std::max(highScore_, score_);
    saveScores();
    state_ = GameState::GameOver;
}

// --------------------------------------------------------------- отрисовка

void Game::render()
{
    applyWindowView();
    window_.clear(sf::Color(25, 25, 35));
    drawScene();
    window_.display();
}

void Game::drawScene()
{
    drawBoard();
    if (state_ != GameState::Ready)
    {
        drawGhost();
        drawPiece(active_, BoardOffsetX, BoardOffsetY);
    }
    drawSidePanel();
    drawStatus();
    drawOverlay();
}

void Game::draw(const sf::Drawable& object)
{
    target_->draw(object);
}

void Game::drawCell(float px, float py, PieceType type)
{
    sf::RectangleShape rect(sf::Vector2f(CellSize - 2.f, CellSize - 2.f));
    rect.setPosition(px + 1.f, py + 1.f);
    rect.setFillColor(kPieceColors[static_cast<int>(type)]);
    draw(rect);
}

void Game::drawGhostCell(float px, float py, PieceType type)
{
    sf::RectangleShape rect(sf::Vector2f(CellSize - 2.f, CellSize - 2.f));
    rect.setPosition(px + 1.f, py + 1.f);
    sf::Color color = kPieceColors[static_cast<int>(type)];
    color.a = 45;
    rect.setFillColor(color);
    rect.setOutlineThickness(1.f);
    color.a = 150;
    rect.setOutlineColor(color);
    draw(rect);
}

void Game::drawBoard()
{
    const float boardW = static_cast<float>(Board::Width * CellSize);
    const float boardH = static_cast<float>(Board::Height * CellSize);

    sf::RectangleShape frame(sf::Vector2f(boardW, boardH));
    frame.setPosition(static_cast<float>(BoardOffsetX),
                      static_cast<float>(BoardOffsetY));
    frame.setFillColor(sf::Color(10, 10, 15));
    frame.setOutlineThickness(2.f);
    frame.setOutlineColor(sf::Color(120, 120, 140));
    draw(frame);

    // Линии сетки.
    const sf::Color gridColor(52, 52, 74);
    sf::VertexArray grid(sf::Lines);
    for (int x = 1; x < Board::Width; ++x)
    {
        const float px = static_cast<float>(BoardOffsetX + x * CellSize);
        grid.append(sf::Vertex(sf::Vector2f(px, static_cast<float>(BoardOffsetY)),
                               gridColor));
        grid.append(sf::Vertex(sf::Vector2f(px, static_cast<float>(BoardOffsetY) + boardH),
                               gridColor));
    }
    for (int y = 1; y < Board::Height; ++y)
    {
        const float py = static_cast<float>(BoardOffsetY + y * CellSize);
        grid.append(sf::Vertex(sf::Vector2f(static_cast<float>(BoardOffsetX), py),
                               gridColor));
        grid.append(sf::Vertex(sf::Vector2f(static_cast<float>(BoardOffsetX) + boardW, py),
                               gridColor));
    }
    draw(grid);

    for (int y = 0; y < Board::Height; ++y)
    {
        for (int x = 0; x < Board::Width; ++x)
        {
            const int value = board_.cellAt(x, y);
            if (value != 0)
                drawCell(static_cast<float>(BoardOffsetX + x * CellSize),
                         static_cast<float>(BoardOffsetY + y * CellSize),
                         static_cast<PieceType>(value - 1));
        }
    }
}

Piece Game::ghostPiece() const
{
    Piece ghost = active_;
    while (true)
    {
        Piece next = ghost;
        next.move(0, 1);
        if (!board_.fits(next))
            break;
        ghost = next;
    }
    return ghost;
}

void Game::drawGhost()
{
    if (state_ != GameState::Playing)
        return;
    const Piece ghost = ghostPiece();
    for (const Cell& c : ghost.cells())
    {
        if (c.y >= 0)
            drawGhostCell(static_cast<float>(BoardOffsetX + c.x * CellSize),
                          static_cast<float>(BoardOffsetY + c.y * CellSize),
                          ghost.type());
    }
}

void Game::drawPiece(const Piece& piece, float originX, float originY)
{
    for (const Cell& c : piece.cells())
    {
        if (c.y >= 0)
            drawCell(originX + c.x * CellSize, originY + c.y * CellSize,
                     piece.type());
    }
}

void Game::drawPreviewPiece(const Piece& piece, float originX, float originY,
                            float cellSize)
{
    const std::array<Cell, 4> cells = piece.localCells();
    int minX = cells[0].x;
    int maxX = cells[0].x;
    int minY = cells[0].y;
    int maxY = cells[0].y;
    for (const Cell& c : cells)
    {
        minX = std::min(minX, c.x);
        maxX = std::max(maxX, c.x);
        minY = std::min(minY, c.y);
        maxY = std::max(maxY, c.y);
    }

    const float width = static_cast<float>(maxX - minX + 1) * cellSize;
    const float startX = originX + (140.f - width) / 2.f;
    const sf::Color color = kPieceColors[static_cast<int>(piece.type())];

    for (const Cell& c : cells)
    {
        sf::RectangleShape rect(sf::Vector2f(cellSize - 2.f, cellSize - 2.f));
        rect.setPosition(startX + static_cast<float>(c.x - minX) * cellSize + 1.f,
                         originY + static_cast<float>(c.y - minY) * cellSize + 1.f);
        rect.setFillColor(color);
        draw(rect);
    }
}

void Game::drawNextPieces()
{
    drawText(L"Следующие", 340.f, 10.f, 17, sf::Color(170, 170, 190));
    for (int i = 0; i < NextPreviewCount &&
                    i < static_cast<int>(nextQueue_.size()); ++i)
    {
        const Piece preview(nextQueue_[static_cast<std::size_t>(i)]);
        drawPreviewPiece(preview, 340.f, 32.f + static_cast<float>(i) * 80.f,
                         20.f);
    }
}

void Game::drawBank()
{
    drawText(L"Банк", 340.f, 198.f, 17, sf::Color(170, 170, 190));
    if (bankType_)
    {
        const Piece preview(*bankType_);
        drawPreviewPiece(preview, 340.f, 222.f, 20.f);
    }
    else
    {
        drawText(L"—", 392.f, 248.f, 22, sf::Color(110, 110, 130));
    }
}

void Game::drawSidePanel()
{
    drawNextPieces();
    drawBank();

    drawText(L"Счёт", 340.f, 314.f, 18);
    drawText(std::to_wstring(score_), 340.f, 336.f, 24, sf::Color::Yellow);

    drawText(L"Уровень", 340.f, 382.f, 15, sf::Color(170, 170, 190));
    drawText(std::to_wstring(level_), 340.f, 402.f, 21, sf::Color::Yellow);
    drawText(L"Линии", 412.f, 382.f, 15, sf::Color(170, 170, 190));
    drawText(std::to_wstring(lines_), 412.f, 402.f, 21, sf::Color::Yellow);

    drawText(L"Рекорд", 340.f, 442.f, 18);
    drawText(std::to_wstring(highScore_), 340.f, 464.f, 22, sf::Color(0, 220, 220));

    drawText(L"Комбо", 340.f, 498.f, 15, sf::Color(170, 170, 190));
    if (combo_ > 0)
        drawText(L"×" + std::to_wstring(combo_), 340.f, 518.f, 20,
                 combo_ > 1 ? sf::Color(255, 190, 80) : sf::Color(200, 200, 220));
    else
        drawText(L"—", 340.f, 518.f, 20, sf::Color(120, 120, 140));

    drawText(L"P — пауза", 340.f, 578.f, 14, sf::Color(150, 150, 170));
    drawText(L"R — заново", 340.f, 598.f, 14, sf::Color(150, 150, 170));
}

void Game::drawStatus()
{
    if (state_ != GameState::Playing || statusTimer_ <= 0.f || statusText_.empty())
        return;

    const float centerX =
        static_cast<float>(BoardOffsetX) + static_cast<float>(Board::Width * CellSize) / 2.f;

    sf::Text text(statusText_, font_, 17);
    text.setFillColor(sf::Color(255, 235, 130));
    const sf::FloatRect bounds = text.getLocalBounds();
    text.setPosition(centerX - bounds.width / 2.f - bounds.left, 26.f);

    sf::RectangleShape box(sf::Vector2f(bounds.width + 24.f, 30.f));
    box.setPosition(centerX - (bounds.width + 24.f) / 2.f, 20.f);
    box.setFillColor(sf::Color(12, 12, 20, 210));
    box.setOutlineThickness(1.f);
    box.setOutlineColor(sf::Color(130, 130, 160));
    draw(box);
    draw(text);
}

void Game::drawText(const std::wstring& str, float x, float y,
                    unsigned size, sf::Color color)
{
    sf::Text text(str, font_, size);
    text.setFillColor(color);
    text.setPosition(x, y);
    draw(text);
}

float Game::textWidth(const std::wstring& str, unsigned size) const
{
    sf::Text text(str, font_, size);
    return text.getLocalBounds().width;
}

void Game::drawCenteredText(const std::wstring& str, float y,
                            unsigned size, sf::Color color)
{
    sf::Text text(str, font_, size);
    text.setFillColor(color);
    const float centerX = static_cast<float>(WindowWidth) / 2.f;
    const sf::FloatRect b = text.getLocalBounds();
    text.setPosition(centerX - b.width / 2.f - b.left, y);
    draw(text);
}

void Game::drawNameInput()
{
    const float boxW = 300.f;
    const float boxH = 48.f;
    const float boxX = static_cast<float>(WindowWidth) / 2.f - boxW / 2.f;
    const float boxY = 282.f;

    sf::RectangleShape box(sf::Vector2f(boxW, boxH));
    box.setPosition(boxX, boxY);
    box.setFillColor(sf::Color(28, 28, 40));
    box.setOutlineThickness(2.f);
    box.setOutlineColor(sf::Color(0, 200, 200));
    draw(box);

    sf::Text text(nameInput_, font_, 24);
    text.setFillColor(sf::Color::White);
    text.setPosition(boxX + 14.f, boxY + 9.f);
    draw(text);

    // Мигающий курсор.
    if (std::fmod(blinkTimer_, 1.0f) < 0.5f)
    {
        const float caretX = text.getPosition().x + text.getLocalBounds().width + 2.f;
        sf::RectangleShape caret(sf::Vector2f(2.f, 28.f));
        caret.setPosition(caretX, boxY + 10.f);
        caret.setFillColor(sf::Color(0, 220, 220));
        draw(caret);
    }
}

void Game::drawLeaderboard(float topY)
{
    drawText(L"№", 78.f, topY, 18, sf::Color(150, 150, 170));
    drawText(L"Имя", 128.f, topY, 18, sf::Color(150, 150, 170));
    drawText(L"Счёт", 392.f, topY, 18, sf::Color(150, 150, 170));

    float y = topY + 32.f;
    if (scores_.empty())
    {
        drawText(L"Пока никто не играл", 128.f, y + 12.f, 20,
                 sf::Color(150, 150, 170));
        return;
    }

    for (std::size_t i = 0; i < scores_.size(); ++i)
    {
        const bool mine = (static_cast<int>(i) == lastRank_);
        const sf::Color color = mine ? sf::Color(240, 220, 40)
                                     : sf::Color(230, 230, 240);
        drawText(std::to_wstring(i + 1) + L".", 78.f, y, 22, color);
        drawText(scores_[i].name.toWideString(), 128.f, y, 22, color);
        const std::wstring value = std::to_wstring(scores_[i].score);
        drawText(value, 440.f - textWidth(value, 22), y, 22, color);
        y += 40.f;
    }
}

void Game::drawOverlay()
{
    if (state_ == GameState::Playing)
        return;

    sf::RectangleShape shade(sf::Vector2f(static_cast<float>(WindowWidth),
                                          static_cast<float>(WindowHeight)));
    shade.setFillColor(sf::Color(8, 8, 14, 220));
    draw(shade);

    const sf::Color hint(150, 150, 170);

    switch (state_)
    {
    case GameState::Ready:
        drawCenteredText(L"ТЕТРИС", 100.f, 46, sf::Color::Cyan);
        drawCenteredText(L"Enter — играть", 200.f, 26);
        drawCenteredText(L"T — таблица лидеров", 240.f, 20,
                         sf::Color(170, 170, 190));
        drawCenteredText(L"Стрелки — движение", 300.f, 18, hint);
        drawCenteredText(L"Up / X / Z — поворот", 324.f, 18, hint);
        drawCenteredText(L"Space — сброс,  P — пауза,  R — заново", 348.f, 18, hint);
        drawCenteredText(L"E — переставить следующую,  C — банк (один раз)", 372.f, 18, hint);
        drawCenteredText(L"Ритм: 3 очистки за 5 секунд — уровень +1", 398.f, 18, hint);
        drawCenteredText(L"Каждые 8 линий — проветривание стакана", 422.f, 18, hint);
        drawCenteredText(L"F11 — полноэкранный режим", 446.f, 18, hint);
        break;

    case GameState::Paused:
        drawCenteredText(L"Пауза", 250.f, 40);
        drawCenteredText(L"P — продолжить", 315.f, 20, sf::Color(170, 170, 190));
        drawCenteredText(L"R — начать заново", 345.f, 20, sf::Color(170, 170, 190));
        drawCenteredText(L"F11 — полноэкранный режим", 375.f, 18, hint);
        break;

    case GameState::EnterName:
        drawCenteredText(L"Игра окончена", 120.f, 34, sf::Color(255, 90, 90));
        drawCenteredText(L"Счёт: " + std::to_wstring(score_), 172.f, 26);
        drawCenteredText(L"Вы попали в таблицу лидеров!", 208.f, 20,
                         sf::Color(240, 220, 40));
        drawCenteredText(L"Введите имя:", 250.f, 20);
        drawNameInput();
        drawCenteredText(L"Enter — сохранить,  Esc — пропустить", 350.f, 18, hint);
        break;

    case GameState::GameOver:
        drawCenteredText(L"Таблица лидеров", 55.f, 30, sf::Color::Cyan);
        drawLeaderboard(105.f);
        drawCenteredText(L"Ваш счёт: " + std::to_wstring(score_), 500.f, 20);
        drawCenteredText(L"Enter — новая игра", 555.f, 20);
        break;

    case GameState::Leaders:
        drawCenteredText(L"Таблица лидеров", 55.f, 30, sf::Color::Cyan);
        drawLeaderboard(105.f);
        drawCenteredText(L"Enter — назад", 555.f, 20);
        break;

    default:
        break;
    }
}

// --------------------------------------------- служебный режим «снимки»

void Game::createScreenshots(const std::string& directory)
{
    namespace fs = std::filesystem;
    fs::create_directories(directory);

    sf::RenderTexture texture;
    if (!texture.create(static_cast<unsigned>(WindowWidth),
                        static_cast<unsigned>(WindowHeight)))
        return;

    // Рисуем сцену не в окно, а в текстуру, и сохраняем её в PNG.
    const auto save = [&](const char* file) {
        texture.clear(sf::Color(25, 25, 35));
        target_ = &texture;
        drawScene();
        target_ = &window_;
        texture.display();
        texture.getTexture().copyToImage().saveToFile(directory + "/" + file);
    };

    state_ = GameState::Ready;
    scores_.clear();
    highScore_ = 0;
    lastRank_ = -1;
    save("menu.png");

    state_ = GameState::Leaders;
    save("leaders_empty.png");

    // Готовый «наполненный» стол для иллюстрации игрового процесса.
    board_.clear();
    Piece left(PieceType::L);
    left.setPosition(0, 18);
    board_.lock(left);
    Piece right(PieceType::J);
    right.setPosition(7, 18);
    board_.lock(right);
    Piece middle(PieceType::T);
    middle.setPosition(3, 16);
    board_.lock(middle);

    state_ = GameState::Playing;
    score_ = 320;
    level_ = 2;
    lines_ = 12;
    highScore_ = 1200;
    combo_ = 2;
    dropTimer_ = 0.15f;
    grounded_ = false;
    nextQueue_.clear();
    nextQueue_.push_back(PieceType::I);
    nextQueue_.push_back(PieceType::T);
    bankType_ = PieceType::O;
    bankUsed_ = false;
    active_ = Piece(PieceType::S);
    active_.setPosition(4, 9);
    setStatus(L"Комбо ×2");
    save("playing.png");

    state_ = GameState::Paused;
    save("paused.png");

    state_ = GameState::EnterName;
    score_ = 580;
    lines_ = 15;
    nameInput_ = sf::String(L"Студент");
    save("name_input.png");

    state_ = GameState::GameOver;
    scores_.clear();
    scores_.push_back({ sf::String(L"Студент"), 580, 15, 2 });
    scores_.push_back({ sf::String(L"Игрок"), 420, 9, 1 });
    scores_.push_back({ sf::String(L"Alex"), 260, 5, 1 });
    lastRank_ = 0;
    save("leaders_result.png");

    state_ = GameState::Leaders;
    save("leaders_saved.png");
}
