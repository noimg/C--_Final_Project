// Exercise the production scene and its hit map without requiring a desktop.
#include "../src/gui.cpp"
#include <iostream>
#include <cassert>
using namespace ui;
static bool closed=false;
static void CALLBACK closeTestWindow(HWND,UINT,UINT_PTR timer,DWORD) {
    KillTimer(nullptr,timer);
    HWND window=nullptr;
    EnumThreadWindows(GetCurrentThreadId(),[](HWND candidate,LPARAM out)->BOOL {
        wchar_t name[128]={};
        GetClassNameW(candidate,name,128);
        if(Text(name)!=L"CardWorkshopWindow") return TRUE;
        *reinterpret_cast<HWND*>(out)=candidate;
        return FALSE;
    },reinterpret_cast<LPARAM>(&window));
    // Only close the window owned by this test thread.
    if(window && GetWindowThreadProcessId(window,nullptr)==GetCurrentThreadId()) {
        SendMessageW(window,WM_CLOSE,0,0);
        closed=true;
    } else PostQuitMessage(1);
}
static void render(App& a,const wchar_t* file,int w=1200,int h=740) {
    Bitmap image(w,h,PixelFormat32bppARGB);
    {
        Graphics g(&image);
        if(a.page==Page::Table) {
            if(a.work.active().game().view().tarot.empty()) { Scene draw(a,g,w,h); }
            else { TarotScene draw(a,g,w,h); }
        } else { MenuScene draw(a,g,w,h); }
    }
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    assert(image.Save(file,&png,nullptr)==Ok);
}
static void click(App& a,int cmd) {
    for(auto it=a.targets.rbegin();it!=a.targets.rend();++it) {
        if(it->cmd!=cmd) continue;
        int x=int(a.dx+(it->box.x+it->box.w/2)*a.scale);
        int y=int(a.dy+(it->box.y+it->box.h/2)*a.scale);
        assert(a.locate(x,y)==cmd);
        a.run(nullptr,cmd);
        return;
    }
    assert(false && "click target not found");
}
static bool rightClickLogical(App& a,float x,float y) {
    return a.debugRightClick(int(a.dx+x*a.scale),int(a.dy+y*a.scale));
}
int main() {
    GdiplusStartupInput input;
    ULONG_PTR token;
    assert(GdiplusStartup(&token,&input,nullptr)==Ok);
    {
        App a;
        a.work=Workshop(42);
        a.page=Page::Table;
        assert(a.work.save(L"example.sav"));
        render(a,L"blackjack.png");
        assert(a.locate(370,674)==Hit && a.locate(540,674)==Stand);
        a.run(nullptr,a.locate(540,674));
        render(a,L"end.png");
        assert(a.work.active().stats().total()==1);
        a.run(nullptr,a.locate(430,35));
        assert(a.work.active().index()==1);
        render(a,L"trump.png");
        int first=a.locate(97,490);
        assert(first==a.work.active().game().view().bottom.front());
        a.run(nullptr,first);
        render(a,L"trick.png",900,600);
        assert(a.locate(342,529)==Next);
        a.run(nullptr,Next);
        render(a,L"follow.png");
        a.run(nullptr,Help);
        render(a,L"help.png");
        assert(a.locate(430,35)==None && a.locate(600,536)==Close);
        a.run(nullptr,Close);
        auto before=a.work.snapshot();
        a.run(nullptr,Deal);
        a.run(nullptr,Close);
        assert(before==a.work.snapshot());

        a.page=Page::Main;
        a.dialog=None;
        a.hot=None;
        a.scroll=0;
        const std::string trumpBefore=a.work.at(1).encode();
        render(a,L"menu.png");
        click(a,OpenExit);
        assert(a.dialog==OpenExit && a.page==Page::Main);
        render(a,L"quit.png");
        assert(a.locate(20,20)==None);
        click(a,Close);
        assert(a.dialog==None && a.page==Page::Main);
        render(a,L"menu.png");
        click(a,OpenPlay);
        assert(a.page==Page::Select && !a.historyMode);
        render(a,L"select.png");
        assert(a.targets.size()>=catalog().size());
        click(a,PickGame);
        assert(a.page==Page::Table && a.work.active().index()==0);
        render(a,L"table_from_menu.png");
        assert(a.work.at(1).encode()==trumpBefore);
        click(a,Home);
        assert(a.page==Page::Main);
        render(a,L"menu.png");
        click(a,OpenHistory);
        assert(a.page==Page::Select && a.historyMode);
        render(a,L"select_history.png");
        click(a,PickGame+1);
        assert(a.page==Page::History && a.historyGame==1 && a.work.active().index()==0);
        render(a,L"history_trump.png");
        click(a,Back);
        assert(a.page==Page::Select && a.historyMode);
        render(a,L"select_history.png");
        click(a,Back);
        assert(a.page==Page::Main);
        render(a,L"menu.png");
        click(a,OpenHistory);
        render(a,L"select_history.png");
        click(a,PickGame);
        assert(a.page==Page::History && a.historyGame==0);
        render(a,L"history.png");
        click(a,Back);
        render(a,L"select_history.png");
        click(a,Back);
        render(a,L"menu.png");
        click(a,OpenExit);
        assert(a.dialog==OpenExit);
        render(a,L"quit.png");
        click(a,Confirm);
        assert(a.exiting);
    }
    {
        App t;
        t.work=Workshop(42);
        t.page=Page::Table;
        assert(t.work.select(2));
        render(t,L"tarot-ready.png");
        click(t,TarotDraw);
        assert(t.page==Page::Table && t.work.active().index()==2);
        assert(t.work.active().game().result()==Playing);
        render(t,L"tarot-drawn.png");
        click(t,TarotReveal);
        assert(t.work.active().game().result()==Completed);
        View tv=t.work.active().game().view();
        assert(tv.tarot.size()==1 && tv.tarot[0].card>=0 && tv.tarot[0].faceUp);
        render(t,L"tarot-revealed.png");
        t.page=Page::History;
        t.historyGame=2;
        render(t,L"history_tarot.png");
        t.page=Page::Table;
        render(t,L"tarot-revealed.png");
        click(t,Deal);
        assert(t.page==Page::Table && t.work.active().index()==2);
        assert(t.work.active().game().result()==Playing);
        assert(t.work.active().game().view().tarot[0].card==-1);
        render(t,L"tarot-ready.png");
    }
    {
        App d;
        d.work=Workshop(42);
        d.page=Page::Table;
        d.debugMode=true;
        assert(d.work.select(2));
        render(d,L"tarot-ready.png");
        assert(d.cardHits.empty());
        click(d,TarotDraw);
        render(d,L"tarot-drawn.png");
        assert(d.cardHits.size()==1 && d.cardHits[0].index==0);
        CardPose startPose=d.cardHits[0].pose;
        assert(rightClickLogical(d,startPose.cx,startPose.cy));
        assert(d.debugMenu.open && d.debugMenu.index==0 && d.debugMenu.canFlip);
        render(d,L"debug-menu.png");
        click(d,DebugFlip);
        assert(d.motion.active && d.motion.type==CardMotion::Flip && d.motion.index==0);
        assert(!d.motion.fromFace && d.motion.toFace);
        d.advanceMotion(d.motion.duration*0.5f);
        assert(d.motion.active);
        render(d,L"debug-flip-mid.png");
        d.advanceMotion(d.motion.duration);
        assert(!d.motion.active);
        render(d,L"debug-flipped.png");
        assert(d.cardHits.size()==1 && d.cardHits[0].visual.faceUp);
        assert(!d.work.active().game().view().tarot[0].faceUp);

        assert(rightClickLogical(d,d.cardHits[0].pose.cx,d.cardHits[0].pose.cy));
        assert(d.debugMenu.open);
        render(d,L"debug-menu.png");
        click(d,DebugRotate);
        assert(d.motion.active && d.motion.type==CardMotion::Rotate && d.motion.index==0);
        d.advanceMotion(d.motion.duration*0.5f);
        assert(d.motion.active);
        render(d,L"debug-rotate-mid.png");
        d.advanceMotion(d.motion.duration);
        assert(!d.motion.active);
        render(d,L"debug-rotated.png");
        assert(std::fabs(d.cardHits[0].pose.rotation-90.f)<.01f);
        assert(!rightClickLogical(d,startPose.cx+100.f,startPose.cy+200.f));
        assert(!d.debugMenu.open);
        assert(rightClickLogical(d,startPose.cx,startPose.cy));
        assert(d.debugMenu.open && d.debugMenu.index==0);
        d.run(nullptr,None);
        assert(!d.debugMenu.open);
    }
    assert(SetTimer(nullptr,0,500,closeTestWindow));
    assert(ui::launch(GetModuleHandleW(nullptr),SW_HIDE,true)==0 && closed);
    GdiplusShutdown(token);
    std::cout<<"PASS  12 GUI menu, history, rendering, click regions, scaling, modal and cancellation\n";
}
