#include "Board.h"

Board::Board()
{
    clear();
}

void Board::clear()
{
    for (auto& row : grid_)
        row.fill(0);
}

int Board::cellAt(int x, int y) const
{
    return grid_[y][x];
}

bool Board::fits(const Piece& piece) const
{
    for (const Cell& c : piece.cells())
    {
        // Выход за боковые стенки и за нижнюю границу запрещён.
        if (c.x < 0 || c.x >= Width || c.y >= Height)
            return false;
        // Верхняя граница открыта: фигура может «вылезать» над полем.
        if (c.y >= 0 && grid_[c.y][c.x] != 0)
            return false;
    }
    return true;
}

void Board::lock(const Piece& piece)
{
    const int value = static_cast<int>(piece.type()) + 1;
    for (const Cell& c : piece.cells())
    {
        if (c.y >= 0 && c.y < Height && c.x >= 0 && c.x < Width)
            grid_[c.y][c.x] = value;
    }
}

bool Board::isRowFull(int y) const
{
    for (int x = 0; x < Width; ++x)
    {
        if (grid_[y][x] == 0)
            return false;
    }
    return true;
}

bool Board::ventilateColumn(int x)
{
    if (x < 0 || x >= Width)
        return false;

    // Ищем самую нижнюю занятую клетку выбранного столбца.
    int bottom = -1;
    for (int y = Height - 1; y >= 0; --y)
    {
        if (grid_[y][x] != 0)
        {
            bottom = y;
            break;
        }
    }
    if (bottom < 0)
        return false;

    // Убираем найденную клетку, опуская весь столбец выше неё на одну позицию.
    for (int y = bottom; y > 0; --y)
        grid_[y][x] = grid_[y - 1][x];
    grid_[0][x] = 0;
    return true;
}

void Board::dropBottomRows(int count)
{
    if (count <= 0)
        return;
    if (count >= Height)
    {
        clear();
        return;
    }

    // Новый нижний ряд получает содержимое ряда (Height - 1 - count).
    for (int y = Height - 1; y >= count; --y)
        grid_[y] = grid_[y - count];
    for (int y = 0; y < count; ++y)
        grid_[y].fill(0);
}

int Board::clearFullLines()
{
    int removed = 0;
    int y = Height - 1;
    while (y >= 0)
    {
        if (isRowFull(y))
        {
            // Сдвигаем всё, что выше, на одну строку вниз.
            for (int row = y; row > 0; --row)
                grid_[row] = grid_[row - 1];
            grid_[0].fill(0);
            ++removed;
        }
        else
        {
            --y;
        }
    }
    return removed;
}
