#include "FootpathGrid.h"

#include <algorithm>
#include <cmath>
#include <queue>
#include <limits>

namespace Footpaths
{
namespace
{
struct Candidate
{
    int Index;
    double Cost;
    double Estimate;

    bool operator<(const Candidate& Other) const
    {
        return Estimate == Other.Estimate ? Index > Other.Index : Estimate > Other.Estimate;
    }
};

// Visit every cell touched by the chord, including both sides of a grid corner.
// The editor creates linear spline segments so this test also covers the bake.
template<class Predicate>
bool Supported(Point A, Point B, Predicate Walkable)
{
    int X = int(A.X), Y = int(A.Y);
    const int NX = std::abs(int(B.X) - X), NY = std::abs(int(B.Y) - Y);
    const int SX = A.X < B.X ? 1 : -1, SY = A.Y < B.Y ? 1 : -1;
    int I = 0, J = 0;
    while (I < NX || J < NY)
    {
        const int D = (2 * I + 1) * NY - (2 * J + 1) * NX;
        if (D == 0 && (!Walkable(X + SX, Y) || !Walkable(X, Y + SY))) return false;
        if (D <= 0) { X += SX; ++I; }
        if (D >= 0) { Y += SY; ++J; }
        if (!Walkable(X,Y)) return false;
    }
    return true;
}

template<class Predicate>
std::vector<Point> Simplify(const std::vector<Point>& Raw, Predicate Walkable)
{
    std::vector<Point> Line;
    Line.push_back(Raw.front());
    // Limit each fit to a short stretch, even on a long serpentine trail.
    const auto Fit = [&](auto&& Self, int A, int B) -> void
    {
        if (B - A > 1)
        {
            const Point P = Raw[A], Q = Raw[B];
            const double DX = Q.X - P.X, DY = Q.Y - P.Y;
            const double Size = DX * DX + DY * DY;
            double Worst = 0;
            int Split = (A + B) / 2;
            for (int I = A + 1; I < B; ++I)
            {
                const Point R = Raw[I];
                const double T = std::clamp(((R.X - P.X) * DX + (R.Y - P.Y) * DY) / Size, 0., 1.);
                const double X = R.X - P.X - T * DX, Y = R.Y - P.Y - T * DY;
                const double Z = R.Z - P.Z - T * (Q.Z - P.Z);
                const double Error = X*X + Y*Y + Z*Z;
                if (Error > Worst) { Worst = Error; Split = I; }
            }
            if (Worst > 0.75 * 0.75 || !Supported(P, Q, Walkable))
            {
                Self(Self, A, Split);
                Self(Self, Split, B);
                return;
            }
        }
        Line.push_back(Raw[B]);
    };
    const int Last = int(Raw.size()) - 1;
    for (int I = 0; I < Last; I += 64) Fit(Fit, I, std::min(I + 64, Last));
    return Line;
}
}

std::vector<Point> Grid::Route(Point Start, Point End, double Threshold) const
{
    if (!Contains(Start) || !Contains(End) || !(Threshold > 0 && Threshold <= MaxTrips)) return {};
    const int EX = int(End.X), EY = int(End.Y);
    const int First = int(Start.Y) * Columns + int(Start.X), Last = EY * Columns + EX;
    const auto Walkable = [this, Threshold](int X, int Y) { return At(X,Y).Trips >= Threshold; };
    if (First == Last || !Walkable(int(Start.X),int(Start.Y)) || !Walkable(EX,EY)) return {};

    // The most worn cell bounds the cost from below, even after exclusions
    // (which can only decrease maximum wear). No field scan is required.
    const auto Weight = [](double Trips) { return 1. + 24. / (1. + Trips); };
    const double Best = Weight(static_cast<float>(Peak * Scale));
    constexpr double Diagonal = 1.4142135623730951;
    const auto Estimate = [=](int X, int Y)
    {
        const int U = std::abs(X - EX), V = std::abs(Y - EY);
        return Best * (std::max(U,V) + (Diagonal - 1) * std::min(U,V));
    };
    const auto Local = [this](int X, int Y)
    {
        return (Y - Used.Y0) * Used.Width() + X - Used.X0;
    };
    struct Visit { double Cost = std::numeric_limits<double>::infinity(); int Prev = -1; };
    std::vector<Visit> Seen(Used.Width() * Used.Height());
    std::priority_queue<Candidate> Open;
    Seen[Local(int(Start.X),int(Start.Y))].Cost = 0;
    Open.push({First, 0, Estimate(int(Start.X),int(Start.Y))});
    while (!Open.empty())
    {
        const Candidate Here = Open.top();
        Open.pop();
        const int X = Here.Index % Columns, Y = Here.Index / Columns;
        if (Here.Cost > Seen[Local(X,Y)].Cost) continue;
        if (Here.Index == Last)
        {
            std::vector<Point> Raw;
            for (int I = Last; I >= 0;)
            {
                const int U = I % Columns, V = I / Columns;
                Raw.push_back({U + 0.5, V + 0.5, Cells[I].Height});
                I = Seen[Local(U,V)].Prev;
            }
            std::reverse(Raw.begin(), Raw.end());
            return Simplify(Raw, Walkable);
        }

        const double OriginTrips = At(X,Y).Trips;
        for (int DY = -1; DY <= 1; ++DY)
        for (int DX = -1; DX <= 1; ++DX)
        {
            const int U = X + DX, V = Y + DY;
            const double Trips = At(U,V).Trips;
            if ((!DX && !DY) || Trips < Threshold) continue;
            if (DX && DY && (!Walkable(U,Y) || !Walkable(X,V))) continue;
            const double Distance = DX && DY ? Diagonal : 1.;
            const double Cost = Here.Cost + Distance * Weight(std::min(OriginTrips, Trips));
            Visit& Step = Seen[Local(U,V)];
            if (Cost >= Step.Cost) continue;
            Step = {Cost, Here.Index};
            Open.push({V * Columns + U, Cost, Cost + Estimate(U,V)});
        }
    }
    return {};
}
}
