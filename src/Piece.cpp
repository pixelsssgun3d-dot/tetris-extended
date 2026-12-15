#include "Piece.h"

namespace
{
// Базовые формы всех семи фигур в локальных координатах.
const std::array<Cell, 4> kShapes[7] = {
    {{ {0, 1}, {1, 1}, {2, 1}, {3, 1} }},  // I
    {{ {0, 0}, {0, 1}, {1, 1}, {2, 1} }},  // J
    {{ {2, 0}, {0, 1}, {1, 1}, {2, 1} }},  // L
    {{ {0, 0}, {1, 0}, {0, 1}, {1, 1} }},  // O
    {{ {1, 0}, {2, 0}, {0, 1}, {1, 1} }},  // S
    {{ {1, 0}, {0, 1}, {1, 1}, {2, 1} }},  // T
    {{ {0, 0}, {1, 0}, {1, 1}, {2, 1} }}   // Z
};
}

Piece::Piece(PieceType type) : type_(type), x_(0), y_(0), rotation_(0)
{
}

int Piece::boxSize() const
{
    switch (type_)
    {
    case PieceType::I: return 4;
    case PieceType::O: return 2;
    default:           return 3;
    }
}

std::array<Cell, 4> Piece::localCells() const
{
    std::array<Cell, 4> result = kShapes[static_cast<int>(type_)];
    const int n = boxSize();
    // Поворот на 90 градусов по часовой стрелке:
    // (x, y) -> (n - 1 - y, x). Повторяем rotation_ раз.
    for (int r = 0; r < rotation_; ++r)
    {
        for (Cell& c : result)
        {
            const int oldX = c.x;
            c.x = n - 1 - c.y;
            c.y = oldX;
        }
    }
    return result;
}

std::array<Cell, 4> Piece::cells() const
{
    std::array<Cell, 4> result = localCells();
    for (Cell& c : result)
    {
        c.x += x_;
        c.y += y_;
    }
    return result;
}

void Piece::move(int dx, int dy)
{
    x_ += dx;
    y_ += dy;
}

void Piece::rotateClockwise()
{
    rotation_ = (rotation_ + 1) % 4;
}

void Piece::rotateCounterClockwise()
{
    rotation_ = (rotation_ + 3) % 4;
}

void Piece::setPosition(int x, int y)
{
    x_ = x;
    y_ = y;
}
