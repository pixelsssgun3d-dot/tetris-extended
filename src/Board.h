#pragma once
#include <array>
#include "Piece.h"

// Игровое поле 10x20.
// В ячейке хранится 0 (пусто) или номер типа фигуры + 1 (закрашенная клетка).
class Board
{
public:
    static constexpr int Width = 10;
    static constexpr int Height = 20;

    Board();

    void clear();
    // Проверяет, что фигура целиком находится в поле и не пересекает занятые клетки.
    bool fits(const Piece& piece) const;
    // «Впечатывает» фигуру в поле.
    void lock(const Piece& piece);
    // Удаляет заполненные ряды и возвращает их количество.
    int clearFullLines();
    // «Проветривание»: убирает самую нижнюю занятую клетку столбца x,
    // сдвигая расположенные выше клетки на одну позицию вниз.
    bool ventilateColumn(int x);
    // Удаляет count нижних рядов, сдвигая содержимое стакана вниз.
    void dropBottomRows(int count);
    int cellAt(int x, int y) const;

private:
    bool isRowFull(int y) const;
    std::array<std::array<int, Width>, Height> grid_;
};
