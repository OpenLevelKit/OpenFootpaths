#include "FootpathGrid.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>

using namespace Footpaths;

#define CHECK(test) do { if (!(test)) { std::cerr << "Check failed at line " << __LINE__ << ": " #test "\n"; std::exit(1); } } while (false)

static bool Near(double A, double B) { return std::abs(A-B) < 0.00003; }

static void Coverage()
{
    Grid G;
    const auto Bad = std::numeric_limits<double>::quiet_NaN();
    CHECK(!G.Reset(-1,10) && !G.Reset(1025,10) && G.Reset(80,30));
    CHECK(!G.Add({Bad,5},{26,7},2));
    CHECK(!G.Add({0,5},{80,7},2));
    CHECK(!G.Add({0,5},{1,7},0));
    CHECK(!G.Add({0,5},{1,7},2,Bad));
    CHECK(!G.Age(-1) && !G.Age(Bad));
    std::vector<std::uint8_t> Pixels(80*30);
    CHECK(!G.RenderMask(Pixels.data(),3,4));
    CHECK(G.RenderMask(Pixels.data(),int(Pixels.size()),4));
    CHECK(G.Add({10,5},{10,5,2},1.25) && G.Dirty().Empty());
    CHECK(G.Add({5.5,5.5,0},{25.5,5.5,20},2,1));
    CHECK(Near(G.At(5,5).Trips,0.5) && Near(G.At(25,5).Trips,0.5));
    CHECK(Near(G.At(15,5).Trips,1) && Near(G.At(15,5).Height,10));
    CHECK(Near(G.At(15,6).Trips,std::pow(0.75,1.5)) && Near(G.At(15,7).Trips,0));
    CHECK(G.Add({25.5,5.5,20},{5.5,5.5,0},2,1));
    const auto R = G.Dirty();
    CHECK(R.Width() < 25 && R.Height()==3);
    CHECK(G.RenderMask(Pixels.data(),R.Width()*R.Height(),4));
    CHECK(Pixels[(5-R.Y0)*R.Width()+15-R.X0]==128);
    CHECK(G.Age(1) && Near(G.At(15,5).Trips,1));
    CHECK(G.Add({5.5,5.5,0},{25.5,5.5,20},2,3) && Near(G.At(15,5).Trips,4));
    CHECK(G.Age(60) && G.Snapshot().empty());
    CHECK(G.Add({0,0},{79.99,29.99},1));
    CHECK(G.At(-1,0).Trips==0 && G.At(80,29).Trips==0);
}

static void Replay()
{
    const Point A{0.5,3.5,0}, B{119.5,48.5,20};
    Grid Ref;
    CHECK(Ref.Reset(120,59) && Ref.Add(A,B,2.6,4));
    for (int Hz : {30,60,120})
    {
        Grid Split;
        CHECK(Split.Reset(120,59));
        Point Prev = A;
        for (int I=1; I<=Hz*8; ++I)
        {
            const double T=double(I)/(Hz*8);
            const Point P{A.X+(B.X-A.X)*T,A.Y+(B.Y-A.Y)*T,B.Z*T};
            CHECK(Split.Add(Prev,P,2.6,4));
            Prev=P;
        }
        for (int Y=0; Y<59; ++Y)
        for (int X=0; X<120; ++X)
        {
            CHECK(Near(Ref.At(X,Y).Trips,Split.At(X,Y).Trips));
            if (Ref.At(X,Y).Trips>0.001) CHECK(Near(Ref.At(X,Y).Height,Split.At(X,Y).Height));
        }
    }
}

static void Fork()
{
    Grid G;
    CHECK(G.Reset(80,60));
    const Point A{5.5,30.5},B{75.5,30.5},Rock{40.5,30.5};
    CHECK(G.BlockDisk(Rock,10,true));
    CHECK(G.Add(A,B,2,1) && G.Route(A,B,0.1).empty());
    for (const int Sign : {-1,1})
    {
        const double N=Sign<0?24.:5.;
        Point P{22.5,30.5+Sign*17},Q{58.5,P.Y};
        CHECK(G.Add(A,P,3,N) && G.Add(P,Q,3,N) && G.Add(Q,B,3,N));
    }
    const auto Forward=G.Route(A,B,1);
    CHECK(Forward.size()>=4 && Forward.size()<20);
    const auto Validate=[&](const std::vector<Point>& Line, int Direction)
    {
        CHECK(!Line.empty());
        for (std::size_t I=1; I<Line.size(); ++I)
        {
            for(int J=0; J<=500; ++J)
            {
                const double T=J/500.;
                const double X=Line[I-1].X*(1-T)+Line[I].X*T, Y=Line[I-1].Y*(1-T)+Line[I].Y*T;
                CHECK(G.At(int(X),int(Y)).Trips>=1);
                if (std::abs(X-Rock.X)<9) CHECK((Y-Rock.Y)*Direction>10);
            }
        }
    };
    Validate(Forward,-1);
    CHECK(G.Age(1));
    const auto Saved=G.Snapshot();
    Grid Copy;
    CHECK(Copy.Restore(80,60,Saved));
    CHECK(Copy.At(40,30).IsBlocked());
    CHECK(Near(Copy.At(40,13).Trips,12));
    CHECK(Copy.Route(A,B,1).size()==G.Route(A,B,1).size());
    CHECK(!Copy.Restore(80,60,{{10,{1,0}},{10,{1,0}}}));
    CHECK(!Copy.Restore(80,60,{{-1,{1,0}}}));
    CHECK(!Copy.Restore(80,60,{{4800,{1,0}}}));
    CHECK(!Copy.Restore(80,60,{{3,{-8,0}}}));
    CHECK(!Copy.Restore(80,60,{{3,{1,std::numeric_limits<float>::infinity()}}}));
    CHECK(Near(Copy.At(40,13).Trips,12));
    CHECK(G.BlockDisk({40.5,13.5},6,true));
    Validate(G.Route(A,B,1),1);
    CHECK(G.Age(48) && G.Route(A,B,0.01).empty() && G.At(40,30).IsBlocked());
    CHECK(G.BlockDisk(Rock,10,false) && !G.At(40,30).IsBlocked());
}

