#include "FootpathGrid.h"

#include <algorithm>
#include <cmath>

namespace Footpaths
{
void Box::Include(Box Other)
{
    if (Other.Empty()) return;
    if (Empty()) { *this = Other; return; }
    X0 = std::min(X0, Other.X0);
    X1 = std::max(X1, Other.X1);
    Y0 = std::min(Y0, Other.Y0);
    Y1 = std::max(Y1, Other.Y1);
}

bool Grid::Reset(int WidthIn, int HeightIn)
{
    if (WidthIn < MinSize || WidthIn > MaxSize || HeightIn < MinSize || HeightIn > MaxSize)
        return false;
    Columns = WidthIn;
    Rows = HeightIn;
    Cells.assign(Columns * Rows, Cell{});
    Peak = 0;
    Scale = 1.0;
    Used = {};
    Invalidate();
    return true;
}

bool Grid::Contains(Point P) const
{
    return P.X >= 0 && P.X < Columns && P.Y >= 0 && P.Y < Rows && std::abs(P.Z) <= 1e6;
}

Cell Grid::At(int X, int Y) const
{
    if (X < 0 || X >= Columns || Y < 0 || Y >= Rows) return {};
    Cell Result = Cells[Y * Columns + X];
    // Converting a saturated value to lazy storage and back can round up by
    // one float ULP. Never emit a save that exceeds our own validation bound.
    if (!Result.IsBlocked()) Result.Trips = std::min(MaxTrips, static_cast<float>(Result.Trips * Scale));
    return Result;
}

namespace
{
Box Bounds(Point A, Point B, double Radius, int Width, int Height)
{
    return {
        std::max(0, int(std::min(A.X, B.X) - Radius)),
        std::max(0, int(std::min(A.Y, B.Y) - Radius)),
        std::min(Width, int(std::max(A.X, B.X) + Radius) + 1),
        std::min(Height, int(std::max(A.Y, B.Y) + Radius) + 1)
    };
}
}

bool Grid::Add(Point From, Point To, double Radius, double Passes)
{
    if (!Contains(From) || !Contains(To) || !(Radius >= 1 && Radius <= 64) ||
        !(Passes > 0 && Passes <= 1024)) return false;
    const double DX = To.X - From.X, DY = To.Y - From.Y;
    const double Distance = std::sqrt(DX * DX + DY * DY);
    if (Distance < 1e-8) return true;
    const double UX = DX / Distance, UY = DY / Distance;
    const Box Window = Bounds(From, To, Radius, Columns, Rows);
    // A long diagonal crosses only a narrow band of the bounding rectangle.
    // Intersect each scanline with that band, keeping both rounded end caps.
    const bool Clip = Window.Width() > 4 * Radius && std::abs(UY) > 0.0001;
    const double Span = Clip ? Radius / std::abs(UY) : 0;
    const double Slope = Clip ? UX / UY : 0;
    Box Touched;
    for (int Y = Window.Y0; Y < Window.Y1; ++Y)
    {
        const double PY = Y + 0.5 - From.Y;
        const double Middle = From.X + PY * Slope;
        const int Left = Clip ? std::max(Window.X0, int(Middle - Span)) : Window.X0;
        const int Right = Clip ? std::min(Window.X1, int(Middle + Span) + 1) : Window.X1;
        for (int X = Left; X < Right; ++X)
        {
            Cell& C = Cells[Y * Columns + X];
            if (C.IsBlocked()) continue;
            const double PX = X + 0.5 - From.X;
            const double Offset = (PX * UY - PY * UX) / Radius;
            const double Q = 1 - Offset * Offset;
            if (Q <= 0) continue;

            // Integrate a compact parabola along the segment, clipped to this cell's
            // footprint. Splitting a walk at frame boundaries preserves its integral.
            const double Along = PX * UX + PY * UY;
            const double Limit = std::sqrt(Q);
            const double A = std::max(-Limit, -Along / Radius);
            const double B = std::min(Limit, (Distance - Along) / Radius);
            if (B <= A) continue;
            const double Integral = (B - A) * (Q - (A*A + A*B + B*B) / 3);
            const double Added = 0.75 * Integral * Passes;
            if (Added <= 0) continue;

            // Use the same kernel's first moment for the terrain height along slopes.
            const double Moment = (B - A) * (A + B) * (0.5 * Q - 0.25 * (A*A + B*B));
            const double T = std::clamp((Along + Radius * Moment / Integral) / Distance, 0., 1.);
            const double Z = From.Z + (To.Z - From.Z) * T;
            const double Old = C.Trips * Scale;
            C.Height = static_cast<float>(C.Height + (Z - C.Height) * Added / (Old + Added));
            C.Trips = static_cast<float>(std::min<double>(MaxTrips, Old + Added) / Scale);
            Peak = std::max(Peak, C.Trips);
            Touched.Include({X, Y, X + 1, Y + 1});
        }
    }
    Used.Include(Touched);
    Changes.Include(Touched);
    return true;
}

bool Grid::BlockDisk(Point Center, double Radius, bool Blocked)
{
    if (!Contains(Center) || !(Radius > 0 && Radius <= MaxSize)) return false;
    const Box Window = Bounds(Center, Center, Radius, Columns, Rows);
    for (int Y = Window.Y0; Y < Window.Y1; ++Y)
    for (int X = Window.X0; X < Window.X1; ++X)
    {
        const double DX = X + 0.5 - Center.X, DY = Y + 0.5 - Center.Y;
        Cell& C = Cells[Y * Columns + X];
        if (DX * DX + DY * DY > Radius * Radius || C.IsBlocked() == Blocked) continue;
        Changes.Include({X, Y, X + 1, Y + 1});
        C = {Blocked ? -1.f : 0.f, 0.f};
    }
    return true;
}

void Grid::Materialize()
{
    Peak = 0;
    Box Active;
    for (int Y = Used.Y0; Y < Used.Y1; ++Y)
    for (int X = Used.X0; X < Used.X1; ++X)
    {
        Cell& C = Cells[Y * Columns + X];
        if (C.Trips <= 0) continue;
        C.Trips = static_cast<float>(C.Trips * Scale);
        Peak = std::max(Peak, C.Trips);
        if (C.Trips < 1e-7f) C = {};
        else Active.Include({X, Y, X + 1, Y + 1});
    }
    Used = Active;
    Scale = 1;
}

bool Grid::Age(double HalfLives)
{
    if (!(HalfLives >= 0 && std::isfinite(HalfLives))) return false;
    if (HalfLives == 0 || Used.Empty()) return true;
    Scale *= std::exp2(-HalfLives);
    Changes.Include(Used);
    if (Scale < 1.0 / 4096) Materialize();
    return true;
}

bool Grid::RenderMask(std::uint8_t* Pixels, int Count, float FullWear)
{
    if (!Pixels || Count != Changes.Width() * Changes.Height() || !(FullWear > 0 && std::isfinite(FullWear)))
        return false;
    const double Gain = 255. * Scale / FullWear;
    for (int Y = Changes.Y0; Y < Changes.Y1; ++Y)
    for (int X = Changes.X0; X < Changes.X1; ++X)
    {
        const double Wear = Cells[Y * Columns + X].Trips * Gain;
        *Pixels++ = static_cast<std::uint8_t>(std::clamp(Wear + 0.5, 0., 255.));
    }
    Changes = {};
    return true;
}

std::vector<Grid::Record> Grid::Snapshot() const
{
    std::vector<Record> Result;
    for (int Y = 0; Y < Rows; ++Y)
    for (int X = 0; X < Columns; ++X)
    {
        const Cell C = At(X,Y);
        if (C.Trips != 0) Result.push_back({Y * Columns + X, C});
    }
    return Result;
}

bool Grid::Restore(int W, int H, const std::vector<Record>& Records)
{
    // Check every record before altering an existing field.
    if (W < MinSize || H < MinSize || W > MaxSize || H > MaxSize ||
        Records.size() > static_cast<std::size_t>(W * H)) return false;
    int Last = -1;
    for (const Record& R : Records)
    {
        const Cell C = R.Value;
        if (R.Index <= Last || R.Index >= W * H || !(std::abs(C.Height) <= 1e6f) ||
            !((C.Trips == -1 && C.Height == 0) || (C.Trips > 0 && C.Trips <= MaxTrips))) return false;
        Last = R.Index;
    }
    Reset(W,H);
    for (const Record& R : Records)
    {
        Cells[R.Index] = R.Value;
        Peak = std::max(Peak, R.Value.Trips);
        const int X = R.Index % W, Y = R.Index / W;
        if (!R.Value.IsBlocked()) Used.Include({X, Y, X + 1, Y + 1});
    }
    return true;
}
}
