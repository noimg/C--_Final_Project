// Lightweight CPU render benchmark for the production scene code.
#include "../src/gui.cpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>
using namespace ui;

static double nowMs() {
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) * 1000.0 / double(f.QuadPart);
}

static float dealTotal(const App& a) {
    float total=a.dealMotion.duration+(a.dealMotion.count>0?a.dealMotion.stagger*(a.dealMotion.count-1):0.f);
    if(a.dealMotion.revealThrough>=0) {
        float reveal=a.dealMotion.duration+a.dealMotion.stagger*a.dealMotion.revealThrough+a.dealMotion.flipDuration;
        if(reveal>total) total=reveal;
    }
    return total;
}

static void finishDeal(App& a) {
    if(!a.dealMotion.active) return;
    a.advanceDeal(dealTotal(a));
    assert(!a.dealMotion.active);
}

static void drawOne(App& a, Graphics& g, int w, int h) {
    g.ResetTransform();
    g.ResetClip();
    a.renderCached(g,w,h);
}

struct Scenario {
    std::string name;
    std::function<void(App&)> prepare;
    std::function<void(App&,int)> tick;
    Scenario(const char* n,std::function<void(App&)> p,std::function<void(App&,int)> t={})
        : name(n),prepare(p),tick(t) {}
};

static std::vector<Scenario> scenarios() {
    std::vector<Scenario> v;
    v.push_back({"menu", [](App& a){ a.page=Page::Main; }});
    v.push_back({"menu-hover", [](App& a){ a.page=Page::Main; a.hot=OpenPlay; }});
    v.push_back({"select", [](App& a){ a.page=Page::Select; }});
    v.push_back({"settings", [](App& a){ a.page=Page::Settings; }});
    v.push_back({"blackjack-wait", [](App& a){
        a.work=Workshop(42); a.work.select(0); a.page=Page::Table;
    }});
    v.push_back({"blackjack-deal-mid", [](App& a){
        a.work=Workshop(42); a.work.select(0); a.page=Page::Table;
        a.run(nullptr,StartDeal); assert(a.dealMotion.active);
        a.advanceDeal(dealTotal(a)*0.45f);
    }});
    v.push_back({"blackjack-idle", [](App& a){
        a.work=Workshop(42); a.work.select(0); a.page=Page::Table;
        a.run(nullptr,StartDeal); finishDeal(a);
    }});
    v.push_back({"trump-wait", [](App& a){
        a.work=Workshop(42); a.work.select(1); a.page=Page::Table;
    }});
    v.push_back({"trump-deal-mid", [](App& a){
        a.work=Workshop(42); a.work.select(1); a.page=Page::Table;
        a.run(nullptr,StartDeal); assert(a.dealMotion.active);
        a.advanceDeal(dealTotal(a)*0.45f);
    }});
    v.push_back({"trump-idle", [](App& a){
        a.work=Workshop(42); a.work.select(1); a.page=Page::Table;
        a.run(nullptr,StartDeal); finishDeal(a);
    }});
    v.push_back({"tarot-single-drawn", [](App& a){
        a.work=Workshop(42); a.work.select(2); a.page=Page::Table;
        a.run(nullptr,TarotDraw); finishDeal(a);
    }});
    v.push_back({"tarot-single-flip-mid", [](App& a){
        a.work=Workshop(42); a.work.select(2); a.page=Page::Table;
        a.run(nullptr,TarotDraw); finishDeal(a);
        a.run(nullptr,TarotReveal); assert(a.motion.active);
        a.advanceMotion(a.motion.duration*0.5f);
    }});
    v.push_back({"tarot3-drawn", [](App& a){
        a.work=Workshop(42); assert(a.work.select(2));
        assert(a.work.active().deal(42,1)); a.page=Page::Table;
        a.run(nullptr,TarotDraw); finishDeal(a);
    }});
    v.push_back({"tarot3-debug-drag", [](App& a){
        a.work=Workshop(42); assert(a.work.select(2));
        assert(a.work.active().deal(42,1)); a.page=Page::Table;
        a.run(nullptr,TarotDraw); finishDeal(a);
        a.debugMode=true;
        Bitmap tmp(1200,740,PixelFormat32bppPARGB);
        Graphics tg(&tmp);
        drawOne(a,tg,1200,740);
        for(const auto& h:a.cardHits) if(h.index==1) {
            int px=int(a.dx+h.pose.cx*a.scale), py=int(a.dy+h.pose.cy*a.scale);
            assert(a.debugPointerDown(px,py));
            assert(a.debugPointerMove(px+250,py));
            break;
        }
        assert(a.debugDrag.dragging);
    }, [](App& a,int i){
        a.debugPointerMove(int(a.dx+(i&1?620:600)*a.scale),int(a.dy+380*a.scale));
    }});
    v.push_back({"menu-hover-change",
        [](App& a){ a.page=Page::Main; },
        [](App& a,int i){
            int old=a.hot;
            a.hot=(i&1)?OpenPlay:None;
            a.hoverChanged(old,a.hot);
        }});
    v.push_back({"settings-slider-change",
        [](App& a){ a.page=Page::Settings; },
        [](App& a,int i){
            a.settingsPath.clear();
            a.setDealSpeedIndex(i%5);
        }});
    return v;
}

