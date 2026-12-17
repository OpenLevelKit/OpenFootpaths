#pragma once

// No engine types. Tests and the Unreal module compile the same model.
#include <cstdint>
#include <vector>

namespace Footpaths
{
struct Point
{
    double X = 0, Y = 0, Z = 0;
};

// Dirty rectangles have an exclusive upper bound.
struct Box
{
    int X0 = 0, Y0 = 0, X1 = 0, Y1 = 0;
    int Width() const { return X1 - X0; }
    int Height() const { return Y1 - Y0; }
    bool Empty() const { return Width() == 0; }
    void Include(Box Other);
};

struct Cell
{
    float Trips = 0;
    float Height = 0;
    bool IsBlocked() const { return Trips < 0; }
};

class Grid
{
public:
    static constexpr int MinSize = 8;
    static constexpr int MaxSize = 1024;
    static constexpr float MaxTrips = 65535;

    // Cell i covers [i,i+1). Z is elevation in the same units.
    bool Reset(int Width, int Height);
    int Width() const { return Columns; }
    int Height() const { return Rows; }
    bool Contains(Point P) const;
    Cell At(int X, int Y) const;
    bool Add(Point From, Point To, double Radius, double Passes = 1);
    bool BlockDisk(Point Center, double Radius, bool Blocked);
    bool Age(double HalfLives);

    // Save only occupied and excluded cells, sorted by row-major index.
    struct Record { int Index; Cell Value; };
    std::vector<Record> Snapshot() const;
    bool Restore(int Width, int Height, const std::vector<Record>& Records);

    Box Dirty() const { return Changes; }
    void Invalidate() { Changes = {0, 0, Columns, Rows}; }
    bool RenderMask(std::uint8_t* Pixels, int Count, float FullWear);

    // Snaps to supported cell centers. Returns an empty line for a disconnected route.
    std::vector<Point> Route(Point Start, Point End, double Threshold) const;

private:
    int Columns = 0, Rows = 0;
    std::vector<Cell> Cells;
    Box Changes, Used;
    double Scale = 1.0;
    float Peak = 0;
    void Materialize();
};
}
