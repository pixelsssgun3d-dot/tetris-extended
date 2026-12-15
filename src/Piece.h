#pragma once
#include <array>

// Тип фигуры (тетрамино). Значения совпадают с порядком цветов в Game.cpp.
enum class PieceType { I, J, L, O, S, T, Z };

// Координаты одной клетки фигуры (в клетках поля).
struct Cell
{
    int x;
    int y;
};

// Фигура «тетрамино»: хранит тип, положение на поле и номер поворота.
// Сами формы описаны в Piece.cpp в локальных координатах квадрата 3x3 или 4x4,
// поэтому поворот выполняется математически, без отдельных таблиц на каждый поворот.
class Piece
{
public:
    explicit Piece(PieceType type = PieceType::I);

    PieceType type() const { return type_; }
    int x() const { return x_; }
    int y() const { return y_; }

    // Клетки фигуры в системе координат поля.
    std::array<Cell, 4> cells() const;
    // Клетки фигуры в локальной системе координат (без смещения).
    std::array<Cell, 4> localCells() const;
    // Размер квадрата, в который вписана фигура: 4 для I, 2 для O, иначе 3.
    int boxSize() const;

    void move(int dx, int dy);
    void rotateClockwise();
    void rotateCounterClockwise();
    void setPosition(int x, int y);

private:
    PieceType type_;
    int x_;
    int y_;
    int rotation_; // 0..3 — количество поворотов по часовой стрелке
};