int main() {
    _wremove(L"settings.cfg");
    GdiplusStartupInput input;
    ULONG_PTR token;
    assert(GdiplusStartup(&token,&input,nullptr)==Ok);
    const int sizes[][2]={{1200,740},{1920,1080}};
    const int iters[]={24,12};
    std::printf("scenario,width,height,iterations,avg_ms,median_ms,p95_ms,min_ms,max_ms\n");
    for(const Scenario& sc:scenarios()) {
        for(int s=0;s<2;s++) {
            int w=sizes[s][0], h=sizes[s][1], n=iters[s];
            Bitmap image(w,h,PixelFormat32bppPARGB);
            Graphics g(&image);
            App a;
            sc.prepare(a);
            for(int i=0;i<2;i++) { if(sc.tick) sc.tick(a,i); drawOne(a,g,w,h); }
            std::vector<double> samples;
            samples.reserve(size_t(n));
            for(int i=0;i<n;i++) {
                if(sc.tick) sc.tick(a,i);
                double t0=nowMs();
                drawOne(a,g,w,h);
                double t1=nowMs();
                samples.push_back(t1-t0);
            }
            std::vector<double> sorted=samples;
            std::sort(sorted.begin(),sorted.end());
            double sum=0;
            for(double x:samples) sum+=x;
            size_t p95=std::min(sorted.size()-1,size_t(double(sorted.size()-1)*0.95+0.5));
            std::printf("%s,%d,%d,%d,%.3f,%.3f,%.3f,%.3f,%.3f\n",
                        sc.name.c_str(),w,h,n,sum/double(samples.size()),
                        sorted[sorted.size()/2],sorted[p95],sorted.front(),sorted.back());
        }
    }
    for(int s=0;s<2;s++) {
        int w=sizes[s][0], h=sizes[s][1], n=iters[s];
        for(int i=0;i<2;i++) { Bitmap warm(w,h,PixelFormat32bppPARGB); Graphics wg(&warm); wg.Clear(Color(0,0,0,0)); }
        double sum=0;
        for(int i=0;i<n;i++) {
            double t0=nowMs();
            {
                Bitmap image(w,h,PixelFormat32bppPARGB);
                Graphics g(&image);
                g.Clear(Color(0,0,0,0));
            }
            double t1=nowMs();
            sum+=t1-t0;
        }
        std::printf("buffer-alloc+clear,%d,%d,%d,%.3f,,,,\n",w,h,n,sum/double(n));
    }
    GdiplusShutdown(token);
    return 0;
}
