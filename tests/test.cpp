// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
// Swan 3D and Wayfire port contributions, 2026-12-12
#include "swan.hpp"
#include "software.hpp"
#include <cassert>
#include <iostream>

int main()
{
    using namespace plane;
    const box win{155,103,640,480};
    motion m;
    auto plain = build(win,m);
    assert(plain.vertices.size() == 14*3);
    for (auto& v : plain.vertices)
    {
        assert(std::abs(v.xy.x - (win.x+win.width*v.uv.x)) < .001);
        assert(std::abs(v.xy.y - (win.y+win.height*v.uv.y)) < .001);
    }
    for (int y = 0; y < 24; ++y)
        for (int x = 0; x < 32; ++x)
        {
            dvec2 p(win.x+x*20+10,win.y+y*20+10);
            auto uv = map_point(plain,p,true);
            assert(uv);
            auto back = map_point(plain,*uv,false);
            assert(back && glm::length(*back-p)<.001);
        }
    assert(!map_point(plain,{0,0},true));
    assert(build({0,0,0,0},m).vertices.empty());
    std::vector<uint32_t> input(640*480),out(640*480);
    for (int j=0; j<640*480; ++j) input[j]=0xff000000u+j;
    raster(plain,win,640,480,out.data(),input.data(),640,480,{0,0,640,480});
    assert(out==input);
    int count=0;
    motion opening;
    opening.swan=opening.incoming=opening.opening=true;
    opening.bottom=663;
    for (auto dims : {win,box{0,0,43,950},box{0,0,1920,1080}})
    {
        double lastX=-1e9;
        for(int i=0;i<=360;++i)
        {
            opening.progress=1.-i/360.;
            const auto frame=swan_mesh(dims,opening);
            assert(!frame.vertices.empty());
            assert(frame.alpha==(i==0 ? 0 : 1));
            if (i==0) assert(frame.bounds.x+frame.bounds.width<0);
            if (i<=88)
            {
                assert(frame.pivot.x>=lastX);
                lastX=frame.pivot.x;
                assert(frame.bounds.y+frame.bounds.height<opening.bottom);
            }
            for(const auto& v:frame.vertices)
            {
                assert(v.w>0 && std::isfinite(v.xy.x) && std::isfinite(v.xy.y));
                if (i==360)
                {
                    assert(std::abs(v.xy.x-(dims.x+dims.width*v.uv.x))<.001);
                    assert(std::abs(v.xy.y-(dims.y+dims.height*v.uv.y))<.001);
                }
            }
        }
    }
    std::fill(out.begin(),out.end(),0);
    raster(swan_mesh(win,opening),win,640,480,out.data(),input.data(),640,480,{0,0,640,480});
    assert(out==input);
    std::cout<<"Passed swan opening, forward travel and final texture tests.\n";
    auto sheet = swan_mesh(win,m);
    std::fill(out.begin(),out.end(),0);
    raster(sheet,win,640,480,out.data(),input.data(),640,480,{0,0,640,480});
    assert(out==input);
    for (auto dims : {win,box{0,0,43,950},box{0,0,1920,1080}})
    {
        motion a;
        a.bottom=656;
        for(int i=0;i<=400;++i)
        {
            a.progress=i/400.;
            auto frame=swan_mesh(dims,a);
            assert(!frame.vertices.empty() && frame.vertices.size()%3==0);
            for(const auto& v:frame.vertices)
            {
                assert(v.w>0 && std::isfinite(v.light));
                assert(std::isfinite(v.xy.x) && std::isfinite(v.xy.y));
                if(a.progress>=.52) assert(v.xy.y<a.bottom);
                if(i==400) assert(v.xy.x>a.output.x);
            }
            if(i==400) assert(frame.alpha==0);
        }
    }
    std::cout<<"Passed swan texture, panel clearance and exit tests.\n";
    for (auto dims : {win,box{0,0,1,1},box{20,-8,73,960},box{-10,1,1856,43},
                      box{-100,-200,1200.25,970.5}, box{0,0,3840,2160}})
        for (bool incoming : {true,false})
            for (auto path : {.1,.75,1.,1.5,2.,4.})
                for (bool directed : {true,false})
                {
                    motion a;
                    a.incoming=incoming;
                    a.path=path;
                    if(directed) a.target=dvec2(923,700);
                    for(int j=0; j<=200; ++j)
                    {
                        a.progress=j/200.;
                        auto frame=build(dims,a);
                        assert(!frame.vertices.empty() && frame.vertices.size()%3==0);
                        auto b=frame.bounds;
                        assert(frame.alpha >= 0 && frame.alpha <= 1);
                        if(j==200)
                        {
                            assert(frame.alpha==0);
                            if (directed) assert(glm::length(frame.pivot-*a.target)<.001);
                        }
                        double area=0;
                        for (unsigned i=0;i<frame.vertices.size();i+=3)
                        {
                            auto v=frame.vertices.data()+i;
                            area+=std::abs(cross(v[1].uv-v[0].uv,v[2].uv-v[0].uv))*.5;
                        }
                        assert(std::abs(area-1.) < .0001);
                        for(auto& v : frame.vertices)
                        {
                            assert(v.xy.x>=b.x && v.xy.x<=b.x+b.width);
                            assert(v.xy.y>=b.y && v.xy.y<=b.y+b.height);
                            assert(v.w>0 && std::isfinite(v.w) && std::isfinite(v.light));
                        }
                        ++count;
                    }
                }
    std::cout<<"Passed flat texture, mapping and "<<count<<" motion frames.\n";
}
