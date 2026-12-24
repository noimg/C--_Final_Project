// Exercise the production scene and its hit map without requiring a desktop.
#include "../src/gui.cpp"
#include <iostream>
#include <cassert>
#include <cstring>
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
        a.invalidateChromeCache();
        a.renderCached(g,w,h);
    }
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    assert(image.Save(file,&png,nullptr)==Ok);
}
static bool sameBitmap(Bitmap& a,Bitmap& b) {
    if(a.GetWidth()!=b.GetWidth() || a.GetHeight()!=b.GetHeight()) return false;
    Rect area(0,0,a.GetWidth(),a.GetHeight());
    BitmapData da,db;
    if(a.LockBits(&area,ImageLockModeRead,PixelFormat32bppPARGB,&da)!=Ok) return false;
    if(b.LockBits(&area,ImageLockModeRead,PixelFormat32bppPARGB,&db)!=Ok) { a.UnlockBits(&da); return false; }
    bool same=true;
    int rowBytes=a.GetWidth()*4;
    for(int y=0;same && y<int(a.GetHeight());y++) {
        const void* ra=reinterpret_cast<const BYTE*>(da.Scan0)+y*da.Stride;
        const void* rb=reinterpret_cast<const BYTE*>(db.Scan0)+y*db.Stride;
        same=std::memcmp(ra,rb,size_t(rowBytes))==0;
        if(!same) {
            const BYTE* pa=static_cast<const BYTE*>(ra),*pb=static_cast<const BYTE*>(rb);
            for(int x=0;x<rowBytes;x+=4) if(std::memcmp(pa+x,pb+x,4)!=0) {
                std::fprintf(stderr,"bitmap mismatch at (%d,%d): %08x vs %08x\n",x/4,y,
                             *reinterpret_cast<const unsigned*>(pa+x),*reinterpret_cast<const unsigned*>(pb+x));
                break;
            }
        }
    }
    a.UnlockBits(&da);
    b.UnlockBits(&db);
    return same;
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
    std::fprintf(stderr,"click target not found: %d\n",cmd);
    assert(false && "click target not found");
}
static bool rightClickLogical(App& a,float x,float y) {
    return a.debugRightClick(int(a.dx+x*a.scale),int(a.dy+y*a.scale));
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
int main() {
    _wremove(L"settings.cfg");
    GdiplusStartupInput input;
    ULONG_PTR token;
    assert(GdiplusStartup(&token,&input,nullptr)==Ok);
    {
        App a;
        a.work=Workshop(42);
        a.page=Page::Table;
        render(a,L"blackjack-wait.png");
        assert(a.work.active().game().view().awaitingDeal);
        assert(a.work.save(L"example.sav"));
        click(a,StartDeal);
        assert(a.dealMotion.active && a.dealMotion.count==4);
        a.advanceDeal(dealTotal(a)*0.4f);
        assert(a.dealMotion.active);
        render(a,L"blackjack-deal-mid.png");
        finishDeal(a);
        render(a,L"blackjack.png");
        assert(a.locate(370,674)==Hit && a.locate(540,674)==Stand);
        a.run(nullptr,a.locate(540,674));
        render(a,L"end.png");
        assert(a.work.active().stats().total()==1);
        a.run(nullptr,a.locate(430,35));
        assert(a.work.active().index()==1);
        render(a,L"trump-wait.png");
        assert(a.work.active().game().view().awaitingDeal);
        click(a,StartDeal);
        assert(a.dealMotion.active && a.dealMotion.count==17);
        a.advanceDeal(dealTotal(a)*0.4f);
        assert(a.dealMotion.active);
        render(a,L"trump-deal-mid.png");
        finishDeal(a);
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
        assert(t.dealMotion.active && t.dealMotion.count==1 && t.dealMotion.fromX==350.f);
        t.advanceDeal(t.dealMotion.duration*0.35f);
        assert(t.dealMotion.active);
        render(t,L"tarot-deal-mid.png");
        finishDeal(t);
        render(t,L"tarot-drawn.png");
        click(t,TarotReveal);
        assert(t.work.active().game().result()==Completed);
        assert(t.motion.active && t.motion.type==CardMotion::Flip && t.motion.index==0);
        t.advanceMotion(t.motion.duration);
        assert(!t.motion.active);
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
        App f;
        f.work=Workshop(42);
        f.page=Page::Table;
        assert(f.work.select(2));
        render(f,L"tarot-ready.png");
        click(f,SwitchThree);
        assert(f.work.active().mode()==1 && f.work.active().game().result()==Playing);
        View v=f.work.active().game().view();
        assert(v.tarot.size()==3 && v.tarot[0].card==-1 && v.buttons.size()==1 &&
               v.buttons[0].code==TarotDraw && v.buttons[0].label==L"抽取三张");
        render(f,L"tarot3-ready.png");
        click(f,TarotDraw);
        v=f.work.active().game().view();
        assert(v.tarot.size()==3);
        bool distinct=v.tarot[0].card>=0 && v.tarot[1].card>=0 && v.tarot[2].card>=0 &&
                      v.tarot[0].card!=v.tarot[1].card && v.tarot[0].card!=v.tarot[2].card &&
                      v.tarot[1].card!=v.tarot[2].card;
        assert(distinct);
        for(const auto& slot:v.tarot) assert(slot.card>=0 && !slot.faceUp);
        assert(v.buttons.size()==1 && v.buttons[0].code==TarotReveal && v.buttons[0].label==L"翻开下一张");
        assert(f.dealMotion.active && f.dealMotion.count==3 && f.dealMotion.stagger>0.f);
        f.advanceDeal(f.dealMotion.duration*0.35f);
        assert(f.dealMotion.active);
        render(f,L"tarot3-deal-mid.png");
        finishDeal(f);
        render(f,L"tarot3-drawn.png");
        for(int i=0;i<3;i++) {
            click(f,TarotReveal);
            assert(f.motion.active && f.motion.type==CardMotion::Flip && f.motion.index==i);
            assert(!f.motion.fromFace && f.motion.toFace && f.tarotFocus==i);
            f.advanceMotion(f.motion.duration*0.5f);
            assert(f.motion.active);
            if(i==0) render(f,L"tarot3-flip-mid.png");
            f.advanceMotion(f.motion.duration);
            assert(!f.motion.active);
            v=f.work.active().game().view();
            for(int j=0;j<3;j++) assert(v.tarot[j].faceUp==(j<=i));
            if(i<2) assert(f.work.active().game().result()==Playing);
            else assert(f.work.active().game().result()==Completed);
            render(f,i==0?L"tarot3-past.png":i==1?L"tarot3-present.png":L"tarot3-future.png");
        }
        assert(f.tarotFocus==2);
        click(f,TarotFocus);
        assert(f.tarotFocus==0);
        render(f,L"tarot3-focus-past.png");
        f.page=Page::History;
        f.historyGame=2;
        render(f,L"history_tarot3.png");
        f.page=Page::Table;
        render(f,L"tarot3-focus-past.png");
        click(f,Deal);
        assert(f.work.active().mode()==1 && f.work.active().game().result()==Playing);
        v=f.work.active().game().view();
        assert(v.tarot.size()==3 && v.tarot[0].card==-1 && v.tarot[1].card==-1 && v.tarot[2].card==-1);
        render(f,L"tarot3-ready.png");
        click(f,TarotDraw);
        finishDeal(f);
        render(f,L"tarot3-drawn.png");
        click(f,SwitchOne);
        assert(f.dialog==SwitchOne && f.work.active().mode()==1);
        render(f,L"tarot3-switch-confirm.png");
        click(f,Confirm);
        assert(f.dialog==None && f.work.active().mode()==0 && f.work.active().game().result()==Playing);
        render(f,L"tarot-ready.png");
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
        assert(d.dealMotion.active && d.dealMotion.count==1);
        finishDeal(d);
        render(d,L"tarot-drawn.png");
        assert(d.cardHits.size()==1 && d.cardHits[0].index==0);
        bool hiddenReversed=d.work.active().game().view().tarot[0].reversed;
        CardPose startPose=d.cardHits[0].pose;
        assert(rightClickLogical(d,startPose.cx,startPose.cy));
        assert(d.debugMenu.open && d.debugMenu.index==0 && d.debugMenu.canFlip);
        render(d,L"debug-menu.png");
        click(d,DebugFlip);
        assert(d.motion.active && d.motion.type==CardMotion::Flip && d.motion.index==0);
        assert(!d.motion.fromFace && d.motion.toFace);
        d.advanceMotion(d.motion.duration*0.35f);
        assert(d.motion.active);
        render(d,L"debug-flip-35.png");
        d.advanceMotion(d.motion.duration*0.15f);
        assert(d.motion.active);
        render(d,L"debug-flip-mid.png");
        d.advanceMotion(d.motion.duration*0.15f);
        assert(d.motion.active);
        render(d,L"debug-flip-65.png");
        d.advanceMotion(d.motion.duration);
        assert(!d.motion.active);
        render(d,L"debug-flipped.png");
        assert(d.cardHits.size()==1 && d.cardHits[0].visual.faceUp);
        assert(d.cardHits[0].visual.reversed==hiddenReversed);
        assert(!d.work.active().game().view().tarot[0].faceUp);

        assert(rightClickLogical(d,d.cardHits[0].pose.cx,d.cardHits[0].pose.cy));
        assert(d.debugMenu.open);
        render(d,L"debug-menu.png");
        click(d,DebugRotateCW);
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
        render(d,L"debug-menu.png");
        click(d,DebugRotateCCW);
        assert(d.motion.active && d.motion.type==CardMotion::Rotate && d.motion.index==0);
        assert(d.motion.toAngle<d.motion.fromAngle);
        d.advanceMotion(d.motion.duration);
        assert(!d.motion.active);
        render(d,L"debug-flipped.png");
        assert(std::fabs(d.cardHits[0].pose.rotation)<.01f);

        CardPose beforeDrag=d.cardHits[0].pose;
        int px=int(d.dx+beforeDrag.cx*d.scale),py=int(d.dy+beforeDrag.cy*d.scale);
        assert(d.debugPointerDown(px,py));
        assert(d.debugDrag.pressed && !d.debugDrag.dragging && d.debugDrag.index==0);
        assert(d.debugPointerMove(px+3,py+1));
        assert(!d.debugDrag.dragging);
        assert(d.debugPointerMove(px+80,py+40));
        assert(d.debugDrag.dragging);
        d.debugPointerUp(nullptr);
        assert(!d.debugDrag.pressed && !d.debugDrag.dragging);
        render(d,L"debug-dragged.png");
        assert(std::fabs(d.cardHits[0].pose.cx-(beforeDrag.cx+80.f))<.01f);
        assert(std::fabs(d.cardHits[0].pose.cy-(beforeDrag.cy+40.f))<.01f);
        assert(d.cardHits[0].visual.faceUp);
        assert(rightClickLogical(d,d.cardHits[0].pose.cx,d.cardHits[0].pose.cy));
        assert(d.debugMenu.open && d.debugMenu.index==0);
        d.run(nullptr,None);
        assert(!d.debugMenu.open);
    }
    {
        App z;
        z.work=Workshop(42);
        z.page=Page::Table;
        z.debugMode=true;
        assert(z.work.select(2));
        assert(z.work.active().deal(42,1));
        render(z,L"tarot3-ready.png");
        click(z,TarotDraw);
        finishDeal(z);
        render(z,L"tarot3-drawn.png");
        assert(z.cardHits.size()==3 && z.debugOrder.size()==3);
        assert(z.cardHits[0].index==0 && z.cardHits[1].index==1 && z.cardHits[2].index==2);

        assert(z.debugRaiseOne(0) && z.debugRaiseOne(0));
        assert(z.debugOrder[1]==2 && z.debugOrder[2]==0);
        render(z,L"tarot3-drawn.png");
        assert(z.cardHits.back().index==0);
        assert(z.debugLowerOne(0));
        assert(z.debugOrder[1]==0 && z.debugOrder[2]==2);
        render(z,L"tarot3-drawn.png");
        assert(z.cardHits.back().index==2);

        assert(z.debugPointerDown(int(z.dx+350*z.scale),int(z.dy+380*z.scale)));
        assert(z.debugPointerMove(int(z.dx+600*z.scale),int(z.dy+380*z.scale)));
        assert(z.debugDrag.dragging);
        z.debugPointerUp(nullptr);
        render(z,L"debug-dragged.png");
        assert(z.debugOrder[2]==1 && z.cardHits.back().index==1);
        assert(std::fabs(z.cardHits.back().pose.cx-600.f)<.01f);

        assert(rightClickLogical(z,600.f,380.f));
        assert(z.debugMenu.open && z.debugMenu.index==1);
        render(z,L"debug-menu.png");
        click(z,DebugLayerDown);
        render(z,L"tarot3-drawn.png");
        assert(z.debugOrder[2]==2 && z.cardHits.back().index==2);

        assert(rightClickLogical(z,660.f,380.f));
        assert(z.debugMenu.open && z.debugMenu.index==1);
        render(z,L"debug-menu.png");
        click(z,DebugLayerUp);
        render(z,L"debug-dragged.png");
        assert(z.debugOrder[2]==1 && z.cardHits.back().index==1);
    }
    {
        // Dropping a dragged card onto another card inserts it directly above
        // that target (adjacent in debugOrder), not at the global top.
        App z;
        z.work=Workshop(42);
        z.page=Page::Table;
        z.debugMode=true;
        assert(z.work.select(2));
        assert(z.work.active().deal(42,1));
        z.run(nullptr,TarotDraw);
        finishDeal(z);
        render(z,L"tarot3-drawn.png");
        assert(z.debugOrder.size()==3 && z.debugOrder[0]==0 && z.debugOrder[1]==1 && z.debugOrder[2]==2);
        assert(z.debugPointerDown(int(z.dx+540*z.scale),int(z.dy+380*z.scale)));
        assert(z.debugDrag.index==2);
        assert(z.debugPointerMove(int(z.dx+160*z.scale),int(z.dy+380*z.scale)));
        assert(z.debugDrag.dragging);
        assert(z.debugOrder[0]==0 && z.debugOrder[1]==1 && z.debugOrder[2]==2);
        render(z,L"debug-insert-drag.png");
        assert(z.cardHits.back().index==2);
        z.debugPointerUp(nullptr);
        assert(!z.debugDrag.dragging);
        assert(z.debugOrder[0]==0 && z.debugOrder[1]==2 && z.debugOrder[2]==1);
        render(z,L"debug-insert-drop.png");
        assert(z.cardHits[0].index==0 && z.cardHits[1].index==2 && z.cardHits[2].index==1);
        for(const auto& h:z.cardHits) if(h.index==2) assert(std::fabs(h.pose.cx-160.f)<.01f);

        // One "lower one layer" now puts the dragged card directly below the
        // target card; the two are adjacent in the new order.
        assert(rightClickLogical(z,160.f,380.f));
        assert(z.debugMenu.open && z.debugMenu.index==2);
        render(z,L"debug-menu.png");
        click(z,DebugLayerDown);
        render(z,L"tarot3-drawn.png");
        assert(z.debugOrder[0]==2 && z.debugOrder[1]==0 && z.debugOrder[2]==1);
        assert(z.cardHits[0].index==2 && z.cardHits[1].index==0 && z.cardHits[2].index==1);

        // Explicit top / bottom commands.
        assert(rightClickLogical(z,160.f,380.f));
        assert(z.debugMenu.open && z.debugMenu.index==0);
        render(z,L"debug-menu.png");
        click(z,DebugBringTop);
        render(z,L"tarot3-drawn.png");
        assert(z.debugOrder[0]==2 && z.debugOrder[1]==1 && z.debugOrder[2]==0);
        assert(z.cardHits.back().index==0);
        assert(rightClickLogical(z,160.f,380.f));
        assert(z.debugMenu.open && z.debugMenu.index==0);
        render(z,L"debug-menu.png");
        click(z,DebugSendBottom);
        render(z,L"tarot3-drawn.png");
        assert(z.debugOrder[0]==0 && z.debugOrder[1]==2 && z.debugOrder[2]==1);
        assert(z.cardHits.front().index==0);
    }
    {
        // Dropping on empty table still brings the dragged card to the top;
        // cancelling a drag leaves debugOrder untouched.
        App z;
        z.work=Workshop(42);
        z.page=Page::Table;
        z.debugMode=true;
        assert(z.work.select(2));
        assert(z.work.active().deal(42,1));
        z.run(nullptr,TarotDraw);
        finishDeal(z);
        render(z,L"tarot3-drawn.png");
        assert(z.debugPointerDown(int(z.dx+160*z.scale),int(z.dy+380*z.scale)));
        assert(z.debugPointerMove(int(z.dx+850*z.scale),int(z.dy+300*z.scale)));
        assert(z.debugDrag.dragging);
        z.debugPointerUp(nullptr);
        assert(z.debugOrder[0]==1 && z.debugOrder[1]==2 && z.debugOrder[2]==0);
        render(z,L"debug-insert-drop.png");
        assert(z.cardHits.back().index==0);
        assert(std::fabs(z.cardHits.back().pose.cx-850.f)<.01f);

        App z2;
        z2.work=Workshop(42);
        z2.page=Page::Table;
        z2.debugMode=true;
        assert(z2.work.select(2));
        assert(z2.work.active().deal(42,1));
        z2.run(nullptr,TarotDraw);
        finishDeal(z2);
        render(z2,L"tarot3-drawn.png");
        assert(z2.debugPointerDown(int(z2.dx+350*z2.scale),int(z2.dy+380*z2.scale)));
        assert(z2.debugPointerMove(int(z2.dx+850*z2.scale),int(z2.dy+300*z2.scale)));
        assert(z2.debugDrag.dragging);
        z2.debugCancelDrag();
        assert(!z2.debugDrag.dragging && !z2.staticFrameValid);
        render(z2,L"tarot3-drawn.png");
        assert(z2.debugOrder[0]==0 && z2.debugOrder[1]==1 && z2.debugOrder[2]==2);
        for(const auto& h:z2.cardHits) if(h.index==1) assert(std::fabs(h.pose.cx-350.f)<.01f);
    }
    {
        App c;
        c.work=Workshop(42);
        c.page=Page::Main;
        c.invalidateChromeCache();
        Bitmap b1(1200,740,PixelFormat32bppPARGB);
        Graphics g1(&b1);
        assert(c.renderCached(g1,1200,740));
        assert(c.staticFrameValid && c.staticFrameW==1200 && c.staticFrameH==740);
        assert(c.worldFullW==1200 && c.worldFullH==740 && c.targets.size()>0);
        size_t menuTargets=c.targets.size(),menuHits=c.cardHits.size();
        Bitmap b2(1200,740,PixelFormat32bppPARGB);
        Graphics g2(&b2);
        assert(c.renderCached(g2,1200,740));
        assert(c.staticFrameValid && c.targets.size()==menuTargets && c.cardHits.size()==menuHits);
        Bitmap b3(900,600,PixelFormat32bppPARGB);
        Graphics g3(&b3);
        assert(c.renderCached(g3,900,600));
        assert(c.staticFrameValid && c.staticFrameW==900 && c.staticFrameH==600);
        assert(c.worldFullW==900 && c.worldFullH==600);
        c.work=Workshop(42);
        c.work.select(0);
        c.page=Page::Table;
        c.invalidateChromeCache();
        c.run(nullptr,StartDeal);
        assert(c.dealMotion.active);
        Bitmap b4(1200,740,PixelFormat32bppPARGB);
        Graphics g4(&b4);
        assert(c.renderCached(g4,1200,740));
        assert(c.chromeFrameValid && c.chromeFrameW==1200 && c.chromeFrameH==740);
        assert(c.worldTableW==1200 && c.worldTableH==740 && c.chromeCards.size()==8);
        size_t animTargets=c.targets.size(),animCards=c.chromeCards.size();
        c.advanceDeal(100.f);
        assert(c.dealMotion.active);
        Bitmap b5(1200,740,PixelFormat32bppPARGB);
        Graphics g5(&b5);
        assert(c.renderCached(g5,1200,740));
        assert(c.chromeFrameValid && c.chromeCards.size()==animCards && c.targets.size()==animTargets);
        double t0=c.dealMotion.lastTick;
        float before=c.dealMotion.elapsed;
        c.tickAnimations(t0+10.0);
        assert(c.dealMotion.elapsed>before+5.f && c.dealMotion.elapsed<before+15.f);
        c.resyncAnimationClock(t0+1000.0);
        c.tickAnimations(t0+1010.0);
        assert(c.dealMotion.active && c.dealMotion.elapsed<before+25.f);
        c.tickAnimations(t0+1010.0+100000.0);
        assert(!c.animationActive() && !c.chromeFrameValid);
    }
    {
        // A window-size change must drop old-size caches and pending patches so
        // the next paint rebuilds the entire client area for the new size.
        App rz;
        rz.work=Workshop(42);
        rz.work.select(0);
        rz.page=Page::Table;
        rz.invalidateChromeCache();
        rz.backBuffer.reset(new Bitmap(1200,740,PixelFormat32bppPARGB));
        rz.backBufferW=1200; rz.backBufferH=740;
        rz.hoverPatchPending=true; rz.staticFrameHot=Save;
        Bitmap rz1(1200,740,PixelFormat32bppPARGB);
        Graphics rzg1(&rz1);
        assert(rz.renderCached(rzg1,1200,740));
        assert(rz.staticFrameValid && rz.worldTableW==1200 && rz.worldTableH==740);
        rz.handleResize();
        assert(!rz.staticFrameValid && !rz.chromeFrameValid);
        assert(rz.staticFrame==nullptr && rz.chromeFrame==nullptr && rz.backBuffer==nullptr);
        assert(rz.backBufferW==0 && rz.backBufferH==0 && rz.staticFrameW==0 && rz.staticFrameH==0);
        assert(!rz.hoverPatchPending && !rz.dragPatchPending && !rz.settingsDealPatch && !rz.settingsFlipPatch);
        assert(rz.cardHits.empty() && rz.targets.empty() && rz.staticFrameHot==None);
        assert(rz.worldTableW==1200 && rz.worldTableH==740);
        Bitmap rz2(1600,900,PixelFormat32bppPARGB);
        Graphics rzg2(&rz2);
        assert(rz.renderCached(rzg2,1600,900));
        assert(rz.staticFrameValid && rz.staticFrameW==1600 && rz.staticFrameH==900);
        assert(rz.worldTableW==1600 && rz.worldTableH==900);
        assert(rz.renderCached(rzg1,1200,740));
        assert(rz.staticFrameValid && rz.staticFrameW==1200 && rz.staticFrameH==740);
        assert(rz.worldTableW==1200 && rz.worldTableH==740);
        rz.openFrameLog(L"frame-test.csv");
        rz.writeFrameLog(1000.0,16.7,2.0,1.5,0.4,12.0,0.2,16.8,1200,740);
        rz.closeFrameLog();
        FILE* fr=_wfopen(L"frame-test.csv",L"rb");
        assert(fr!=nullptr);
        char logBuf[512]={};
        size_t got=std::fread(logBuf,1,sizeof(logBuf)-1,fr);
        std::fclose(fr);
        assert(got>0);
        std::string logText(logBuf,got);
        assert(logText.find("frame,qpc_ms,tick_dt_ms,update_ms,paint_ms,present_ms,flush_ms")!=std::string::npos);
        assert(logText.find("\n1,1000.000,16.700,2.000,1.500,0.400,12.000,0.200,16.800,1200,740")!=std::string::npos);
        _wremove(L"frame-test.csv");
    }
    {
        // Hover changes are patched only in the old/new target regions.
        App h;
        h.work=Workshop(42);
        h.page=Page::Main;
        h.invalidateChromeCache();
        Bitmap hb1(1200,740,PixelFormat32bppPARGB);
        Graphics hg1(&hb1);
        assert(h.renderCached(hg1,1200,740));
        int oldHot=h.hot;
        h.hot=OpenPlay;
        h.hoverChanged(oldHot,h.hot);
        assert(h.hoverPatchPending);
        Bitmap hb2(1200,740,PixelFormat32bppPARGB);
        Graphics hg2(&hb2);
        assert(h.renderCached(hg2,1200,740));
        assert(!h.hoverPatchPending && h.staticFrameHot==OpenPlay);
        h.invalidateChromeCache();
        Bitmap hb3(1200,740,PixelFormat32bppPARGB);
        Graphics hg3(&hb3);
        assert(h.renderCached(hg3,1200,740));
        assert(sameBitmap(hb2,hb3));
        oldHot=h.hot;
        h.hot=None;
        h.hoverChanged(oldHot,h.hot);
        Bitmap hb4(1200,740,PixelFormat32bppPARGB);
        Graphics hg4(&hb4);
        assert(h.renderCached(hg4,1200,740));
        h.invalidateChromeCache();
        Bitmap hb5(1200,740,PixelFormat32bppPARGB);
        Graphics hg5(&hb5);
        assert(h.renderCached(hg5,1200,740));
        assert(sameBitmap(hb4,hb5));

        // Overlapping dirty rectangles must form a true union, not an
        // even-odd clipped hole.
        App clipTest;
        Bitmap clipLayer(400,400,PixelFormat32bppPARGB);
        {
            Graphics cg(&clipLayer);
            SolidBrush black(Color(255,0,0,0));
            cg.FillRectangle(&black,0,0,400,400);
            clipTest.patchActive=true;
            clipTest.patchBoxes={{50,50,100,100},{100,100,100,100}};
            clipTest.applyPatchClip(cg);
            SolidBrush white(Color(255,255,255,255));
            cg.FillRectangle(&white,0,0,400,400);
            clipTest.patchActive=false;
            clipTest.patchBoxes.clear();
        }
        Color cp;
        assert(clipLayer.GetPixel(40,40,&cp)==Ok && cp.GetR()==0);
        assert(clipLayer.GetPixel(60,60,&cp)==Ok && cp.GetR()==255);
        assert(clipLayer.GetPixel(120,120,&cp)==Ok && cp.GetR()==255);
        assert(clipLayer.GetPixel(170,170,&cp)==Ok && cp.GetR()==255);
        assert(clipLayer.GetPixel(260,260,&cp)==Ok && cp.GetR()==0);

        // Moving the hover directly between adjacent hand cards produces two
        // overlapping expanded target boxes. The patched frame must match a
        // fresh full frame pixel for pixel in both directions.
        App tr;
        tr.work=Workshop(42);
        tr.page=Page::Table;
        assert(tr.work.select(1));
        render(tr,L"trump-debug-hover-base.png");
        click(tr,StartDeal);
        finishDeal(tr);
        render(tr,L"trump-debug-hover-base.png");
        View tv=tr.work.active().game().view();
        assert(tv.bottom.size()==8 && tv.canPlay.size()==8);
        for(bool playable:tv.canPlay) assert(playable);
        int cardA=tv.bottom[0], cardB=tv.bottom[1];
        auto hasTarget=[&](int cmd) {
            for(const auto& t:tr.staticTargets) if(t.cmd==cmd) return true;
            return false;
        };
        assert(hasTarget(cardA) && hasTarget(cardB));
        int oldTrumpHot=tr.hot;
        tr.hot=cardA;
        tr.hoverChanged(oldTrumpHot,cardA);
        Bitmap pa(1200,740,PixelFormat32bppPARGB);
        Graphics pga(&pa);
        assert(tr.renderCached(pga,1200,740));
        tr.invalidateChromeCache();
        Bitmap fa(1200,740,PixelFormat32bppPARGB);
        Graphics fga(&fa);
        assert(tr.renderCached(fga,1200,740));
        assert(sameBitmap(pa,fa));
        tr.hot=cardB;
        tr.hoverChanged(cardA,cardB);
        Bitmap pb(1200,740,PixelFormat32bppPARGB);
        Graphics pgb(&pb);
        assert(tr.renderCached(pgb,1200,740));
        tr.invalidateChromeCache();
        Bitmap fb(1200,740,PixelFormat32bppPARGB);
        Graphics fgb(&fb);
        assert(tr.renderCached(fgb,1200,740));
        assert(sameBitmap(pb,fb));

        // Settings slider changes only patch the track and current-value regions.
        App st;
        st.work=Workshop(42);
        st.page=Page::Settings;
        st.settingsPath.clear();
        st.invalidateChromeCache();
        Bitmap sb1(1200,740,PixelFormat32bppPARGB);
        Graphics sg1(&sb1);
        assert(st.renderCached(sg1,1200,740));
        st.setDealSpeedIndex(3);
        assert(st.settingsDealPatch);
        Bitmap sb2(1200,740,PixelFormat32bppPARGB);
        Graphics sg2(&sb2);
        assert(st.renderCached(sg2,1200,740));
        assert(!st.settingsDealPatch);
        st.setFlipSpeedIndex(1);
        assert(st.settingsFlipPatch);
        Bitmap sb3(1200,740,PixelFormat32bppPARGB);
        Graphics sg3(&sb3);
        assert(st.renderCached(sg3,1200,740));
        assert(!st.settingsFlipPatch);
        st.invalidateChromeCache();
        Bitmap sb4(1200,740,PixelFormat32bppPARGB);
        Graphics sg4(&sb4);
        assert(st.renderCached(sg4,1200,740));
        assert(sameBitmap(sb3,sb4));

        // Debug drag patches the dragged card's old/new bounds each frame.
        App d;
        d.work=Workshop(42);
        assert(d.work.select(2));
        assert(d.work.active().deal(42,1));
        d.page=Page::Table;
        d.debugMode=true;
        d.run(nullptr,TarotDraw);
        finishDeal(d);
        d.invalidateChromeCache();
        Bitmap db0(1200,740,PixelFormat32bppPARGB);
        Graphics dg0(&db0);
        assert(d.renderCached(dg0,1200,740));
        assert(d.cardHits.size()==3);
        CardPose p1;
        for(const auto& ch:d.cardHits) if(ch.index==1) { p1=ch.pose; break; }
        int px=int(d.dx+p1.cx*d.scale),py=int(d.dy+p1.cy*d.scale);
        assert(d.debugPointerDown(px,py));
        assert(d.debugPointerMove(px+80,py+30));
        assert(d.debugDrag.dragging && d.dragPatchPending);
        Bitmap db1(1200,740,PixelFormat32bppPARGB);
        Graphics dg1(&db1);
        assert(d.renderCached(dg1,1200,740));
        assert(!d.dragPatchPending);
        assert(d.cardHits.size()==3);
        for(const auto& ch:d.cardHits) if(ch.index==1) {
            assert(std::fabs(ch.pose.cx-(p1.cx+80.f))<.01f);
            assert(std::fabs(ch.pose.cy-(p1.cy+30.f))<.01f);
        }
        d.debugPointerUp(nullptr);
        assert(!d.debugDrag.dragging && !d.staticFrameValid);
        Bitmap db2(1200,740,PixelFormat32bppPARGB);
        Graphics dg2(&db2);
        assert(d.renderCached(dg2,1200,740));
        assert(d.staticFrameValid);
        d.invalidateChromeCache();
        Bitmap db3(1200,740,PixelFormat32bppPARGB);
        Graphics dg3(&db3);
        assert(d.renderCached(dg3,1200,740));
        assert(sameBitmap(db2,db3));
    }
    {
        // Debug mode can flip real hidden poker cards while normal views and
        // save/replay state stay masked.
        App b;
        b.work=Workshop(42);
        b.page=Page::Table;
        b.debugMode=true;
        render(b,L"debug-hidden-blackjack-wait.png");
        click(b,StartDeal);
        finishDeal(b);
        View normal=b.work.active().game().view();
        View debug=b.work.active().game().debugView();
        assert(normal.top.size()==2 && normal.top[1]==-1 && normal.debugTopIds.empty());
        assert(debug.top.size()==2 && debug.debugTopIds.size()==2);
        assert(debug.debugTopIds[0]==-1 && debug.debugTopIds[1]>=0);
        const std::string saved=b.work.active().encode();
        const int hiddenId=debug.debugTopIds[1];
        render(b,L"debug-hidden-blackjack-before.png");
        int hiddenIndex=-1;
        CardPose hiddenPose{};
        int hiddenCount=0;
        for(const auto& h:b.cardHits) if(h.visual.id==hiddenId) {
            ++hiddenCount;
            hiddenIndex=h.index;
            hiddenPose=h.pose;
            assert(h.visual.kind==CardKind::Poker && !h.visual.faceUp);
        }
        assert(hiddenCount==1 && hiddenIndex>=0);
        assert(rightClickLogical(b,hiddenPose.cx,hiddenPose.cy));
        assert(b.debugMenu.open && b.debugMenu.index==hiddenIndex && b.debugMenu.canFlip);
        render(b,L"debug-hidden-blackjack-menu.png");
        click(b,DebugFlip);
        assert(b.motion.active && b.motion.type==CardMotion::Flip && b.motion.index==hiddenIndex);
        b.advanceMotion(b.motion.duration);
        assert(!b.motion.active);
        render(b,L"debug-hidden-blackjack-flipped.png");
        bool revealed=false;
        for(const auto& h:b.cardHits) if(h.index==hiddenIndex) {
            revealed=true;
            assert(h.visual.kind==CardKind::Poker && h.visual.id==hiddenId && h.visual.faceUp);
        }
        assert(revealed);
        assert(b.work.active().game().view().top[1]==-1);
        assert(b.work.active().game().view().debugTopIds.empty());
        assert(b.work.active().encode()==saved);
        CardPose flippedPose{};
        for(const auto& h:b.cardHits) if(h.index==hiddenIndex) flippedPose=h.pose;
        assert(rightClickLogical(b,flippedPose.cx,flippedPose.cy));
        assert(b.debugMenu.open && b.debugMenu.canFlip);
        render(b,L"debug-hidden-blackjack-menu.png");
        click(b,DebugFlip);
        assert(b.motion.active);
        b.advanceMotion(b.motion.duration);
        render(b,L"debug-hidden-blackjack.png");
        bool folded=false;
        for(const auto& h:b.cardHits) if(h.index==hiddenIndex) {
            folded=true;
            assert(h.visual.id==hiddenId && !h.visual.faceUp);
        }
        assert(folded && b.work.active().encode()==saved);
        // Cards that have no real identity (only decorative backs) stay
        // unflippable; the old guard must still reject them.
        const CardHit* back=nullptr;
        for(const auto& h:b.cardHits)
            if(h.visual.kind==CardKind::Poker && h.visual.id<0) { back=&h; break; }
        assert(back!=nullptr);
        CardPose backPose=back->pose;
        assert(rightClickLogical(b,backPose.cx,backPose.cy));
        assert(b.debugMenu.open && !b.debugMenu.canFlip);
        b.run(nullptr,None);
        assert(!b.debugMenu.open);
        assert(b.work.active().game().view().top[1]==-1);

        App t;
        t.work=Workshop(42);
        t.page=Page::Table;
        t.debugMode=true;
        assert(t.work.select(1));
        render(t,L"debug-hidden-trump-wait.png");
        click(t,StartDeal);
        finishDeal(t);
        View tnormal=t.work.active().game().view();
        View tdebug=t.work.active().game().debugView();
        assert(tnormal.top.size()==8 && tdebug.debugTopIds.size()==8);
        for(size_t i=0;i<8;i++) assert(tnormal.top[i]==-1 && tdebug.debugTopIds[i]>=0);
        const std::string tSaved=t.work.active().encode();
        render(t,L"debug-hidden-trump-before.png");
        int cpuIndex=-1, cpuFound=0;
        CardPose cpuPose{};
        for(const auto& h:t.cardHits) {
            int id=h.visual.id;
            for(int hidden:tdebug.debugTopIds) if(id==hidden) {
                ++cpuFound;
                assert(h.visual.kind==CardKind::Poker && !h.visual.faceUp);
                if(cpuIndex<0) { cpuIndex=h.index; cpuPose=h.pose; }
            }
        }
        assert(cpuFound==8 && cpuIndex>=0);
        int chosenId=-1;
        for(const auto& h:t.cardHits) if(h.index==cpuIndex) chosenId=h.visual.id;
        assert(chosenId>=0 && rightClickLogical(t,cpuPose.cx,cpuPose.cy));
        assert(t.debugMenu.open && t.debugMenu.index==cpuIndex && t.debugMenu.canFlip);
        render(t,L"debug-hidden-trump-menu.png");
        click(t,DebugFlip);
        assert(t.motion.active && t.motion.type==CardMotion::Flip && t.motion.index==cpuIndex);
        t.advanceMotion(t.motion.duration);
        assert(!t.motion.active);
        render(t,L"debug-hidden-trump-flipped.png");
        int up=0, stillHidden=0;
        for(const auto& h:t.cardHits) {
            if(h.visual.id==chosenId) {
                assert(h.index==cpuIndex && h.visual.faceUp);
                ++up;
            }
            for(int hidden:tdebug.debugTopIds)
                if(h.visual.id==hidden && h.index!=cpuIndex) {
                    assert(!h.visual.faceUp);
                    ++stillHidden;
                }
        }
        assert(up==1 && stillHidden==7);
        assert(t.work.active().game().view().top==tnormal.top);
        assert(t.work.active().game().view().debugTopIds.empty());
        assert(t.work.active().encode()==tSaved);
    }
    {
        App s;
        s.page=Page::Main;
        render(s,L"menu.png");
        assert(s.speed.deal==2 && s.speed.flip==2 && !s.speed.reduceMotion);
        click(s,OpenSettings);
        assert(s.page==Page::Settings);
        render(s,L"settings.png");

        int dealY=int(s.dy+252*s.scale);
        assert(s.settingsPointerDown(int(s.dx+880*s.scale),dealY));
        assert(s.settingsDrag==1 && s.speed.deal==4);
        s.settingsPointerMove(int(s.dx),dealY);
        assert(s.speed.deal==0);
        s.settingsPointerMove(int(s.dx+700*s.scale),dealY);
        assert(s.speed.deal==2);
        assert(s.settingsSavePending);
        assert(GetFileAttributesW(L"settings.cfg")==INVALID_FILE_ATTRIBUTES);
        s.settingsPointerUp();
        assert(s.settingsDrag==0);
        assert(!s.settingsSavePending);
        assert(GetFileAttributesW(L"settings.cfg")!=INVALID_FILE_ATTRIBUTES);

        int flipY=int(s.dy+352*s.scale);
        assert(s.settingsPointerDown(int(s.dx+520*s.scale),flipY));
        assert(s.settingsDrag==2 && s.speed.flip==0);
        s.settingsPointerMove(int(s.dx+880*s.scale),flipY);
        assert(s.speed.flip==4);
        s.settingsPointerUp();
        App persisted;
        assert(persisted.speed.deal==2 && persisted.speed.flip==4 && !persisted.speed.reduceMotion);

        s.setDealSpeedIndex(0);
        s.setFlipSpeedIndex(0);
        s.work=Workshop(42);
        s.page=Page::Table;
        render(s,L"blackjack-wait.png");
        click(s,StartDeal);
        assert(s.dealMotion.active && s.dealMotion.count==4);
        assert(std::fabs(s.dealMotion.duration-340.f*0.80f)<.01f);
        assert(std::fabs(s.dealMotion.stagger-95.f*0.80f)<.01f);
        assert(std::fabs(s.dealMotion.flipDuration-350.f)<.01f);
        finishDeal(s);

        s.setReduceMotion(true);
        s.work=Workshop(42);
        render(s,L"blackjack-wait.png");
        click(s,StartDeal);
        assert(!s.dealMotion.active && !s.work.active().game().view().awaitingDeal);
        assert(s.work.active().game().view().top.size()==2);
        s.work.select(2);
        render(s,L"tarot-ready.png");
        click(s,TarotDraw);
        assert(!s.dealMotion.active);
        render(s,L"tarot-drawn.png");
        click(s,TarotReveal);
        assert(!s.motion.active && s.work.active().game().result()==Completed);
        render(s,L"tarot-revealed.png");

        s.work=Workshop(42);
        s.work.select(2);
        s.debugMode=true;
        render(s,L"tarot-ready.png");
        click(s,TarotDraw);
        assert(!s.dealMotion.active);
        render(s,L"tarot-drawn.png");
        CardPose pose=s.cardHits[0].pose;
        assert(rightClickLogical(s,pose.cx,pose.cy));
        render(s,L"debug-menu.png");
        click(s,DebugFlip);
        assert(s.motion.active && s.motion.type==CardMotion::Flip && !s.dealMotion.active);
        assert(std::fabs(s.motion.duration-350.f)<.01f);
        s.advanceMotion(s.motion.duration);
        assert(!s.motion.active);

        s.setReduceMotion(false);
        s.setDealSpeedIndex(2);
        s.setFlipSpeedIndex(2);
        s.flushSettings();
        App restored;
        assert(restored.speed.deal==2 && restored.speed.flip==2 && !restored.speed.reduceMotion);
        _wremove(L"settings.cfg");
    }
    assert(SetTimer(nullptr,0,500,closeTestWindow));
    assert(ui::launch(GetModuleHandleW(nullptr),SW_HIDE,true)==0 && closed);
    GdiplusShutdown(token);
    std::cout<<"PASS  12 GUI menu, history, rendering, click regions, scaling, modal and cancellation\n";
}
