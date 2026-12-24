#include "paint.h"
#include <windowsx.h>
#include <random>
#include <map>
#include <cstdio>
namespace ui {
struct CardSpeedSettings {
    int deal=2;           // 0.80x / 0.90x / 1.00x / 1.10x / 1.25x
    int flip=2;           // 350 / 425 / 500 / 575 / 650 ms
    bool reduceMotion=false;
};
static const float kDealSpeedScale[5]={0.80f,0.90f,1.00f,1.10f,1.25f};
static const int kFlipSpeedMs[5]={350,425,500,575,650};
static double monotonicMs() {
    LARGE_INTEGER f,t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return double(t.QuadPart)*1000.0/double(f.QuadPart);
}
enum Cmd {
    None=-1,Save=100,Load,Help,Deal,Close,Confirm,Home,Back,
    OpenPlay,OpenHistory,OpenExit,Tab=200,PickGame=300,DebugFlip=400,DebugRotateCW,DebugRotateCCW,
    SwitchOne=410,SwitchThree=411,TarotFocus=420,OpenSettings=430,ToggleReduceMotion=431,ResetSettings=432,
    DebugLayerUp=440,DebugLayerDown=441,DebugBringTop=442,DebugSendBottom=443
};
enum class Page { Main,Select,History,Table,Settings };
struct Target { Box box; int cmd; };
struct CardHit { int index; CardVisual visual; CardPose pose; };
struct CardRequest { CardVisual visual; CardPose pose; int dealOrder; };
struct DebugOverride { bool flipped=false; float rotation=0; float dx=0,dy=0; };
struct CardMotion {
    enum Type { Flip,Rotate };
    Type type=Flip;
    bool active=false;
    int index=-1;
    bool fromFace=false,toFace=false;
    float fromAngle=0,toAngle=0;
    float elapsed=0,duration=1;
    double lastTick=0;
};
struct DealMotion {
    bool active=false;
    float elapsed=0,duration=340.f,stagger=95.f;
    float flipDuration=500.f;
    int count=0;
    int revealThrough=-1;
    float fromX=100,fromY=337,fromScale=.86f,fromRotation=-4.f;
    double lastTick=0;
};
struct DebugMenuState { bool open=false; int index=-1; float x=0,y=0; bool canFlip=false; };
struct DebugDrag {
    bool pressed=false,dragging=false;
    int index=-1,pendingCommand=None;
    float startLX=0,startLY=0,lastLX=0,lastLY=0,grabX=0,grabY=0,baseCx=0,baseCy=0,halfW=0,halfH=0;
    float oldDx=0,oldDy=0;
};
static std::string trimSetting(const std::string& s) {
    size_t a=0,b=s.size();
    while(a<b && (s[a]==' ' || s[a]=='\t' || s[a]=='\r' || s[a]=='\n')) ++a;
    while(b>a && (s[b-1]==' ' || s[b-1]=='\t' || s[b-1]=='\r' || s[b-1]=='\n')) --b;
    return s.substr(a,b-a);
}
static bool parseIntSetting(const std::string& s,int& out) {
    if(s.empty()) return false;
    size_t i=0;
    bool neg=false;
    if(s[0]=='+' || s[0]=='-') { neg=s[0]=='-'; i=1; }
    if(i>=s.size()) return false;
    long long v=0;
    for(;i<s.size();++i) {
        if(s[i]<'0' || s[i]>'9') return false;
        v=v*10+(s[i]-'0');
        if(v>1000000) return false;
    }
    out=int(neg?-v:v);
    return true;
}
static void applySettingLine(CardSpeedSettings& speed,const std::string& raw) {
    std::string line=trimSetting(raw);
    if(line.empty()) return;
    size_t eq=line.find('=');
    if(eq==std::string::npos) return;
    std::string key=trimSetting(line.substr(0,eq));
    std::string value=trimSetting(line.substr(eq+1));
    int n=0;
    if(!parseIntSetting(value,n)) return;
    if(key=="deal") { if(n>=0 && n<5) speed.deal=n; }
    else if(key=="flip") { if(n>=0 && n<5) speed.flip=n; }
    else if(key=="reduce") { if(n==0 || n==1) speed.reduceMotion=(n==1); }
}
static int sliderIndexFromX(float x,const Box& track) {
    if(track.w<=0) return 0;
    int index=int(std::floor(((x-track.x)/track.w)*4.f+0.5f));
    return std::max(0,std::min(4,index));
}
static Box unionBox(Box a,Box b) {
    float x0=std::min(a.x,b.x),y0=std::min(a.y,b.y);
    float x1=std::max(a.x+a.w,b.x+b.w),y1=std::max(a.y+a.h,b.y+b.h);
    return {x0,y0,x1-x0,y1-y0};
}
static Box cardDirtyBounds(CardKind kind,const CardPose& p) {
    float w=kind==CardKind::Poker?106.f:250.f,h=kind==CardKind::Poker?148.f:430.f;
    float sx=p.scale*std::max(.001f,std::fabs(p.squashX)),sy=p.scale;
    float a=p.rotation*3.14159265f/180.f;
    float c=std::fabs(std::cos(a)),s=std::fabs(std::sin(a));
    float bw=(c*w*sx+s*h*sy)*(1.f+.035f*std::max(0.f,std::min(1.f,p.lift)));
    float bh=(s*w*sx+c*h*sy)*(1.f+.035f*std::max(0.f,std::min(1.f,p.lift)));
    float shiftY=-7.f*p.scale*std::max(0.f,std::min(1.f,p.lift));
    float margin=12.f*p.scale+4.f;
    return {p.cx-bw*.5f-margin,p.cy+shiftY-bh*.5f-margin,bw+margin*2.f,bh+margin*2.f};
}
struct App {
    std::mt19937 rng;
    Workshop work;
    Text file,toast;
    CardSpeedSettings speed;
    Text settingsPath;
    bool settingsSavePending=false;
    int settingsDrag=0;
    int hot=None,dialog=None,scroll=0;
    int tarotFocus=-1;
    Page page=Page::Main;
    bool historyMode=false,exiting=false;
    size_t historyGame=0;
    std::vector<Target> targets;
    bool debugMode=false;
    std::vector<CardHit> cardHits;
    int cardSequence=0;
    std::map<int,DebugOverride> debugOverrides;
    std::vector<int> debugOrder;
    DebugMenuState debugMenu;
    DebugDrag debugDrag;
    CardMotion motion;
    DealMotion dealMotion;
    float scale=1,dx=0,dy=0;
    std::unique_ptr<Bitmap> felt;
    std::unique_ptr<Bitmap> worldTable,worldFull;
    int worldTableW=0,worldTableH=0,worldFullW=0,worldFullH=0;
    CardArtCache cardSprites;
    bool captureChrome=false;
    std::vector<CardRequest> capturedCards;
    bool staticFrameValid=false,chromeFrameValid=false;
    int staticFrameW=0,staticFrameH=0,chromeFrameW=0,chromeFrameH=0;
    std::unique_ptr<Bitmap> staticFrame,chromeFrame;
    std::vector<Target> staticTargets,chromeTargets;
    std::vector<CardHit> staticHits;
    std::vector<CardRequest> chromeCards;
    std::unique_ptr<Bitmap> backBuffer;
    int backBufferW=0,backBufferH=0;
    int staticFrameHot=None;
    bool hoverPatchPending=false,settingsDealPatch=false,settingsFlipPatch=false,dragPatchPending=false;
    Box dragPatchBox={0,0,0,0};
    bool patchActive=false;
    std::vector<Box> patchBoxes;
    bool frameLogging=false;
    double lastPaintMs=0,lastPresentMs=0;
    FILE* frameLog=nullptr;
    unsigned long long frameLogIndex=0;
    double lastPresentedMs=0;
    void closeFrameLog() {
        if(frameLog) { std::fclose(frameLog); frameLog=nullptr; }
    }
    void openFrameLog(const Text& path) {
        closeFrameLog();
        if(path.empty() || !(frameLog=_wfopen(path.c_str(),L"wb"))) return;
        std::fprintf(frameLog,"frame,qpc_ms,tick_dt_ms,update_ms,paint_ms,present_ms,flush_ms,deadline_late_ms,presented_gap_ms,client_w,client_h\n");
        std::fflush(frameLog);
        frameLogIndex=0;
        lastPresentedMs=0;
    }
    void writeFrameLog(double now,double tickDt,double updateMs,double paintMs,double presentMs,double flushMs,
                       double lateMs,double gapMs,int w,int h) {
        if(!frameLog) return;
        std::fprintf(frameLog,"%llu,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%d,%d\n",
                     ++frameLogIndex,now,tickDt,updateMs,paintMs,presentMs,flushMs,lateMs,gapMs,w,h);
        std::fflush(frameLog);
    }
    void handleResize() {
        // A new client size makes every old-size cached frame invalid. Drop the
        // static/chrome/back-buffer bitmaps and any pending partial patches so
        // the next paint rebuilds a complete frame from scratch.
        staticFrameValid=false;
        chromeFrameValid=false;
        clearPatchPending();
        staticFrame.reset();
        chromeFrame.reset();
        backBuffer.reset();
        staticFrameW=staticFrameH=0;
        chromeFrameW=chromeFrameH=0;
        backBufferW=backBufferH=0;
        staticTargets.clear();
        chromeTargets.clear();
        staticHits.clear();
        chromeCards.clear();
        capturedCards.clear();
        cardHits.clear();
        targets.clear();
        hot=None;
        staticFrameHot=None;
        patchActive=false;
        patchBoxes.clear();
    }
    void clearPatchPending() {
        hoverPatchPending=false;
        settingsDealPatch=false;
        settingsFlipPatch=false;
        dragPatchPending=false;
        dragPatchBox={0,0,0,0};
    }
    void invalidateChromeCache() { staticFrameValid=false; chromeFrameValid=false; clearPatchPending(); }
    void invalidateStaticFrameCache() { staticFrameValid=false; clearPatchPending(); }
    bool renderCached(Graphics& g,int w,int h);
    bool patchStaticFrame();
    void applyPatchClip(Graphics& g) {
        if(!patchActive || patchBoxes.empty()) return;
        // Up to two adjacent hover targets contribute expanded boxes that may
        // overlap. Build the clip as a true union: a default FillModeAlternate
        // GraphicsPath turns the overlap into a hole and drops newly drawn
        // gold borders/shadows there.
        const Box& first=patchBoxes[0];
        Region clip(RectF(first.x,first.y,first.w,first.h));
        for(size_t i=1;i<patchBoxes.size();++i) {
            const Box& b=patchBoxes[i];
            clip.Union(RectF(b.x,b.y,b.w,b.h));
        }
        g.SetClip(&clip,CombineModeReplace);
    }
    void hoverChanged(int oldHot,int newHot) {
        if(oldHot==newHot) return;
        if(staticFrameValid && !motion.active && !dealMotion.active) hoverPatchPending=true;
        else invalidateChromeCache();
    }
    void noteSettingChanged(bool deal) {
        if(page==Page::Settings && staticFrameValid && dialog==None && !motion.active && !dealMotion.active) {
            if(deal) settingsDealPatch=true;
            else settingsFlipPatch=true;
        } else invalidateChromeCache();
    }
    void markDebugCardMoved(CardKind kind,const CardPose& oldPose,const CardPose& newPose) {
        if(!staticFrameValid || motion.active || dealMotion.active) return;
        Box d=unionBox(cardDirtyBounds(kind,oldPose),cardDirtyBounds(kind,newPose));
        dragPatchBox=dragPatchPending?unionBox(dragPatchBox,d):d;
        dragPatchPending=true;
    }
    void drawWorldBase(Graphics& g,int w,int h,int mode) {
        if(patchActive) return;
        std::unique_ptr<Bitmap>& cache=mode?worldFull:worldTable;
        int& cw=mode?worldFullW:worldTableW;
        int& ch=mode?worldFullH:worldTableH;
        if(!cache || cw!=w || ch!=h) {
            cache.reset(new Bitmap(w,h,PixelFormat32bppPARGB));
            Graphics bg(cache.get());
            bg.Clear(Color(0xff091718));
            float sc=std::min(w/1200.f,h/740.f);
            float ox=(w-1200*sc)/2,oy=(h-740*sc)/2;
            bg.TranslateTransform(ox,oy);
            bg.ScaleTransform(sc,sc);
            if(mode==0) {
                bg.DrawImage(felt.get(),0,74,914,666);
            } else {
                bg.DrawImage(felt.get(),0,0,1200,740);
                SolidBrush tint(Color(0x30,8,24,24));
                bg.FillRectangle(&tint,RectF(0,0,1200,740));
            }
            cw=w;
            ch=h;
        }
        g.ResetTransform();
        g.ResetClip();
        g.DrawImage(cache.get(),0,0);
    }
    App() : rng(unsigned(GetTickCount()^GetCurrentProcessId()^GetMessageTime())),work(rng()) {
        wchar_t path[MAX_PATH]={};
        GetModuleFileNameW(nullptr,path,MAX_PATH);
        Text name(path);
        Text dir=name.substr(0,name.find_last_of(L"\\/")+1);
        file=dir+L"workshop.sav";
        settingsPath=dir+L"settings.cfg";
        speed=CardSpeedSettings();
        loadSettings();
        felt.reset(new Bitmap(914,666,PixelFormat32bppARGB));
        BitmapData data;
        Rect area(0,0,914,666);
        felt->LockBits(&area,ImageLockModeWrite,PixelFormat32bppARGB,&data);
        std::mt19937 noise(42);
        for(int y=0;y<666;y++) for(int x=0;x<914;x++) {
            float a=(x-457)/530.f,b=(y-292)/455.f;
            float glow=std::max(0.f,1.f-.59f*(a*a+b*b));
            int n=int(noise()%10)-5;
            auto row=reinterpret_cast<Ink*>(static_cast<BYTE*>(data.Scan0)+y*data.Stride);
            row[x]=Color(255,9+glow*14+n,43+glow*62+n,42+glow*44+n).GetValue();
        }
        felt->UnlockBits(&data);
    }
    void loadSettings() {
        speed=CardSpeedSettings();
        settingsSavePending=false;
        if(settingsPath.empty()) return;
        FILE* in=_wfopen(settingsPath.c_str(),L"rb");
        if(!in) return;
        std::string data;
        char buf[1024];
        size_t n=0;
        while((n=std::fread(buf,1,sizeof(buf),in))>0) {
            data.append(buf,n);
            if(data.size()>=65536) break;
        }
        std::fclose(in);
        size_t start=0;
        for(;;) {
            if(start>data.size()) break;
            size_t end=data.find('\n',start);
            if(end==std::string::npos) end=data.size();
            applySettingLine(speed,data.substr(start,end-start));
            if(end>=data.size()) break;
            start=end+1;
        }
    }
    bool saveSettings() {
        if(settingsPath.empty()) return false;
        Text tmp=settingsPath+L".tmp";
        std::string data="deal="+std::to_string(speed.deal)+"\n";
        data+="flip="+std::to_string(speed.flip)+"\n";
        data+=(speed.reduceMotion?"reduce=1\n":"reduce=0\n");
        FILE* out=_wfopen(tmp.c_str(),L"wb");
        if(!out) return false;
        bool ok=std::fwrite(data.data(),1,data.size(),out)==data.size();
        ok=std::fclose(out)==0 && ok;
        if(ok && MoveFileExW(tmp.c_str(),settingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)) {
            settingsSavePending=false;
            return true;
        }
        _wremove(tmp.c_str());
        return false;
    }
    void flushSettings() {
        if(settingsSavePending) saveSettings();
    }
    void setDealSpeedIndex(int index) {
        index=std::max(0,std::min(4,index));
        if(speed.deal!=index) {
            speed.deal=index;
            noteSettingChanged(true);
            settingsSavePending=true;
        }
    }
    void setFlipSpeedIndex(int index) {
        index=std::max(0,std::min(4,index));
        if(speed.flip!=index) {
            speed.flip=index;
            noteSettingChanged(false);
            settingsSavePending=true;
        }
    }
    void setReduceMotion(bool on) {
        speed.reduceMotion=on;
        invalidateChromeCache();
        settingsSavePending=true;
        saveSettings();
    }
    float dealSpeedFactor() const { return kDealSpeedScale[std::max(0,std::min(4,speed.deal))]; }
    int flipSpeedMs() const { return kFlipSpeedMs[std::max(0,std::min(4,speed.flip))]; }
    bool settingsPointerDown(int windowX,int windowY) {
        if(page!=Page::Settings || dialog!=None || speed.reduceMotion) return false;
        float s=scale>0?scale:1.f;
        float lx=(windowX-dx)/s,ly=(windowY-dy)/s;
        const auto inside=[](const Box& b,float x,float y) {
            return x>=b.x && x<=b.x+b.w && y>=b.y && y<=b.y+b.h;
        };
        const Box dealTrack={520,236,360,32};
        if(inside(dealTrack,lx,ly)) {
            settingsDrag=1;
            setDealSpeedIndex(sliderIndexFromX(lx,dealTrack));
            return true;
        }
        const Box flipTrack={520,336,360,32};
        if(inside(flipTrack,lx,ly)) {
            settingsDrag=2;
            setFlipSpeedIndex(sliderIndexFromX(lx,flipTrack));
            return true;
        }
        return false;
    }
    void settingsPointerMove(int windowX,int windowY) {
        (void)windowY;
        if((settingsDrag!=1 && settingsDrag!=2) || speed.reduceMotion) return;
        float s=scale>0?scale:1.f;
        float lx=(windowX-dx)/s;
        const Box track=settingsDrag==1?Box{520,236,360,32}:Box{520,336,360,32};
        int index=sliderIndexFromX(lx,track);
        if(settingsDrag==1) {
            if(index!=speed.deal) setDealSpeedIndex(index);
        } else {
            if(index!=speed.flip) setFlipSpeedIndex(index);
        }
    }
    void settingsPointerUp() {
        settingsDrag=0;
        flushSettings();
    }
    int locate(int x,int y) const {
        for(auto it=targets.rbegin();it!=targets.rend();++it)
            if(it->box.hit((x-dx)/scale,(y-dy)/scale)) return it->cmd;
        return None;
    }
    void advanceMotion(float ms) {
        if(!motion.active) return;
        motion.elapsed+=ms;
        if(motion.elapsed>=motion.duration) {
            motion.elapsed=motion.duration;
            motion.active=false;
        }
    }
    void closeDebugMenu() {
        if(debugMenu.open) {
            debugMenu.open=false;
            invalidateChromeCache();
        }
    }
    void tickMotion(double now) {
        if(!motion.active) return;
        double dt=now>=motion.lastTick?now-motion.lastTick:0.0;
        motion.lastTick=now;
        advanceMotion(float(dt));
    }
    void advanceDeal(float ms) {
        if(!dealMotion.active) return;
        dealMotion.elapsed+=ms;
        float total=dealMotion.duration+dealMotion.stagger*float(std::max(0,dealMotion.count-1));
        if(dealMotion.revealThrough>=0) {
            float revealEnd=dealMotion.duration+dealMotion.stagger*float(dealMotion.revealThrough)+dealMotion.flipDuration;
            total=std::max(total,revealEnd);
        }
        if(dealMotion.elapsed>=total) {
            dealMotion.elapsed=total;
            dealMotion.active=false;
        }
    }
    void tickDeal(double now) {
        if(!dealMotion.active) return;
        double dt=now>=dealMotion.lastTick?now-dealMotion.lastTick:0.0;
        dealMotion.lastTick=now;
        advanceDeal(float(dt));
    }
    bool animationActive() const { return motion.active || dealMotion.active; }
    void resyncAnimationClock(double now) {
        if(motion.active) motion.lastTick=now;
        if(dealMotion.active) dealMotion.lastTick=now;
    }
    void tickAnimations(double now) {
        if(motion.active) tickMotion(now);
        if(dealMotion.active) tickDeal(now);
        if(!animationActive()) invalidateChromeCache();
    }
    void startDeal(HWND hwnd,float fromX,float fromY,int count,float stagger,
                   float duration=340.f,int revealThrough=-1,float flipDuration=500.f,
                   float fromScale=.86f,float fromRotation=-4.f) {
        if(speed.reduceMotion) {
            dealMotion.active=false;
            return;
        }
        const float k=dealSpeedFactor();
        dealMotion.active=true;
        dealMotion.elapsed=0;
        dealMotion.count=count;
        dealMotion.stagger=stagger*k;
        dealMotion.duration=duration*k;
        dealMotion.revealThrough=revealThrough;
        dealMotion.flipDuration=flipDuration*float(flipSpeedMs())/500.f;
        dealMotion.fromX=fromX;
        dealMotion.fromY=fromY;
        dealMotion.fromScale=fromScale;
        dealMotion.fromRotation=fromRotation;
        (void)hwnd;
        dealMotion.lastTick=monotonicMs();
    }
    bool debugRightClick(int windowX,int windowY) {
        if(!debugMode || page!=Page::Table || dialog!=None || motion.active || dealMotion.active ||
           debugDrag.pressed || debugDrag.dragging) return false;
        float lx=(windowX-dx)/scale,ly=(windowY-dy)/scale;
        for(auto it=cardHits.rbegin();it!=cardHits.rend();++it)
            if(cardContains(it->pose,it->visual.kind,lx,ly)) {
                debugMenu.open=true;
                debugMenu.index=it->index;
                debugMenu.x=lx;
                debugMenu.y=ly;
                debugMenu.canFlip=!(it->visual.kind==CardKind::Poker && it->visual.id<0);
                invalidateChromeCache();
                return true;
            }
        if(debugMenu.open) { closeDebugMenu(); return true; }
        return false;
    }
    void debugEnsureOrder() {
        for(const auto& h:cardHits)
            if(std::find(debugOrder.begin(),debugOrder.end(),h.index)==debugOrder.end())
                debugOrder.push_back(h.index);
    }
    bool debugRaiseOne(int index) {
        debugEnsureOrder();
        auto it=std::find(debugOrder.begin(),debugOrder.end(),index);
        if(it==debugOrder.end()) return false;
        auto next=it;
        ++next;
        if(next==debugOrder.end()) return false;
        std::iter_swap(it,next);
        return true;
    }
    bool debugLowerOne(int index) {
        debugEnsureOrder();
        auto it=std::find(debugOrder.begin(),debugOrder.end(),index);
        if(it==debugOrder.end() || it==debugOrder.begin()) return false;
        std::iter_swap(it,it-1);
        return true;
    }
    void debugBringToTop(int index) {
        debugEnsureOrder();
        auto it=std::find(debugOrder.begin(),debugOrder.end(),index);
        if(it!=debugOrder.end()) debugOrder.erase(it);
        debugOrder.push_back(index);
    }
    void debugSendToBottom(int index) {
        debugEnsureOrder();
        auto it=std::find(debugOrder.begin(),debugOrder.end(),index);
        if(it!=debugOrder.end()) debugOrder.erase(it);
        debugOrder.insert(debugOrder.begin(),index);
    }
    void debugInsertAbove(int index,int target) {
        debugEnsureOrder();
        auto it=std::find(debugOrder.begin(),debugOrder.end(),index);
        if(it==debugOrder.end()) return;
        debugOrder.erase(it);
        if(target<0) { debugOrder.push_back(index); return; }
        auto t=std::find(debugOrder.begin(),debugOrder.end(),target);
        if(t==debugOrder.end()) debugOrder.push_back(index);
        else debugOrder.insert(t+1,index);
    }
    void debugAction(HWND hwnd,int cmd) {
        (void)hwnd;
        debugMenu.open=false;
        if(!debugMode || motion.active || dealMotion.active) return;
        if(cmd!=DebugFlip && cmd!=DebugRotateCW && cmd!=DebugRotateCCW &&
           cmd!=DebugLayerUp && cmd!=DebugLayerDown &&
           cmd!=DebugBringTop && cmd!=DebugSendBottom) return;
        const CardHit* hit=nullptr;
        for(const auto& h:cardHits) if(h.index==debugMenu.index) { hit=&h; break; }
        if(!hit) return;
        if(cmd==DebugLayerUp) { debugRaiseOne(hit->index); return; }
        if(cmd==DebugLayerDown) { debugLowerOne(hit->index); return; }
        if(cmd==DebugBringTop) { debugBringToTop(hit->index); return; }
        if(cmd==DebugSendBottom) { debugSendToBottom(hit->index); return; }
        if(cmd==DebugFlip && hit->visual.kind==CardKind::Poker && hit->visual.id<0) return;
        DebugOverride& ov=debugOverrides[hit->index];
        if(cmd==DebugFlip) {
            bool from=hit->visual.faceUp;
            ov.flipped=!ov.flipped;
            motion.type=CardMotion::Flip;
            motion.index=hit->index;
            motion.fromFace=from;
            motion.toFace=!from;
            motion.elapsed=0;
            motion.duration=float(flipSpeedMs());
            motion.lastTick=monotonicMs();
            motion.active=true;
        } else {
            float turn=cmd==DebugRotateCW?90.f:-90.f;
            float from=hit->pose.rotation;
            ov.rotation+=turn;
            motion.type=CardMotion::Rotate;
            motion.index=hit->index;
            motion.fromAngle=from;
            motion.toAngle=from+turn;
            motion.elapsed=0;
            motion.duration=260.f;
            motion.lastTick=monotonicMs();
            motion.active=true;
        }
    }
    void debugCancelDrag() {
        bool touched=debugDrag.pressed || debugDrag.dragging;
        if(debugDrag.dragging) {
            auto ov=debugOverrides.find(debugDrag.index);
            if(ov!=debugOverrides.end()) {
                ov->second.dx=debugDrag.oldDx;
                ov->second.dy=debugDrag.oldDy;
            }
        }
        debugDrag.pressed=false;
        debugDrag.dragging=false;
        debugDrag.index=-1;
        debugDrag.pendingCommand=None;
        if(touched) invalidateStaticFrameCache();
    }
    bool debugPointerDown(int windowX,int windowY) {
        if(!debugMode || page!=Page::Table || dialog!=None || motion.active || dealMotion.active ||
           debugMenu.open || debugDrag.pressed) return false;
        const float s=scale>0?scale:1.f;
        float lx=(windowX-dx)/s,ly=(windowY-dy)/s;
        const CardHit* hit=nullptr;
        for(auto it=cardHits.rbegin();it!=cardHits.rend();++it)
            if(cardContains(it->pose,it->visual.kind,lx,ly)) { hit=&*it; break; }
        if(!hit) return false;
        float w=hit->visual.kind==CardKind::Poker?106.f:250.f;
        float h=hit->visual.kind==CardKind::Poker?148.f:430.f;
        float angle=hit->pose.rotation*3.14159265f/180.f;
        float c=std::fabs(std::cos(angle)),n=std::fabs(std::sin(angle));
        debugDrag.halfW=(c*w+n*h)*.5f*hit->pose.scale;
        debugDrag.halfH=(n*w+c*h)*.5f*hit->pose.scale;
        float oldDx=0,oldDy=0;
        auto ov=debugOverrides.find(hit->index);
        if(ov!=debugOverrides.end()) { oldDx=ov->second.dx; oldDy=ov->second.dy; }
        debugDrag.baseCx=hit->pose.cx-oldDx;
        debugDrag.baseCy=hit->pose.cy-oldDy;
        debugDrag.oldDx=oldDx;
        debugDrag.oldDy=oldDy;
        debugDrag.grabX=lx-hit->pose.cx;
        debugDrag.grabY=ly-hit->pose.cy;
        debugDrag.startLX=lx;
        debugDrag.startLY=ly;
        debugDrag.lastLX=lx;
        debugDrag.lastLY=ly;
        debugDrag.index=hit->index;
        debugDrag.pendingCommand=locate(windowX,windowY);
        debugDrag.pressed=true;
        debugDrag.dragging=false;
        return true;
    }
    bool debugPointerMove(int windowX,int windowY) {
        if(!debugDrag.pressed) return false;
        const float s=scale>0?scale:1.f;
        float lx=(windowX-dx)/s,ly=(windowY-dy)/s;
        debugDrag.lastLX=lx;
        debugDrag.lastLY=ly;
        if(!debugDrag.dragging) {
            float ax=lx-debugDrag.startLX,ay=ly-debugDrag.startLY;
            if(ax*ax+ay*ay<25.f) return true;
            debugDrag.dragging=true;
        }
        CardPose oldPose;
        CardKind movedKind=CardKind::Poker;
        bool hadPose=false;
        for(const auto& h:cardHits) if(h.index==debugDrag.index) {
            oldPose=h.pose;
            movedKind=h.visual.kind;
            hadPose=true;
            break;
        }
        float cx=lx-debugDrag.grabX,cy=ly-debugDrag.grabY;
        float loX=debugDrag.halfW,hiX=1200.f-debugDrag.halfW;
        if(loX>hiX) { loX=hiX=600.f; }
        float loY=debugDrag.halfH,hiY=740.f-debugDrag.halfH;
        if(loY>hiY) { loY=hiY=370.f; }
        cx=std::max(loX,std::min(hiX,cx));
        cy=std::max(loY,std::min(hiY,cy));
        DebugOverride& ov=debugOverrides[debugDrag.index];
        ov.dx=cx-debugDrag.baseCx;
        ov.dy=cy-debugDrag.baseCy;
        if(hadPose) {
            CardPose newPose=oldPose;
            newPose.cx=debugDrag.baseCx+ov.dx;
            newPose.cy=debugDrag.baseCy+ov.dy;
            markDebugCardMoved(movedKind,oldPose,newPose);
        } else invalidateStaticFrameCache();
        return true;
    }
    void debugPointerUp(HWND hwnd) {
        if(!debugDrag.pressed && !debugDrag.dragging) return;
        bool wasDragging=debugDrag.dragging;
        int cmd=debugDrag.pendingCommand;
        if(wasDragging) {
            // Drop insertion: put the dragged card directly on top of the
            // topmost other card under the pointer. Dropping on empty table
            // still lifts it to the very top.
            int target=-1;
            for(auto it=cardHits.rbegin();it!=cardHits.rend();++it) {
                if(it->index==debugDrag.index) continue;
                if(cardContains(it->pose,it->visual.kind,debugDrag.lastLX,debugDrag.lastLY)) {
                    target=it->index;
                    break;
                }
            }
            debugInsertAbove(debugDrag.index,target);
            // The drop commits the current pose: avoid reverting it in cancel.
            debugDrag.dragging=false;
        }
        debugCancelDrag();
        if(!wasDragging && cmd!=None) run(hwnd,cmd);
    }
    void openSelect(bool history) {
        historyMode=history;
        page=Page::Select;
        dialog=None;
        scroll=0;
        toast.clear();
        hot=None;
    }
    void beginGame(size_t i) {
        if(i>=catalog().size()) return;
        work.select(i);
        page=Page::Table;
        dialog=None;
        scroll=0;
        toast.clear();
        hot=None;
    }
    void goMain() {
        page=Page::Main;
        dialog=None;
        scroll=0;
        toast.clear();
        hot=None;
    }
    void run(HWND hwnd,int cmd) {
        invalidateChromeCache();
        if(cmd==None) {
            if(debugMenu.open) closeDebugMenu();
            return;
        }
        if(cmd==DebugFlip || cmd==DebugRotateCW || cmd==DebugRotateCCW ||
           cmd==DebugLayerUp || cmd==DebugLayerDown ||
           cmd==DebugBringTop || cmd==DebugSendBottom) { debugAction(hwnd,cmd); return; }
        if(cmd>=TarotFocus && cmd<=TarotFocus+2) {
            if(page==Page::Table) tarotFocus=cmd-TarotFocus;
            return;
        }
        if(debugMode) {
            closeDebugMenu();
            debugOverrides.clear();
            debugOrder.clear();
        }
        if(motion.active) {
            motion.active=false;
        }
        if(dealMotion.active) {
            dealMotion.active=false;
        }
        toast.clear();
        hot=None;
        bool confirmed=false;
        if(cmd==Confirm) {
            confirmed=true;
            cmd=dialog;
            dialog=None;
            if(cmd==OpenExit) {
                exiting=true;
                if(hwnd) PostMessageW(hwnd,WM_CLOSE,0,0);
                return;
            }
        } else if(cmd==OpenExit) {
            dialog=OpenExit;
            return;
        }
        if(cmd==Close) { dialog=None; return; }
        if(page==Page::Main) {
            if(cmd==OpenPlay) openSelect(false);
            else if(cmd==OpenHistory) openSelect(true);
            else if(cmd==OpenSettings) {
                page=Page::Settings;
                dialog=None;
                scroll=0;
                hot=None;
            }
            return;
        }
        if(page==Page::Settings) {
            if(cmd==Back) {
                flushSettings();
                page=Page::Main;
                dialog=None;
                scroll=0;
                hot=None;
            } else if(cmd==ToggleReduceMotion) setReduceMotion(!speed.reduceMotion);
            else if(cmd==ResetSettings) {
                setDealSpeedIndex(2);
                setFlipSpeedIndex(2);
                setReduceMotion(false);
            }
            return;
        }
        if(page==Page::Select) {
            if(cmd==Back) {
                page=Page::Main;
                dialog=None;
                scroll=0;
                hot=None;
            } else if(cmd>=PickGame && cmd<PickGame+int(catalog().size())) {
                size_t i=size_t(cmd-PickGame);
                if(historyMode) {
                    historyGame=i;
                    page=Page::History;
                    dialog=None;
                    scroll=0;
                    hot=None;
                } else beginGame(i);
            }
            return;
        }
        if(page==Page::History) {
            if(cmd==Back) {
                page=Page::Select;
                dialog=None;
                scroll=0;
                hot=None;
            } else if(cmd==Home) goMain();
            return;
        }
        Session& s=work.active();
        if(cmd==Home) { goMain(); return; }
        if(cmd==SwitchOne || cmd==SwitchThree) {
            int target=cmd==SwitchThree?1:0;
            if(s.index()!=2 || s.mode()==target) return;
            View sv=s.game().view();
            bool drawn=!sv.tarot.empty() && sv.tarot[0].card>=0;
            if(!confirmed && s.game().result()==Playing && drawn) {
                dialog=cmd;
                return;
            }
            s.deal(rng(),target);
            tarotFocus=-1;
            return;
        }
        if(!confirmed && (cmd==Help || cmd==Load || (cmd==Deal && s.game().result()==Playing))) {
            dialog=cmd;
            return;
        }
        if(cmd==Save) toast=work.save(file)?L"已保存牌桌进度":L"保存失败，请检查目录权限";
        else if(cmd==Load) {
            bool ok=work.load(file);
            toast=ok?L"已恢复牌桌进度":L"未找到有效存档，牌局未变";
            if(ok) tarotFocus=-1;
        }
        else if(cmd==Deal) {
            s.deal(rng());
            tarotFocus=-1;
            if(s.index()<2 && s.act(StartDeal)) {
                if(s.index()==0) startDeal(hwnd,100.f,342.f,4,95.f,340.f,2);
                else startDeal(hwnd,100.f,340.f,17,80.f,320.f,15);
            }
        }
        else if(cmd>=Tab && cmd<Tab+int(catalog().size())) work.select(size_t(cmd-Tab));
        else {
            int revealIndex=-1;
            if(cmd==TarotReveal) {
                View sv=s.game().view();
                for(size_t i=0;i<sv.tarot.size();++i)
                    if(sv.tarot[i].card>=0 && !sv.tarot[i].faceUp) { revealIndex=int(i); break; }
            }
            if(!s.act(cmd)) toast=L"当前不能这样出牌";
            else if(cmd==StartDeal) {
                if(s.index()==0) startDeal(hwnd,100.f,342.f,4,95.f,340.f,2);
                else if(s.index()==1) startDeal(hwnd,100.f,340.f,17,80.f,320.f,15);
            }
            else if(cmd==TarotDraw) {
                startDeal(hwnd,350.f,600.f,s.mode()==1?3:1,100.f,340.f,-1);
            }
            else if(cmd==TarotReveal && revealIndex>=0) {
                tarotFocus=revealIndex;
                if(!speed.reduceMotion) {
                    motion.type=CardMotion::Flip;
                    motion.active=true;
                    motion.index=revealIndex;
                    motion.fromFace=false;
                    motion.toFace=true;
                    motion.elapsed=0;
                    motion.duration=float(flipSpeedMs());
                    motion.lastTick=monotonicMs();
                }
            }
        }
        if(!toast.empty()) SetTimer(hwnd,1,2400,nullptr);
        scroll=0;
    }
};
class Stage : public Paint {
protected:
    struct DebugDraw { int index; CardVisual visual; CardPose pose; };
    App& a;
    std::vector<DebugDraw> debugDraws;
    explicit Stage(App& app,Graphics& graphics) : Paint(graphics,&app.cardSprites),a(app) {
        a.cardHits.clear();
        a.cardSequence=0;
    }
    void sceneCard(const CardVisual& base,const CardPose& basePose,int dealOrder=-1) {
        if(a.captureChrome) {
            a.capturedCards.push_back({base,basePose,dealOrder});
            return;
        }
        int idx=a.cardSequence++;
        if(a.dealMotion.active && dealOrder>=0 &&
           a.dealMotion.elapsed<a.dealMotion.stagger*float(dealOrder)) return;
        CardVisual visual=base;
        CardPose pose=basePose;
        if(a.debugMode) {
            auto it=a.debugOverrides.find(idx);
            if(it!=a.debugOverrides.end()) {
                visual.faceUp=visual.faceUp!=it->second.flipped;
                pose.rotation+=it->second.rotation;
                pose.cx+=it->second.dx;
                pose.cy+=it->second.dy;
            }
        }
        if(a.motion.active && a.motion.index==idx) {
            float t=std::max(0.f,std::min(1.f,a.motion.elapsed/a.motion.duration));
            float e=t<.5f?4*t*t*t:1-std::pow(-2*t+2,3)/2;
            if(a.motion.type==CardMotion::Flip) {
                visual.faceUp=t<.5f?a.motion.fromFace:a.motion.toFace;
                float angle=e*3.14159265f;
                pose.squashX*=std::max(.012f,std::fabs(std::cos(angle)));
                pose.lift=std::sin(angle);
                pose.sheen=e;
            } else {
                pose.rotation=a.motion.fromAngle+(a.motion.toAngle-a.motion.fromAngle)*e;
            }
        }
        if(a.dealMotion.active && dealOrder>=0) {
            float start=a.dealMotion.stagger*float(dealOrder);
            float t=std::max(0.f,std::min(1.f,
                (a.dealMotion.elapsed-start)/a.dealMotion.duration));
            float k=1.f-t;
            float out=1.f-k*k*k;
            float off=1.f-out;
            pose.cx=basePose.cx+(a.dealMotion.fromX-basePose.cx)*off;
            pose.cy=basePose.cy+(a.dealMotion.fromY-basePose.cy)*off;
            pose.scale=basePose.scale*(a.dealMotion.fromScale+(1.f-a.dealMotion.fromScale)*out);
            pose.rotation+=a.dealMotion.fromRotation*off;
            // Every dealt card travels face-down. After it lands, a card whose
            // final state is face-up turns over in place with the same flip gloss.
            visual.faceUp=false;
            float since=a.dealMotion.elapsed-start-a.dealMotion.duration;
            if(base.faceUp && since>0.f) {
                float ft=std::min(1.f,since/a.dealMotion.flipDuration);
                float fe=ft<.5f?4*ft*ft*ft:1-std::pow(-2*ft+2,3)/2;
                float angle=fe*3.14159265f;
                visual.faceUp=ft>=.5f;
                pose.squashX*=std::max(.012f,std::fabs(std::cos(angle)));
                pose.lift=std::sin(angle);
                pose.sheen=fe;
            }
        }
        if(a.debugMode) {
            debugDraws.push_back({idx,visual,pose});
            return;
        }
        Paint::drawCard(visual,pose);
    }
    void flushDebugCards() {
        if(!a.debugMode) return;
        std::vector<int> order;
        for(int idx:a.debugOrder) {
            for(const auto& c:debugDraws)
                if(c.index==idx) { order.push_back(idx); break; }
        }
        for(const auto& c:debugDraws)
            if(std::find(order.begin(),order.end(),c.index)==order.end()) order.push_back(c.index);
        a.debugOrder=order;
        // While dragging, only the visual stack is temporarily lifted: the
        // persisted debugOrder is untouched until drop, where the card is
        // inserted next to the topmost card under the pointer.
        std::vector<int> drawOrder=order;
        if(a.debugDrag.dragging) {
            auto it=std::find(drawOrder.begin(),drawOrder.end(),a.debugDrag.index);
            if(it!=drawOrder.end() && it+1!=drawOrder.end()) {
                int id=*it;
                drawOrder.erase(it);
                drawOrder.push_back(id);
            }
        }
        std::sort(debugDraws.begin(),debugDraws.end(),[&drawOrder](const DebugDraw& x,const DebugDraw& y){
            return std::find(drawOrder.begin(),drawOrder.end(),x.index)-drawOrder.begin() <
                   std::find(drawOrder.begin(),drawOrder.end(),y.index)-drawOrder.begin();
        });
        for(const auto& c:debugDraws) {
            Paint::drawCard(c.visual,c.pose);
            a.cardHits.push_back(CardHit{c.index,c.visual,c.pose});
        }
        debugDraws.clear();
    }
    bool target(Box b,int cmd) {
        if(a.motion.active || a.dealMotion.active) return false;
        a.targets.push_back({b,cmd});
        return cmd==a.hot;
    }
    void button(Box b,int cmd,const Text& name,bool primary=false,const Text& ico=L"",
                float fontSize=17,float radius=12) {
        bool hot=target(b,cmd);
        Ink fg=primary?0xff302416:white;
        rect({b.x,b.y+(fontSize>17?4:3),b.w,b.h},0x28000000,radius);
        rect(b,primary?(hot?0xffffe2ac:gold):(hot?0xff30534e:0xff1c3936),radius,
             primary?0xffffdfac:0x658abbb2);
        float x=b.x+b.w/2,y=b.y+b.h/2;
        float textWidth=name.size()*fontSize;
        float gap=ico.empty()?0.f:fontSize+7.f;
        float start=x-(textWidth+gap)/2.f;
        if(!ico.empty()) glyph(start+fontSize*.5f,y,ico,fontSize,fg);
        label(start+gap+textWidth*.5f,y,name,fontSize,fg,true);
    }
    void header(size_t active) {
        rect({0,0,1200,74},0xff0c1b1c);
        line(0,73,1200,73,border);
        GraphicsState state=g.Save();
        g.TranslateTransform(43,37);
        g.RotateTransform(-16);
        rect({-16,-16,25,34},0,4,gold,2);
        g.RotateTransform(30);
        rect({-7,-19,27,36},gold,4,0xff0c1b1c,2);
        label(6,-2,L"♠",22,dark,false,symbol);
        g.Restore(state);
        left(82,36,L"桌游工坊",23,paper,true);
        line(215,24,215,50,border);
        float width=std::min(136.f,572.f/std::max<size_t>(1,catalog().size()));
        for(size_t i=0;i<catalog().size();++i) {
            float x=234+width*i;
            bool hot=target({x,0,width,74},Tab+int(i)), selected=active==i;
            if(hot) rect({x,3,width,68},0x0fffffff,9);
            label(x+width/2,37,catalog()[i].title,18,selected?gold:hot?white:dim,true);
            if(selected) rect({x+21,70,width-42,3},gold,1);
        }
        int cmds[]={Home,Save,Load,Help};
        Text names[]={L"大厅",L"保存",L"读档",L"规则"};
        Text icons[]={L"\uE80F",L"\uE74E",L"\uE8E5",L"\uE897"};
        for(int i=0;i<4;i++) {
            float x=830+88*i;
            bool hot=target({x,15,82,44},cmds[i]);
            if(hot) rect({x,15,82,44},0x1affffff,9);
            glyph(x+21,37,icons[i],17,hot?gold:dim);
            left(x+39,37,names[i],15,white);
        }
    }
    void modal(const Session& session) {
        a.targets.clear();
        rect({0,0,1200,740},0xad030c0e);
        bool help=a.dialog==Help;
        float x=318,y=help?151:247;
        rect({x,y,564,740-2*y},0xff173331,20,0x807faba0);
        left(x+36,y+45,help?session.rules().title+L"   ·   游戏规则":
            a.dialog==Load?L"恢复存档？":
            (a.dialog==SwitchOne || a.dialog==SwitchThree)?L"切换牌阵？":L"重新发牌？",23,gold,true);
        if(help) {
            int i=0;
            for(const auto& rule:session.rules().help) {
                diamond(x+41,y+106+39*i,3,gold);
                left(x+58,y+106+39*i++,rule,17);
            }
            button({x+196,516,172,47},Close,L"回到牌桌",true);
        } else {
            bool load=a.dialog==Load,switching=a.dialog==SwitchOne || a.dialog==SwitchThree;
            Text body=load?L"所有牌桌都将回到上次保存时的状态。":
                switching?L"当前牌局还没看完，切换会放弃本局。其他牌桌和战绩不受影响。":
                L"本局进度将丢失，未完成的对局不计入战绩。";
            left(x+36,y+98,body,switching?16.f:17.f);
            button({x+119,420,154,48},Close,L"取消",false);
            button({x+291,420,154,48},Confirm,L"确认",true);
        }
    }
    void debugPopup() {
        if(!a.debugMenu.open) return;
        a.targets.clear();
        const float pw=224,ph=288;
        float px=std::max(8.f,std::min(1200.f-pw-8.f,a.debugMenu.x+10.f));
        float py=std::max(84.f,std::min(740.f-ph-8.f,a.debugMenu.y+10.f));
        rect({px,py+5,pw,ph},0x40000000,16);
        rect({px,py,pw,ph},0xf5183530,16,0xdcc9a35f,1.4f);
        rect({px+14,py+14,26,26},0xff0c211f,7,0x80c7a65e,1.1f);
        diamond(px+27,py+27,4.5f,gold);
        left(px+50,py+27,L"卡牌调试",17,paper,true);
        line(px+16,py+46,px+pw-16,py+46,border);
        Box b1={px+14,py+54,pw-28,30},b2={px+14,py+92,pw-28,30},b3={px+14,py+130,pw-28,30},
            b4={px+14,py+168,pw-28,30},b5={px+14,py+206,pw-28,30},
            b6={px+14,py+244,(pw-36)/2,30},b7={px+28+(pw-36)/2,py+244,(pw-36)/2,30};
        if(a.debugMenu.canFlip) button(b1,DebugFlip,L"Flip  翻牌",false,L"",15,10);
        else {
            rect({b1.x,b1.y+3,b1.w,b1.h},0x18000000,10);
            rect(b1,0xc0142b28,10,0x357f9c93);
            label(b1.x+b1.w/2,b1.y+b1.h/2,L"Flip  翻牌",15,0x778fa9a2,true);
        }
        button(b2,DebugRotateCW,L"顺时针旋转 90°",false,L"",15,10);
        button(b3,DebugRotateCCW,L"逆时针旋转 90°",false,L"",15,10);
        button(b4,DebugLayerUp,L"上移一层",false,L"",15,10);
        button(b5,DebugLayerDown,L"下移一层",false,L"",15,10);
        button(b6,DebugBringTop,L"置顶",false,L"",15,10);
        button(b7,DebugSendBottom,L"置底",false,L"",15,10);
    }
};
class Scene : public Stage {
    Session& session;
    View v;
    static constexpr int center=457;
    void poker(float cx,float topY,float scale,int id,bool muted=false,bool hot=false,int dealOrder=-1,bool faceUp=true) {
        sceneCard(CardVisual{CardKind::Poker,id,id>=0 && faceUp,false},
                  CardPose{cx,topY+148*scale/2,scale,hot,muted},dealOrder);
    }
    void side() {
        rect({914,74,286,666},0xff102424);
        line(914,74,914,740,border);
        Stats s=session.stats();
        glyph(948,116,L"\uECA7",19,gold);
        left(969,116,L"对局战绩",18,white,true);
        label(1149,117,to_wstring(s.total())+L" 局",14,dim);
        int count[]={s.win,s.draw,s.loss};
        Ink colors[]={0xff86dfba,white,0xffff9b8b};
        for(int i=0;i<3;i++) {
            float x=978+79*i;
            if(i) line(x-40,161,x-40,205,border);
            label(x,169,to_wstring(count[i]),29,colors[i],true,L"Segoe UI");
            label(x,204,Text(1,L"胜平负"[i]),14,dim);
        }
        line(940,238,1174,238,border);
        glyph(948,276,L"\uE81C",18,gold);
        left(969,276,L"本局记录",18,white,true);
        auto& log=session.game().log();
        int n=int(log.size()),end=n-a.scroll,start=std::max(0,end-8);
        if(n>8) {
            left(1111,277,L"滚轮查看",13,dim);
            rect({1184,316,3,305},border,1);
            rect({1184,316+305.f*start/n,3,305.f*8/n},dim,1);
        }
        if(end-start>1) line(948,324,948,324+41*(end-start-1),border);
        for(int i=start;i<end;++i) {
            float y=324+(i-start)*41;
            if(i==n-1) circle(948,y,8,0x22ffce81);
            circle(948,y,i==n-1?4:3,i==n-1?gold:0xff63817b);
            left(965,y,log[i],15,i==n-1?paper:dim);
        }
        if(!v.awaitingDeal && !a.dealMotion.active)
            button({940,658,234,50},Deal,L"重新发牌",false,L"\uE72C");
    }
    void caption(float y,const Text& role,const Text& score,bool user) {
        glyph(center-66,y,user?L"\uE77B":L"\uE7EE",17,user?gold:dim);
        label(center-32,y,role,17,white,true);
        rect({center-2.f,y-14,80,28},0x5a051f1d,14,0x43bfdec6);
        label(center+38,y,score,15,gold,true);
    }
    void hand(const std::vector<int>& h,bool user,const std::vector<int>* debugIds=nullptr) {
        if(h.empty()) return;
        float scale=v.trump>=0?.86f:1.f;
        float step=std::min(120*scale,(836.f-106*scale)/std::max(1,int(h.size())-1));
        for(size_t i=0;i<h.size();i++) {
            float x=center+step*(i-(h.size()-1)*.5f);
            float y=user?450:137;
            bool muted=false;
            int order=-1;
            if(session.index()==1) {
                if(i<8) order=1+2*int(i)+(user?0:1);
            } else if(session.index()==0) {
                if(i<2) order=user?(i==0?0:2):(i==0?1:3);
            }
            if(user && !v.canPlay.empty()) {
                muted=!v.canPlay[i];
                if(!muted && target({x-53*scale,y-6,106*scale,148*scale+6},h[i])) y-=6;
            }
            int id=h[i];
            bool faceUp=id>=0;
            if(!user && a.debugMode && debugIds && i<debugIds->size() && (*debugIds)[i]>=0) {
                // Debug view supplies the real card behind a concealed slot,
                // but it still starts face-down until the tester flips it.
                id=(*debugIds)[i];
                faceUp=false;
            }
            poker(x,y,scale,id,muted,user && a.hot==h[i] && a.hot>=0,order,faceUp);
        }
    }
    void middle() {
        if(v.trump<0) {
            for(int i=3;i>=0;i--) poker(100,289+i*3,.71f,-1);
            for(int d:{-1,1}) {
                line(center+d*148,340,center+d*246,340,0x70f7d592);
                diamond(center+d*142,340,4,0xbbf7d592);
                diamond(center+d*250,340,2,0xbbf7d592);
            }
            label(center,338,v.banner,24,0xcdecd69f,true,serif);
            label(center,373,v.hint,15,0xffacd0bc);
        } else {
            poker(100,287,.68f,v.trump,false,false,0);
            label(263,335,v.banner,21,gold,true);
            label(263,365,v.hint,14,dim);
            label(691,334,PokerCard(v.trump).name().substr(0,1),43,gold,false,symbol);
            label(691,372,L"本局王牌",15,dim);
            for(int i=0;i<2;i++) {
                float x=center+(i?49:-49);
                int id=i?v.right:v.left;
                if(id>=0) poker(x,285,.7f,id);
                else rect({x-37,285,74,104},0x20000000,8,0x60b7dbbb);
                label(x,402,i?L"电脑":L"你",13,dim);
            }
        }
        label(100,413,v.stock,15,dim,true);
    }
public:
    Scene(App& app,Graphics& graphics,int w,int h)
        : Stage(app,graphics),session(app.work.active()),
          v(app.debugMode ? session.game().debugView() : session.game().view()) {
        a.targets.clear();
        a.scale=std::min(w/1200.f,h/740.f);
        a.dx=(w-1200*a.scale)/2;
        a.dy=(h-740*a.scale)/2;
        a.drawWorldBase(g,w,h,0);
        g.TranslateTransform(a.dx,a.dy);
        g.ScaleTransform(a.scale,a.scale);
        a.applyPatchClip(g);
        rect({18,92,878,630},0,56,0x45ead194,1.5f);
        rect({23,97,868,620},0,51,0x20ead194);
        for(float x:{20.5f,893.5f}) diamond(x,407,5,0xadbfa877);
        header(session.index());
        side();
        if(v.awaitingDeal) {
            for(int i=3;i>=0;--i) poker(100,289+i*3,.71f,-1);
            for(int d:{-1,1}) {
                line(center+d*120,306,center+d*214,306,0x70f7d592);
                diamond(center+d*114,306,3,0xbbf7d592);
                diamond(center+d*220,306,2,0xbbf7d592);
            }
            label(center,372,v.status,44,paper,true);
            label(center,422,v.hint,16,0xffbfd8d0);
            if(!v.buttons.empty()) {
                auto b=v.buttons.front();
                button({center-120,470,240,56},b.code,b.label,true,L"\uE72C",20,13);
            }
        } else {
            caption(114,v.opponent,v.topScore,false);
            hand(v.top,false,&v.debugTopIds);
            middle();
            caption(v.trump<0?419:428,L"你",v.bottomScore,true);
            hand(v.bottom,true);
            if(!a.dealMotion.active) {
                Outcome out=session.game().result();
                if(out!=Playing) {
                    label(center,630,out==Draw?L"本局平手":out==Won?L"你赢了！":L"对手获胜",23,gold,true);
                    button({362,652,190,48},Deal,L"再来一局",true,L"\uE72C");
                } else {
                    circle(center-12-v.status.size()*7.5f,625,4,0xff86e6b4);
                    label(center+4,625,v.status,15,white);
                    int n=int(v.buttons.size());
                    for(int i=0;i<n;i++) {
                        auto b=v.buttons[i];
                        button({center+168.f*(i-(n-1)*.5f)-76,652,152,48},b.code,b.label,i==0,
                            b.code==Hit?L"\uE710":b.code==Stand?L"\uE71A":L"\uE72A");
                    }
                }
            }
        }
        flushDebugCards();
        if(!a.toast.empty()) {
            rect({300,81,314,43},0xfff9e9c8,18);
            label(center,102,a.toast,16,dark,true);
        }
        if(a.dialog!=None) modal(session);
        else if(a.debugMode && a.debugMenu.open) debugPopup();
    }
};

class TarotScene : public Stage {
    Session& session;
    View v;
public:
    TarotScene(App& app,Graphics& graphics,int w,int h)
        : Stage(app,graphics),session(app.work.active()),
          v(app.debugMode ? session.game().debugView() : session.game().view()) {
        a.targets.clear();
        a.scale=std::min(w/1200.f,h/740.f);
        a.dx=(w-1200*a.scale)/2;
        a.dy=(h-740*a.scale)/2;
        a.drawWorldBase(g,w,h,1);
        g.TranslateTransform(a.dx,a.dy);
        g.ScaleTransform(a.scale,a.scale);
        a.applyPatchClip(g);
        rect({20,88,1160,632},0,30,0x45ead194,1.5f);
        rect({26,94,1148,620},0,26,0x18ead194);
        header(session.index());

        static const wchar_t* const positions[]={L"过去",L"现在",L"未来"};
        static const wchar_t* const englishPositions[]={L"PAST",L"PRESENT",L"FUTURE"};
        static const float slots[]={160,350,540};
        const bool three=session.mode()==1;
        const int count=int(v.tarot.size());
        if(a.tarotFocus<0 || a.tarotFocus>=count || !v.tarot[a.tarotFocus].faceUp) {
            a.tarotFocus=-1;
            for(int i=count-1;i>=0;--i)
                if(v.tarot[i].faceUp) { a.tarotFocus=i; break; }
        }
        const int focus=a.tarotFocus;
        TarotPlacementView t;
        if(count>0) t=v.tarot.front();
        const bool drawn=count>0 && v.tarot[0].card>=0;
        bool allUp=count>0;
        for(int i=0;i<count;i++) if(!v.tarot[i].faceUp) { allUp=false; break; }

        if(!three) {
            const float cardX=350,cardY=402,cardScale=1.18f;
            if(t.card<0) {
                rect({207,151,286,502},0x22000000,24,0x4fc7a65e,1.4f);
                ring(cardX,385,45,0x55c7a65e,1.0f);
                star(cardX,385,34,14,8,-1.5707963f,0,tarotGold,1.4f);
                label(cardX,472,L"尚未抽牌",16,dim,true);
            } else {
                sceneCard(CardVisual{CardKind::Tarot,t.card,t.faceUp,t.reversed},
                          CardPose{cardX,cardY,cardScale},0);
            }
        } else {
            label(72,158,L"THREE-CARD SPREAD",12,gold,true,serif,StringAlignmentNear);
            left(72,196,L"过去 / 现在 / 未来",24,paper,true);
            for(int i=0;i<3 && i<count;i++) {
                const TarotPlacementView& slot=v.tarot[i];
                const float cx=slots[i];
                if(slot.card<0) {
                    rect({cx-85,233.8f,170,292.4f},0x22000000,20,0x4fc7a65e,1.4f);
                    ring(cx,380,32,0x55c7a65e,1.0f);
                    star(cx,380,24,10,8,-1.5707963f,0,tarotGold,1.4f);
                } else {
                    sceneCard(CardVisual{CardKind::Tarot,slot.card,slot.faceUp,slot.reversed},
                              CardPose{cx,380,.68f},i);
                }
                const bool sel=i==focus;
                label(cx,557,positions[i],18,sel?gold:(slot.faceUp?paper:dim),true);
                label(cx,578,englishPositions[i],10,gold,true,serif);
                if(sel) rect({cx-22,590,44,2},gold,1);
                if(slot.faceUp) {
                    target({cx-85,233.8f,170,292.4f},TarotFocus+i);
                    target({cx-60,542,120,52},TarotFocus+i);
                }
            }
        }

        rect({660,123,486,570},0x26000000,24);
        rect({660,118,486,570},0xc20e2926,24,0x36c1e0cf,1.2f);
        button({692,134,150,36},SwitchOne,L"单张指引",session.mode()==0,L"",15,10);
        button({852,134,252,36},SwitchThree,L"过去 / 现在 / 未来",session.mode()==1,L"",15,10);
        if(!three) {
            label(692,198,L"SINGLE CARD  ·  ONE-CARD GUIDANCE",12,gold,true,serif,StringAlignmentNear);
            if(t.card<0) {
                left(692,260,v.status,40,paper,true);
                left(692,320,v.hint,15,0xffbfd8d0);
                line(692,378,1108,378,border);
                left(692,416,L"牌阵只有一张牌，问题也只有一句：",16,dim);
                left(692,450,L"此刻，我需要听见什么？",22,paper,true);
                auto b=v.buttons.front();
                button({692,568,240,56},b.code,b.label,true,L"",20,14);
            } else if(!t.faceUp) {
                left(692,260,v.status,40,paper,true);
                left(692,320,v.hint,16,0xffbfd8d0);
                line(692,378,1108,378,border);
                left(692,416,L"牌面暂未翻开。",16,dim);
                left(692,450,L"安静片刻，凭第一感觉翻开它。",22,paper,true);
                auto b=v.buttons.front();
                button({692,568,206,56},b.code,b.label,true,L"",20,14);
                button({914,577,154,38},Deal,L"重新抽取",false,L"",15,10);
            } else {
                TarotCard c(t.card);
                left(692,252,c.name(),48,paper,true);
                label(694,300,c.english(),15,gold,true,serif,StringAlignmentNear);
                rect({692,326,78,30},0x2ef0cc80,15,0x80f0cc80,1.1f);
                label(731,341,t.reversed?L"逆位":L"正位",14,gold,true);
                line(692,380,1108,380,border);
                left(692,412,t.reversed?L"逆位关键词":L"正位关键词",14,dim);
                left(692,454,t.reversed?c.reversedMotto():c.motto(),27,paper,true);
                left(692,510,v.hint,16,0xffbfd8d0);
                button({692,568,240,56},Deal,L"再抽一张",true,L"\uE72C",20,14);
            }
        } else {
            label(692,198,L"THREE CARD SPREAD  ·  PAST / PRESENT / FUTURE",12,gold,true,serif,StringAlignmentNear);
            if(!drawn) {
                left(692,258,v.status,38,paper,true);
                left(692,318,v.hint,16,0xffbfd8d0);
                line(692,372,1108,372,border);
                left(692,410,L"三张牌，三个时间点。",16,dim);
                left(692,446,L"从过去出发，经过现在，看向未来。",22,paper,true);
                if(!v.buttons.empty()) {
                    auto b=v.buttons.front();
                    button({692,568,240,56},b.code,b.label,true,L"",20,14);
                }
            } else if(focus<0) {
                left(692,258,v.status,36,paper,true);
                left(692,318,v.hint,16,0xffbfd8d0);
                line(692,372,1108,372,border);
                left(692,410,L"三张牌已发出。",16,dim);
                left(692,446,L"从过去开始，翻开第一张。",22,paper,true);
                if(!v.buttons.empty()) {
                    auto b=v.buttons.front();
                    button({692,568,240,56},b.code,b.label,true,L"",20,14);
                } else if(allUp) {
                    button({692,568,240,56},Deal,L"再抽一张",true,L"\uE72C",20,14);
                }
                if(!allUp) button({950,577,154,38},Deal,L"重新抽取",false,L"",15,10);
            } else {
                const TarotPlacementView& ft=v.tarot[focus];
                TarotCard c(ft.card);
                left(692,252,Text(positions[focus])+L" · "+englishPositions[focus],15,gold,true);
                left(692,300,c.name(),42,paper,true);
                label(692,344,c.english(),14,gold,true,serif,StringAlignmentNear);
                rect({692,364,78,30},0x2ef0cc80,15,0x80f0cc80,1.1f);
                label(731,379,ft.reversed?L"逆位":L"正位",14,gold,true);
                line(692,410,1108,410,border);
                left(692,438,ft.reversed?L"逆位关键词":L"正位关键词",14,dim);
                left(692,480,ft.reversed?c.reversedMotto():c.motto(),25,paper,true);
                left(692,524,v.hint,15,dim);
                if(!v.buttons.empty()) {
                    auto b=v.buttons.front();
                    button({692,568,240,56},b.code,b.label,true,L"",20,14);
                } else if(allUp) {
                    button({692,568,240,56},Deal,L"再抽一张",true,L"\uE72C",20,14);
                }
                if(!allUp) button({950,577,154,38},Deal,L"重新抽取",false,L"",15,10);
            }
        }
        label(600,706,three?L"过去 / 现在 / 未来  ·  三张牌阵  ·  不计胜负  ·  进度需手动保存":
                             L"单张指引  ·  解读型牌阵  ·  不计胜负  ·  进度需手动保存",13,dim);
        flushDebugCards();
        if(!a.toast.empty()) {
            rect({443,86,314,43},0xfff9e9c8,18);
            label(600,107,a.toast,16,dark,true);
        }
        if(a.dialog!=None) modal(session);
        else if(a.debugMode && a.debugMenu.open) debugPopup();
    }
};

class CardLayer : public Stage {
public:
    CardLayer(App& app,Graphics& graphics,int w,int h,const std::vector<CardRequest>& requests)
        : Stage(app,graphics) {
        a.scale=std::min(w/1200.f,h/740.f);
        a.dx=(w-1200*a.scale)/2;
        a.dy=(h-740*a.scale)/2;
        graphics.TranslateTransform(a.dx,a.dy);
        graphics.ScaleTransform(a.scale,a.scale);
        graphics.SetInterpolationMode(InterpolationModeNearestNeighbor);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        for(const auto& r:requests) sceneCard(r.visual,r.pose,r.dealOrder);
        flushDebugCards();
    }
};

class MenuScene : public Stage {
    void backdrop() {
        rect({26,26,1148,688},0,30,0x45ead194,1.5f);
        rect({32,32,1136,676},0,26,0x18ead194);
        for(float x:{29.f,1171.f}) diamond(x,370,5,0xadbfa877);
    }
    void brand() {
        GraphicsState state=g.Save();
        g.TranslateTransform(74,53);
        g.RotateTransform(-16);
        rect({-17,-17,27,37},0,4,gold,2);
        g.RotateTransform(30);
        rect({-8,-20,29,38},gold,4,0xff0c1b1c,2);
        label(6,-2,L"♠",24,dark,false,symbol);
        g.Restore(state);
        left(116,52,L"桌游工坊",24,paper,true);
        line(252,36,252,68,border);
        label(272,53,L"T A B L E T O P   G A M E   W O R K S H O P",12,gold,true,serif,StringAlignmentNear);
        label(1148,52,L"离线桌面桌游模拟器",14,dim,false,sans,StringAlignmentFar);
    }
    void footer(const Text& hint) {
        label(600,694,hint,13,dim);
    }
    void root() {
        label(600,166,L"桌游工坊",52,paper,true);
        label(600,226,L"T A B L E T O P   G A M E   W O R K S H O P",16,gold,true,serif);
        label(600,266,L"选择一张牌桌，开始你的回合",16,0xffbfd8d0);
        for(int d:{-1,1}) {
            line(600+d*168,302,600+d*252,302,0x70f7d592);
            diamond(600+d*160,302,3,0xbbf7d592);
            diamond(600+d*260,302,2,0xbbf7d592);
        }
        button({420,326,360,66},OpenPlay,L"开始游戏",true,L"\uE768",21,16);
        button({420,412,360,66},OpenHistory,L"历史记录",false,L"\uE81C",21,16);
        button({420,498,360,66},OpenSettings,L"设置",false,L"\uE713",21,16);
        button({420,584,360,66},OpenExit,L"退出游戏",false,L"\uE8BB",21,16);
        footer(L"离线运行  ·  进度需手动保存  ·  Esc 退出");
        if(a.dialog==OpenExit) quit();
    }
    void quit() {
        a.targets.clear();
        rect({0,0,1200,740},0xad030c0e);
        rect({330,238,540,256},0xff173331,20,0x807faba0);
        left(366,283,L"退出桌游工坊？",23,gold,true);
        left(366,336,L"未手动保存的进度将不会保留。",17,paper);
        button({428,412,154,48},Close,L"取消",false);
        button({618,412,154,48},Confirm,L"退出",true);
    }
    void speedSlider(const Box& track,int index,bool enabled) {
        const float cy=track.y+track.h*.5f;
        const float x0=track.x+14.f,x1=track.x+track.w-14.f;
        rect({track.x,cy-3,track.w,6},enabled?0x50142624:0x30142624,3);
        index=std::max(0,std::min(4,index));
        if(enabled && index>0) rect({x0,cy-3,(x1-x0)*float(index)/4.f,6},gold,3);
        for(int i=0;i<5;i++) {
            float x=x0+(x1-x0)*float(i)/4.f;
            const bool current=i==index;
            if(enabled) {
                if(current) {
                    circle(x,cy,9,0x33ffd490);
                    circle(x,cy,5.5f,gold,0xfffff0c8);
                } else circle(x,cy,4,0xff24413d,0xff71938a);
            } else {
                circle(x,cy,current?6.f:4.f,current?0xff758b84:0xff405954,0xff93a7a1);
            }
        }
    }
    void settingsPage() {
        const bool enabled=!a.speed.reduceMotion;
        const int deal=std::max(0,std::min(4,a.speed.deal));
        const int flip=std::max(0,std::min(4,a.speed.flip));
        static const wchar_t* const multipliers[]={L"0.80×",L"0.90×",L"1.00×",L"1.10×",L"1.25×"};
        const Box dealTrack={520,236,360,32},flipTrack={520,336,360,32};
        const Ink dead=0xff708882;
        button({986,32,164,42},Back,L"主界面",false,L"\uE72B",15,10);
        label(600,124,L"设置",40,paper,true);
        label(600,162,L"SETTINGS",12,gold,true,serif);
        left(300,252,L"发牌速度",20,white,true);
        label(520,216,L"慢",12,enabled?dim:dead);
        label(880,216,L"快",12,enabled?dim:dead);
        speedSlider(dealTrack,deal,enabled);
        label(1090,252,multipliers[deal],18,enabled?gold:dim,true);
        left(520,286,L"同时调整每张牌的移动时长与错峰间隔",14,dim);
        left(300,352,L"翻牌速度",20,white,true);
        label(520,316,L"慢",12,enabled?dim:dead);
        label(880,316,L"快",12,enabled?dim:dead);
        speedSlider(flipTrack,flip,enabled);
        label(1090,352,to_wstring(kFlipSpeedMs[flip])+L" ms",18,enabled?gold:dim,true);
        left(520,386,L"影响翻开、落位翻牌与调试 Flip",14,dim);
        left(300,452,L"减少动态效果",20,white,true);
        button({930,434,140,36},ToggleReduceMotion,a.speed.reduceMotion?L"开":L"关",
               a.speed.reduceMotion,L"",15,10);
        left(520,486,L"开启后牌直接显示最终状态；调试菜单仍可预览动画",14,dim);
        button({515,565,170,48},ResetSettings,L"恢复默认",false);
        footer(L"更改立即生效，松开或离开时保存  ·  减少动态效果开启时滑条暂不可用");
    }
    void picker() {
        button({1014,32,134,42},Back,L"主界面",false,L"\uE72B",15,10);
        label(600,118,L"选择游戏",36,paper,true);
        label(600,158,L"S E L E C T   A   G A M E",12,gold,true,serif);
        label(600,195,a.historyMode?
              L"历史记录  ·  选择一款游戏，查看它独立保存的记录":
              L"开始游戏  ·  选择一款游戏，进入对应牌桌",15,dim);
        size_t n=catalog().size();
        if(!n) {
            label(600,370,L"暂无可用的游戏",20,dim);
            footer(L"Esc 返回主界面");
            return;
        }
        int cols=int(n<3?n:3);
        int rows=int((n+size_t(cols)-1)/size_t(cols));
        float gap=28.f;
        float cw=cols==1?380.f:cols==2?360.f:300.f;
        float ch=rows==1?322.f:210.f;
        float top=rows==1?244.f:236.f;
        for(size_t i=0;i<n;i++) {
            int row=int(i)/cols,col=int(i)%cols;
            int inRow=cols;
            if(row==rows-1 && n%size_t(cols)) inRow=int(n%size_t(cols));
            float total=inRow*cw+(inRow-1)*gap;
            float x0=(1200-total)/2;
            Box b={x0+(cw+gap)*col,top+row*(ch+18),cw,ch};
            gameCard(b,i);
        }
        footer(a.historyMode?
               L"点击卡片查看该游戏的历史记录  ·  Esc 返回主界面":
               L"点击卡片进入牌桌  ·  Esc 返回主界面");
    }
    void gameCard(Box b,size_t i) {
        const Rules& r=catalog()[i];
        bool hot=target(b,PickGame+int(i));
        bool compact=b.h<260;
        float cx=b.x+b.w/2;
        rect({b.x,b.y+5,b.w,b.h},0x30000000,20);
        rect(b,hot?0xf01b3e38:0xe6142e2b,20,hot?0xffffd490:0x3cc1e0cf,1.4f);
        float tile=compact?58:86;
        rect({cx-tile/2,b.y+(compact?16:30),tile,tile},0xff0b1d1d,compact?16:22,0x78e7c17d,1.2f);
        label(cx,b.y+(compact?45:73),r.emblem,compact?28:42,gold,false,symbol);
        label(cx,b.y+(compact?98:148),r.title,compact?22:27,paper,true);
        label(cx,b.y+(compact?125:183),r.english,compact?10:12,gold,true,serif);
        label(cx,b.y+(compact?153:216),r.summary,compact?12:15,0xffbfd8d0);
        line(b.x+(compact?24:40),b.y+(compact?177:252),b.x+b.w-(compact?24:40),b.y+(compact?177:252),0x35c1e0cf);
        label(cx,b.y+(compact?191:287),a.historyMode?L"查看历史  →":L"进入牌桌  →",compact?13:16,hot?paper:gold,true);
    }
    void history() {
        const Rules& r=catalog().at(a.historyGame);
        const Session& s=a.work.at(a.historyGame);
        Stats st=s.stats();
        Outcome out=s.game().result();
        const std::vector<Text>& log=s.game().log();
        View hv=s.game().view();
        static const wchar_t* const positions[]={L"过去",L"现在",L"未来"};
        static const wchar_t* const englishPositions[]={L"PAST",L"PRESENT",L"FUTURE"};
        bool tarot=!hv.tarot.empty();
        int count=int(hv.tarot.size());
        TarotPlacementView tp;
        if(tarot) tp=hv.tarot.front();
        button({986,32,164,42},Back,L"选择游戏",false,L"\uE72B",15,10);
        label(600,116,r.title+L"  ·  历史记录",34,paper,true);
        label(600,156,r.english+L"  ·  HISTORY",12,gold,true,serif);
        label(600,190,tarot?L"牌阵不设胜负，保留当前牌面与本局操作记录":
                             L"该游戏的累计战绩与本局操作记录独立保存",15,dim);

        const float px=72,py=224,pw=338,ph=396;
        rect({px,py+5,pw,ph},0x28000000,20);
        rect({px,py,pw,ph},0xe6142e2b,20,0x3cc1e0cf,1.4f);
        if(tarot) {
            label(px+32,py+40,L"✦",22,gold,false,symbol);
            left(px+56,py+40,L"当前指引",18,white,true);
            label(px+pw-28,py+41,L"不计胜负",13,dim,false,sans,StringAlignmentFar);
            if(count==1) {
                if(tp.card<0) {
                    ring(px+pw/2,py+175,40,0x55c7a65e,1.0f);
                    label(px+pw/2,py+175,L"尚未抽牌",20,paper,true);
                    label(px+pw/2,py+247,L"等待抽取一张大阿卡纳",14,dim);
                } else if(!tp.faceUp) {
                    ring(px+pw/2,py+175,40,0x55c7a65e,1.0f);
                    label(px+pw/2,py+175,L"牌背朝上",22,paper,true);
                    label(px+pw/2,py+247,L"已抽取，尚未翻开",14,dim);
                } else {
                    TarotCard c(tp.card);
                    label(px+pw/2,py+130,c.name(),41,paper,true);
                    label(px+pw/2,py+181,c.english(),13,gold,true,serif);
                    rect({px+pw/2-38,py+210,76,30},0x2ef0cc80,15,0x80f0cc80,1.1f);
                    label(px+pw/2,py+225,tp.reversed?L"逆位":L"正位",14,gold,true);
                    label(px+pw/2,py+285,tp.reversed?c.reversedMotto():c.motto(),18,0xffbfd8d0);
                }
            } else {
                for(int i=0;i<3 && i<count;i++) {
                    const TarotPlacementView& slot=hv.tarot[i];
                    const float top=py+68+86*i;
                    left(px+30,top+12,Text(positions[i])+L" · "+englishPositions[i],12,gold,true);
                    const bool up=slot.card>=0 && slot.faceUp;
                    label(px+pw-28,top+13,up?(slot.reversed?L"逆位":L"正位"):L"未翻开",12,
                          up?gold:dim,false,sans,StringAlignmentFar);
                    if(slot.card<0) {
                        left(px+30,top+40,L"尚未抽牌",21,dim,true);
                        left(px+30,top+66,L"等待抽取",13,dim);
                    } else if(!slot.faceUp) {
                        left(px+30,top+40,L"牌背朝上",21,dim,true);
                        left(px+30,top+66,L"尚未翻开",13,dim);
                    } else {
                        TarotCard c(slot.card);
                        left(px+30,top+40,c.name(),21,paper,true);
                        left(px+30,top+66,slot.reversed?c.reversedMotto():c.motto(),13,0xffbfd8d0);
                    }
                    if(i<count-1 && i<2) line(px+28,top+84,px+pw-28,top+84,border);
                }
            }
            line(px+28,py+360,px+pw-28,py+360,border);
            label(px+pw/2,py+383,L"解读型牌阵不统计胜平负",13,dim);
        } else {
            glyph(px+32,py+40,L"\uECA7",19,gold);
            left(px+56,py+40,L"对局战绩",18,white,true);
            label(px+pw-28,py+41,to_wstring(st.total())+L" 局",14,dim,false,sans,StringAlignmentFar);
            int count[]={st.win,st.draw,st.loss};
            Ink colors[]={0xff86dfba,white,0xffff9b8b};
            for(int i=0;i<3;i++) {
                float x=px+58+111*i;
                if(i) line(x-55.5f,py+86,x-55.5f,py+130,border);
                label(x,py+102,to_wstring(count[i]),38,colors[i],true,L"Segoe UI");
                label(x,py+143,Text(1,L"胜平负"[i]),14,dim);
            }
            line(px+28,py+174,px+pw-28,py+174,border);
            label(px+pw/2,py+204,L"胜率",14,dim);
            int total=st.total(),rate=total?int(st.win*100.0/total+.5):0;
            label(px+pw/2,py+250,total?to_wstring(rate)+L"%":L"—",42,gold,true,L"Segoe UI");
            label(px+pw/2,py+292,L"按已结束的对局统计",13,dim);
            float barW=230,bx=px+(pw-barW)/2,by=py+324;
            rect({bx,by,barW,8},0x40000000,4);
            if(st.win) rect({bx,by,std::max(4.f,barW*st.win/total),8},0xff86dfba,4);
            left(px+30,py+364,L"每个游戏单独统计",13,dim);
        }

        const float rx=438,ry=224,rw=690,rh=396;
        rect({rx,ry+5,rw,rh},0x28000000,20);
        rect({rx,ry,rw,rh},0xe6142e2b,20,0x3cc1e0cf,1.4f);
        glyph(rx+32,ry+40,L"\uE81C",19,gold);
        left(rx+56,ry+40,L"本局记录",18,white,true);
        int n=int(log.size()),take=8,start=std::max(0,n-take);
        Text meta=n>take?L"共 "+to_wstring(n)+L" 条  ·  显示最近 "+to_wstring(take)+L" 条":
                          L"共 "+to_wstring(n)+L" 条";
        label(rx+rw-32,ry+41,meta,13,dim,false,sans,StringAlignmentFar);
        Text state;
        if(tarot) {
            if(count==1) {
                state=out==Playing?(tp.card<0?L"等待抽取":L"已抽牌，等待翻开"):
                                    L"最近一次：已翻开";
            } else {
                const bool anyDrawn=count>0 && hv.tarot[0].card>=0;
                int up=0;
                for(int i=0;i<count;i++) if(hv.tarot[i].card>=0 && hv.tarot[i].faceUp) up++;
                if(!anyDrawn) state=L"等待抽取";
                else if(out==Playing && up<count) state=L"已翻开 "+to_wstring(up)+L" / "+to_wstring(count)+L" 张，等待翻开";
                else state=L"最近一次：已全部翻开";
            }
        } else {
            state=out==Playing?L"当前对局进行中":out==Won?L"最近一局：你赢了":
                  out==Draw?L"最近一局：平局":L"最近一局：对手获胜";
        }
        circle(rx+36,ry+80,4,out==Playing?0xff86e6b4:gold);
        left(rx+48,ry+80,state,14,out==Playing?dim:paper);
        line(rx+32,ry+108,rx+rw-32,ry+108,border);
        if(!n) label(rx+rw/2,ry+245,L"暂无操作记录",16,dim);
        int shown=std::min(n,8);
        if(shown>1) line(rx+36,ry+140,rx+36,ry+140+30*(shown-1),border);
        for(int k=0;k<shown;k++) {
            int i=start+k;
            float y=ry+140+30*k;
            if(i==n-1) circle(rx+36,y,7,0x22ffce81);
            circle(rx+36,y,i==n-1?4:3,i==n-1?gold:0xff63817b);
            left(rx+54,y,log[i],14,i==n-1?paper:dim);
        }
        footer(L"历史记录按游戏分别保留  ·  Esc 返回选择游戏");
    }
public:
    MenuScene(App& app,Graphics& graphics,int w,int h) : Stage(app,graphics) {
        a.targets.clear();
        a.scale=std::min(w/1200.f,h/740.f);
        a.dx=(w-1200*a.scale)/2;
        a.dy=(h-740*a.scale)/2;
        a.drawWorldBase(g,w,h,1);
        g.TranslateTransform(a.dx,a.dy);
        g.ScaleTransform(a.scale,a.scale);
        a.applyPatchClip(g);
        backdrop();
        brand();
        if(app.page==Page::Select) picker();
        else if(app.page==Page::History) history();
        else if(app.page==Page::Settings) settingsPage();
        else root();
    }
};

static void drawSceneDirect(App& a,Graphics& g,int w,int h) {
    if(a.page==Page::Table) {
        const Game& game=a.work.active().game();
        View view=a.debugMode ? game.debugView() : game.view();
        if(view.tarot.empty()) {
            Scene scene(a,g,w,h);
        } else {
            TarotScene scene(a,g,w,h);
        }
    } else {
        MenuScene scene(a,g,w,h);
    }
}

bool App::patchStaticFrame() {
    if(!staticFrameValid || !staticFrame || staticFrameW<=0 || staticFrameH<=0) return false;
    std::vector<Box> dirty;
    bool need=false;
    auto addLogical=[&](Box b) {
        float x0=std::max(0.f,b.x),y0=std::max(0.f,b.y);
        float x1=std::min(1200.f,b.x+b.w),y1=std::min(740.f,b.y+b.h);
        if(x1>x0 && y1>y0) dirty.push_back({x0,y0,x1-x0,y1-y0});
    };
    if(hoverPatchPending) {
        bool found=false;
        for(const auto& t:staticTargets) if(t.cmd==staticFrameHot || t.cmd==hot) {
            addLogical({t.box.x-16.f,t.box.y-16.f,t.box.w+32.f,t.box.h+32.f});
            found=true;
        }
        if(!found && staticFrameHot!=hot) return false;
        need=true;
    }
    if(settingsDealPatch) {
        addLogical({520,238,360,28});
        addLogical({1040,232,100,42});
        need=true;
    }
    if(settingsFlipPatch) {
        addLogical({520,338,360,28});
        addLogical({1040,332,100,42});
        need=true;
    }
    if(dragPatchPending) { addLogical(dragPatchBox); need=true; }
    if(!need) return false;
    const int W=staticFrameW,H=staticFrameH;
    const float sc=std::min(W/1200.f,H/740.f);
    const float ox=(W-1200*sc)/2,oy=(H-740*sc)/2;
    const bool fullWorld=!(page==Page::Table && work.active().game().view().tarot.empty());
    const bool worldOk=fullWorld?(worldFullW==W && worldFullH==H && worldFull!=nullptr)
                                :(worldTableW==W && worldTableH==H && worldTable!=nullptr);
    if(!worldOk) return false;
    Bitmap* world=fullWorld?worldFull.get():worldTable.get();
    struct PixelPatch { int x0,y0,x1,y1; };
    std::vector<PixelPatch> pixels;
    double area=0;
    for(const auto& b:dirty) {
        int x0=std::max(0,int(std::floor(ox+b.x*sc)));
        int y0=std::max(0,int(std::floor(oy+b.y*sc)));
        int x1=std::min(W,int(std::ceil(ox+(b.x+b.w)*sc)));
        int y1=std::min(H,int(std::ceil(oy+(b.y+b.h)*sc)));
        if(x1<=x0 || y1<=y0) continue;
        pixels.push_back({x0,y0,x1,y1});
        area+=double(x1-x0)*double(y1-y0);
    }
    if(pixels.empty() || area>0.55*double(W)*double(H)) return false;
    Graphics sg(staticFrame.get());
    sg.SetInterpolationMode(InterpolationModeNearestNeighbor);
    sg.SetPixelOffsetMode(PixelOffsetModeHalf);
    for(const auto& p:pixels)
        sg.DrawImage(world,Rect(p.x0,p.y0,p.x1-p.x0,p.y1-p.y0),p.x0,p.y0,p.x1-p.x0,p.y1-p.y0,UnitPixel);
    if(dragPatchPending) {
        // The dragged card is in motion; use cheap nearest-neighbour sampling
        // for the small dirty region and rebuild a clean full frame on release.
        sg.SetPixelOffsetMode(PixelOffsetModeHalf);
        sg.SetInterpolationMode(InterpolationModeNearestNeighbor);
    } else {
        sg.SetPixelOffsetMode(PixelOffsetModeDefault);
        sg.SetInterpolationMode(InterpolationModeDefault);
    }
    patchBoxes.clear();
    for(const auto& p:pixels)
        patchBoxes.push_back({(p.x0-ox)/sc,(p.y0-oy)/sc,(p.x1-p.x0)/sc,(p.y1-p.y0)/sc});
    patchActive=true;
    drawSceneDirect(*this,sg,W,H);
    patchActive=false;
    patchBoxes.clear();
    staticTargets=targets;
    staticHits=cardHits;
    staticFrameHot=hot;
    clearPatchPending();
    return true;
}

bool App::renderCached(Graphics& g,int w,int h) {
    const bool animating=motion.active || dealMotion.active;
    const bool overlay=!toast.empty() || dialog!=None || (debugMode && debugMenu.open);
    if(animating && overlay) {
        drawSceneDirect(*this,g,w,h);
        return false;
    }
    if(!animating) {
        const bool pending=hoverPatchPending || settingsDealPatch || settingsFlipPatch || dragPatchPending;
        if(staticFrameValid && staticFrameW==w && staticFrameH==h && pending) {
            if(!patchStaticFrame()) invalidateChromeCache();
        }
        if(!staticFrameValid || staticFrameW!=w || staticFrameH!=h) {
            std::unique_ptr<Bitmap> img(new Bitmap(w,h,PixelFormat32bppPARGB));
            {
                Graphics ig(img.get());
                drawSceneDirect(*this,ig,w,h);
            }
            staticFrame=std::move(img);
            staticFrameW=w;
            staticFrameH=h;
            staticFrameValid=true;
            staticTargets=targets;
            staticHits=cardHits;
            chromeFrameValid=false;
            staticFrameHot=hot;
            clearPatchPending();
        }
        g.DrawImage(staticFrame.get(),0,0);
        targets=staticTargets;
        cardHits=staticHits;
        return true;
    }
    if(!chromeFrameValid || chromeFrameW!=w || chromeFrameH!=h) {
        std::unique_ptr<Bitmap> img(new Bitmap(w,h,PixelFormat32bppPARGB));
        capturedCards.clear();
        captureChrome=true;
        {
            Graphics ig(img.get());
            drawSceneDirect(*this,ig,w,h);
        }
        captureChrome=false;
        chromeFrame=std::move(img);
        chromeCards=capturedCards;
        chromeTargets=targets;
        chromeFrameW=w;
        chromeFrameH=h;
        chromeFrameValid=true;
    }
    g.DrawImage(chromeFrame.get(),0,0);
    targets=chromeTargets;
    {
        CardLayer layer(*this,g,w,h,chromeCards);
    }
    return true;
}

static App* app=nullptr;
static LRESULT CALLBACK window(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    App& a=*app;
    switch(msg) {
    case WM_GETMINMAXINFO: {
        auto info=reinterpret_cast<MINMAXINFO*>(lp);
        info->ptMinTrackSize={840,560};
        return 0;
    }
    case WM_SIZE:
        if(app && wp!=SIZE_MINIMIZED) {
            a.handleResize();
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        return 0;
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        RECT r;
        GetClientRect(hwnd,&r);
        double paintStart=monotonicMs();
        if(r.right && r.bottom) {
            if(!a.backBuffer || a.backBufferW!=r.right || a.backBufferH!=r.bottom) {
                a.backBuffer.reset(new Bitmap(r.right,r.bottom,PixelFormat32bppPARGB));
                a.backBufferW=r.right;
                a.backBufferH=r.bottom;
            }
            {
                Graphics graphics(a.backBuffer.get());
                a.renderCached(graphics,r.right,r.bottom);
            }
            a.lastPaintMs=monotonicMs()-paintStart;
            double presentStart=monotonicMs();
            // Blit the opaque 32bpp back buffer with GDI. Drawing the whole
            // bitmap through Graphics(dc).DrawImage costs ~25 ms per frame on
            // Windows 11 at 1522x938; a direct DIB blit is typically ~1 ms.
            BitmapData bits={};
            Rect area(0,0,r.right,r.bottom);
            if(a.backBuffer->LockBits(&area,ImageLockModeRead,PixelFormat32bppPARGB,&bits)==Ok) {
                BITMAPINFO bmi={};
                bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
                bmi.bmiHeader.biWidth=r.right;
                bmi.bmiHeader.biHeight=-r.bottom;
                bmi.bmiHeader.biPlanes=1;
                bmi.bmiHeader.biBitCount=32;
                bmi.bmiHeader.biCompression=BI_RGB;
                SetDIBitsToDevice(dc,0,0,r.right,r.bottom,0,0,0,r.bottom,bits.Scan0,&bmi,DIB_RGB_COLORS);
                a.backBuffer->UnlockBits(&bits);
            }
            a.lastPresentMs=monotonicMs()-presentStart;
        }
        else a.lastPresentMs=0;
        EndPaint(hwnd,&ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if(a.settingsDrag) {
            a.settingsPointerMove(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        if(a.debugDrag.pressed) {
            a.debugPointerMove(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
            SetCursor(LoadCursor(nullptr,IDC_SIZEALL));
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        int cmd=a.locate(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        SetCursor(LoadCursor(nullptr,cmd==None?IDC_ARROW:IDC_HAND));
        if(cmd!=a.hot) {
            int oldHot=a.hot;
            a.hot=cmd;
            a.hoverChanged(oldHot,cmd);
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x=GET_X_LPARAM(lp),y=GET_Y_LPARAM(lp);
        if(a.settingsPointerDown(x,y)) {
            SetCapture(hwnd);
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        if(a.debugPointerDown(x,y)) {
            SetCapture(hwnd);
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        a.run(hwnd,a.locate(x,y));
        InvalidateRect(hwnd,nullptr,FALSE);
        UpdateWindow(hwnd);
        return 0;
    }
    case WM_LBUTTONUP:
        if(a.settingsDrag) {
            a.settingsPointerUp();
            ReleaseCapture();
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        if(a.debugDrag.pressed) {
            a.debugPointerUp(hwnd);
            ReleaseCapture();
            InvalidateRect(hwnd,nullptr,FALSE);
            UpdateWindow(hwnd);
            return 0;
        }
        return DefWindowProcW(hwnd,msg,wp,lp);
    case WM_CAPTURECHANGED:
        a.settingsPointerUp();
        a.debugCancelDrag();
        return 0;
    case WM_RBUTTONUP:
        if(a.debugRightClick(GET_X_LPARAM(lp),GET_Y_LPARAM(lp))) InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    case WM_MOUSEWHEEL:
        if(a.page==Page::Table && a.dialog==None) {
            int limit=std::max(0,int(a.work.active().game().log().size())-8);
            a.scroll=std::max(0,std::min(limit,a.scroll+(GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1)));
            a.invalidateChromeCache();
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        if(wp==VK_ESCAPE && a.debugDrag.pressed) {
            a.debugCancelDrag();
            ReleaseCapture();
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        if(wp==VK_ESCAPE && a.dialog!=None) a.run(hwnd,Close);
        else if(wp==VK_ESCAPE && a.dialog==None && a.debugMenu.open) a.closeDebugMenu();
        else if(a.dialog==None && !(lp&(1<<30))) {
            if(a.page==Page::Main && wp==VK_ESCAPE) a.run(hwnd,OpenExit);
            else if(a.page!=Page::Table && wp==VK_ESCAPE) a.run(hwnd,Back);
            else if(a.page==Page::Table) {
                if(wp==VK_F1) a.run(hwnd,Help);
                if(GetKeyState(VK_CONTROL)<0 && wp=='S') a.run(hwnd,Save);
                if(GetKeyState(VK_CONTROL)<0 && wp=='O') a.run(hwnd,Load);
            }
        }
        InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    case WM_TIMER:
        if(wp==1) {
            KillTimer(hwnd,1);
            a.toast.clear();
            a.invalidateChromeCache();
            InvalidateRect(hwnd,nullptr,FALSE);
            return 0;
        }
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static int launch(HINSTANCE h,int show,bool demo=false,bool debug=false,bool frameLogging=false) {
    App state;
    state.debugMode=debug;
    {
        wchar_t logPath[1024]={};
        DWORD len=GetEnvironmentVariableW(L"CARDWORKSHOP_FRAMELOG",logPath,1024);
        if(len==0 || len>=1024) {
            if(frameLogging) {
                wchar_t exePath[MAX_PATH]={};
                GetModuleFileNameW(nullptr,exePath,MAX_PATH);
                Text exe(exePath);
                Text dir=exe.substr(0,exe.find_last_of(L"\\/")+1);
                Text path=dir+L"frame_log.csv";
                logPath[0]=0;
                wcsncpy(logPath,path.c_str(),1023);
            } else logPath[0]=0;
        }
        if(logPath[0]) state.openFrameLog(Text(logPath));
    }
    if(demo) {
        state.work=Workshop(42);
        state.work.select(0);
        state.work.active().act(StartDeal);
        state.work.select(1);
        state.work.active().act(StartDeal);
        state.work.select(0);
        state.file+=L".demo";
        state.page=Page::Table;
    }
    app=&state;
    WNDCLASSW wc={};
    wc.lpfnWndProc=window;
    wc.hInstance=h;
    wc.lpszClassName=L"CardWorkshopWindow";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    wc.hIcon=LoadIcon(nullptr,IDI_APPLICATION);
    RegisterClassW(&wc);
    RECT area;
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    float size=std::min(1.3f,std::min((area.right-area.left-50)/1200.f,(area.bottom-area.top-80)/740.f));
    RECT rect={0,0,LONG(1200*size),LONG(740*size)};
    AdjustWindowRect(&rect,WS_OVERLAPPEDWINDOW,FALSE);
    int w=rect.right-rect.left,hgt=rect.bottom-rect.top;
    Text title=L"桌游工坊  ·  Tabletop Game Workshop";
    if(debug) title+=L"  ·  DEBUG";
    HWND hwnd=CreateWindowW(wc.lpszClassName,title.c_str(),WS_OVERLAPPEDWINDOW,
        (area.left+area.right-w)/2,(area.top+area.bottom-hgt)/2,w,hgt,nullptr,nullptr,h,nullptr);
    if(!hwnd) return 1;
    ShowWindow(hwnd,show);
    // Animation is driven by the real elapsed time and a steady 60 Hz target.
    // When DWM composition is available, DwmFlush aligns presentation to the
    // compositor; otherwise a high-resolution waitable timer paces frames.
    typedef HRESULT (WINAPI *DwmFlushProc)();
    typedef HRESULT (WINAPI *DwmCompositionProc)(BOOL*);
    HMODULE dwmLib=LoadLibraryW(L"dwmapi.dll");
    DwmFlushProc dwmFlush=nullptr;
    bool dwmReady=false;
    if(dwmLib) {
        dwmFlush=reinterpret_cast<DwmFlushProc>(reinterpret_cast<void*>(GetProcAddress(dwmLib,"DwmFlush")));
        DwmCompositionProc composition=reinterpret_cast<DwmCompositionProc>(reinterpret_cast<void*>(GetProcAddress(dwmLib,"DwmIsCompositionEnabled")));
        BOOL enabled=FALSE;
        if(dwmFlush && composition && SUCCEEDED(composition(&enabled)) && enabled) dwmReady=true;
    }
    const DWORD kHighResolutionTimer=0x00000002UL;
    HANDLE frameWait=CreateWaitableTimerExW(nullptr,nullptr,kHighResolutionTimer,TIMER_ALL_ACCESS);
    auto waitForFrame=[&](double targetMs) {
        double remaining=targetMs-monotonicMs();
        if(remaining<=0.25) return;
        if(frameWait) {
            LARGE_INTEGER due;
            due.QuadPart=-LONGLONG(std::ceil(remaining*10000.0));
            if(SetWaitableTimer(frameWait,&due,0,nullptr,nullptr,FALSE)) {
                MsgWaitForMultipleObjects(1,&frameWait,FALSE,INFINITE,QS_ALLINPUT);
                return;
            }
        }
        DWORD ms=DWORD(std::max(1.0,std::ceil(remaining)));
        MsgWaitForMultipleObjects(0,nullptr,FALSE,ms,QS_ALLINPUT);
    };
    const double frameInterval=1000.0/60.0;
    double nextFrame=monotonicMs();
    double prevLoopTick=0;
    bool paused=false,running=true;
    MSG msg={};
    while(running) {
        while(PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
            if(msg.message==WM_QUIT) { running=false; break; }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if(!running) break;
        if(!state.animationActive()) {
            paused=false;
            WaitMessage();
            continue;
        }
        bool visible=IsWindowVisible(hwnd) && !IsIconic(hwnd);
        if(!visible) {
            if(!paused) {
                paused=true;
                state.resyncAnimationClock(monotonicMs());
            }
            WaitMessage();
            continue;
        }
        double now=monotonicMs();
        if(paused) {
            paused=false;
            state.resyncAnimationClock(now);
            nextFrame=now;
        }
        if(now+0.25<nextFrame) {
            waitForFrame(nextFrame);
            continue;
        }
        double deadlineLate=now-nextFrame;
        double tickDt=prevLoopTick>0 ? now-prevLoopTick : 0;
        prevLoopTick=now;
        state.tickAnimations(now);
        double updateStart=monotonicMs();
        InvalidateRect(hwnd,nullptr,FALSE);
        UpdateWindow(hwnd);
        double updateEnd=monotonicMs();
        double flushStart=monotonicMs();
        if(dwmFlush && dwmReady && state.animationActive()) {
            if(FAILED(dwmFlush())) dwmReady=false;
        }
        double flushEnd=monotonicMs();
        // When DWM composition is available, DwmFlush returns at the next
        // composition/vblank, so the flush-end timestamp is the closest
        // user-space approximation of when the frame actually becomes visible.
        double gap=state.lastPresentedMs>0 ? flushEnd-state.lastPresentedMs : 0;
        state.lastPresentedMs=flushEnd;
        RECT cr;
        GetClientRect(hwnd,&cr);
        state.writeFrameLog(now,tickDt,updateEnd-updateStart,state.lastPaintMs,state.lastPresentMs,
                            flushEnd-flushStart,deadlineLate,gap,cr.right,cr.bottom);
        double after=monotonicMs();
        nextFrame+=frameInterval;
        if(nextFrame<after) nextFrame=after;
    }
    state.flushSettings();
    state.closeFrameLog();
    if(frameWait) CloseHandle(frameWait);
    if(dwmLib) FreeLibrary(dwmLib);
    app=nullptr;
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR args,int show) {
    SetProcessDPIAware();
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return 1;
    ui::Text command(args);
    bool demo=command.find(L"--demo")!=ui::Text::npos;
    bool debug=command.find(L"--debug")!=ui::Text::npos;
    bool frameLogging=command.find(L"--frame-log")!=ui::Text::npos;
    int result=ui::launch(h,show,demo,debug,frameLogging);
    Gdiplus::GdiplusShutdown(token);
    return result;
}