static void Corners()
{
    Grid G;
    CHECK(G.Restore(8,8,{{0,{1,0}},{9,{1,0}}}));
    CHECK(G.Route({0,0},{1,1},0.1).empty());
    CHECK(G.Restore(8,8,{{0,{1,0}},{1,{1,0}},{9,{1,0}}}));
    CHECK(G.Route({0,0},{1,1},0.1).size()==3);
    CHECK(G.Route({0,0},{0,0},1).empty() && G.Route({0,0},{1,1},0).empty());
    CHECK(G.Restore(8,8,{{0,{1,0}},{1,{1,8}},{2,{1,0}}}));
    CHECK(G.Route({0,0},{2,0},1).size()==3);
}

static void Saturation()
{
    Grid G, Restored;
    CHECK(G.Reset(8,8));
    const Point A{0.5,4.5}, B{7.5,4.5};
    CHECK(G.Add(A,B,1,1) && G.Age(.003));
    for (int I=0; I<65; ++I) CHECK(G.Add(A,B,1,1024));
    CHECK(G.At(4,4).Trips==Grid::MaxTrips);
    CHECK(Restored.Restore(8,8,G.Snapshot()));
    CHECK(Restored.At(4,4).Trips==Grid::MaxTrips);
    CHECK(G.Age(1) && std::abs(G.At(4,4).Trips - Grid::MaxTrips / 2) < .002f);
}

static void Directions()
{
    // Short stamps exercise the reference rectangle while long ones exercise
    // the tighter per-row window. Reverse travel must not change the result.
    for (int I=0; I<100; ++I)
    {
        Grid Long, Short;
        CHECK(Long.Reset(147,89) && Short.Reset(147,89));
        const Point A{.25+I%9, double((I*23)%89), 2.5};
        const Point B{146.7-I%5, double((I*47)%89), -1.5};
        const double Radius=1.+(I%13)*.31;
        CHECK(Long.Add(A,B,Radius));
        Point Last=B;
        for (int J=1; J<=140; ++J)
        {
            const double T=J/140.;
            Point P{B.X+(A.X-B.X)*T, B.Y+(A.Y-B.Y)*T, B.Z+(A.Z-B.Z)*T};
            CHECK(Short.Add(Last,P,Radius));
            Last=P;
        }
        for (int Y=0; Y<89; ++Y)
        for (int X=0; X<147; ++X)
        {
            CHECK(Near(Long.At(X,Y).Trips,Short.At(X,Y).Trips));
            if (Long.At(X,Y).Trips>.001) CHECK(Near(Long.At(X,Y).Height,Short.At(X,Y).Height));
        }
    }
}

static void Cost()
{
    using Clock=std::chrono::steady_clock;
    const auto Millis=[](Clock::time_point T){return std::chrono::duration<double,std::milli>(Clock::now()-T).count();};
    Grid G;
    CHECK(G.Reset(512,512));
    const auto Start=Clock::now();
    for (int I=0; I<100000; ++I)
    {
        const double X=I%500+3., Y=(I/500)*2+3.;
        CHECK(G.Add({X,Y},{X+2,Y},3));
    }
    const auto Stamp=Millis(Start);
    std::vector<std::uint8_t> Mask(512*512);
    const auto Render=Clock::now();
    for (int I=0; I<100; ++I)
    {
        G.Invalidate();
        CHECK(G.RenderMask(Mask.data(),int(Mask.size()),10));
    }
    const auto Texture=Millis(Render);
    const auto Begin=Clock::now();
    const auto R=G.Route({8,200},{490,200},0.25);
    CHECK(!R.empty());
    const auto Search=Millis(Begin);
    const auto Long=Clock::now();
    for (int I=0; I<100; ++I) CHECK(G.Add({2,2},{510,510},3));
    const auto Diagonal=Millis(Long);
    std::cout << "CPU 512x512: " << Stamp/100. << " us/segment, " << Texture/100.
              << " ms/full mask, " << Diagonal/100. << " ms/diagonal, " << Search << " ms for 482-cell route. No GPU transfer.\n";
}

int main()
{
    Coverage(); Replay(); Fork(); Corners(); Directions(); Saturation();
    std::cout << "Coverage, ageing, frame splits, obstacles, routes, saturation and restore passed.\n";
    Cost();
}
