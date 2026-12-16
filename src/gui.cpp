#include "paint.h"
#include <windowsx.h>
#include <random>
namespace ui {
enum Cmd { None=-1,Save=100,Load,Help,Deal,Close,Confirm,Tab=200 };
struct Target { Box box; int cmd; };
struct App {
    std::mt19937 rng;
    Workshop work;
    Text file,toast;
    int hot=None,dialog=None,scroll=0;
    std::vector<Target> targets;
    float scale=1,dx=0,dy=0;
    std::unique_ptr<Bitmap> felt;
    App() : rng(unsigned(GetTickCount()^GetCurrentProcessId()^GetMessageTime())),work(rng()) {
        wchar_t path[MAX_PATH]={};
        GetModuleFileNameW(nullptr,path,MAX_PATH);
        Text name(path);
        file=name.substr(0,name.find_last_of(L"\\/")+1)+L"workshop.sav";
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
    int locate(int x,int y) const {
        for(auto it=targets.rbegin();it!=targets.rend();++it)
            if(it->box.hit((x-dx)/scale,(y-dy)/scale)) return it->cmd;
        return None;
    }
    void run(HWND hwnd,int cmd) {
        if(cmd==None) return;
        Session& s=work.active();
        toast.clear();
        hot=None;
        if(cmd==Confirm) {
            cmd=dialog;
            dialog=None;
        } else if(cmd==Help || cmd==Load || (cmd==Deal && s.game().result()==Playing)) {
            dialog=cmd;
            return;
        }
        if(cmd==Close) { dialog=None; return; }
        if(cmd==Save) toast=work.save(file)?L"已保存两张牌桌":L"保存失败，请检查目录权限";
        else if(cmd==Load) toast=work.load(file)?L"已恢复两张牌桌":L"未找到有效存档，牌局未变";
        else if(cmd==Deal) s.deal(rng());
        else if(cmd>=Tab) work.select(size_t(cmd-Tab));
        else if(!s.act(cmd)) toast=L"当前不能这样出牌";
        if(!toast.empty()) SetTimer(hwnd,1,2400,nullptr);
        scroll=0;
    }
};
class Scene : public Paint {
    App& a;
    Session& session;
    View v;
    static constexpr int center=457;
    bool target(Box b,int cmd) {
        a.targets.push_back({b,cmd});
        return cmd==a.hot;
    }
    void button(Box b,int cmd,const Text& name,bool primary,const Text& ico=L"") {
        bool hot=target(b,cmd);
        Ink fg=primary?0xff302416:white;
        rect({b.x,b.y+3,b.w,b.h},0x28000000,12);
        rect(b,primary?(hot?0xffffe2ac:gold):(hot?0xff30534e:0xff1c3936),12,
             primary?0xffffdfac:0x658abbb2);
        float x=b.x+b.w/2,y=b.y+b.h/2;
        if(!ico.empty()) glyph(x-name.size()*8.7f-6,y,ico,17,fg);
        label(x+(ico.empty()?0:14),y,name,17,fg,true);
    }
    void header() {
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
        left(82,36,L"牌桌工坊",23,paper,true);
        line(215,24,215,50,border);
        float width=std::min(136.f,640.f/catalog().size());
        for(size_t i=0;i<catalog().size();++i) {
            float x=234+width*i;
            bool hot=target({x,0,width,74},Tab+int(i)), active=session.index()==i;
            if(hot) rect({x,3,width,68},0x0fffffff,9);
            label(x+width/2,37,catalog()[i].title,18,active?gold:hot?white:dim,true);
            if(active) rect({x+21,70,width-42,3},gold,1);
        }
        Text names[]={L"保存",L"读档",L"规则"};
        Text icons[]={L"\uE74E",L"\uE8E5",L"\uE897"};
        for(int i=0;i<3;i++) {
            float x=909+94*i;
            bool hot=target({x,15,88,44},Save+i);
            if(hot) rect({x,15,88,44},0x1affffff,9);
            glyph(x+21,37,icons[i],17,hot?gold:dim);
            left(x+39,37,names[i],15,white);
        }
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
        button({940,658,234,50},Deal,L"重新发牌",false,L"\uE72C");
    }
    void caption(float y,const Text& role,const Text& score,bool user) {
        glyph(center-66,y,user?L"\uE77B":L"\uE7EE",17,user?gold:dim);
        label(center-32,y,role,17,white,true);
        rect({center-2.f,y-14,80,28},0x5a051f1d,14,0x43bfdec6);
        label(center+38,y,score,15,gold,true);
    }
    void hand(const std::vector<int>& h,bool user) {
        if(h.empty()) return;
        float scale=v.trump>=0?.86f:1.f;
        float step=std::min(120*scale,(836.f-106*scale)/std::max(1,int(h.size())-1));
        for(size_t i=0;i<h.size();i++) {
            float x=center+step*(i-(h.size()-1)*.5f);
            float y=user?450:137;
            bool muted=false;
            if(user && !v.canPlay.empty()) {
                muted=!v.canPlay[i];
                if(!muted && target({x-53*scale,y-6,106*scale,148*scale+6},h[i])) y-=6;
            }
            card(x,y,scale,h[i],muted,user && a.hot==h[i] && a.hot>=0);
        }
    }
    void middle() {
        if(v.trump<0) {
            for(int i=3;i>=0;i--) card(100,289+i*3,.71f,-1);
            for(int d:{-1,1}) {
                line(center+d*148,340,center+d*246,340,0x70f7d592);
                diamond(center+d*142,340,4,0xbbf7d592);
                diamond(center+d*250,340,2,0xbbf7d592);
            }
            label(center,338,v.banner,24,0xcdecd69f,true,serif);
            label(center,373,v.hint,15,0xffacd0bc);
        } else {
            card(100,287,.68f,v.trump);
            label(263,335,v.banner,21,gold,true);
            label(263,365,v.hint,14,dim);
            label(691,334,Card(v.trump).name().substr(0,1),43,gold,false,symbol);
            label(691,372,L"本局王牌",15,dim);
            for(int i=0;i<2;i++) {
                float x=center+(i?49:-49);
                int id=i?v.right:v.left;
                if(id>=0) card(x,285,.7f,id);
                else rect({x-37,285,74,104},0x20000000,8,0x60b7dbbb);
                label(x,402,i?L"电脑":L"你",13,dim);
            }
        }
        label(100,413,v.stock,15,dim,true);
    }
    void modal() {
        a.targets.clear();
        rect({0,0,1200,740},0xad030c0e);
        bool help=a.dialog==Help;
        float x=318,y=help?151:247;
        rect({x,y,564,740-2*y},0xff173331,20,0x807faba0);
        left(x+36,y+45,help?session.rules().title+L"   ·   游戏规则":
            a.dialog==Load?L"恢复存档？":L"重新发牌？",23,gold,true);
        if(help) {
            int i=0;
            for(const auto& rule:session.rules().help) {
                diamond(x+41,y+106+39*i,3,gold);
                left(x+58,y+106+39*i++,rule,17);
            }
            button({x+196,516,172,47},Close,L"回到牌桌",true);
        } else {
            left(x+36,y+98,a.dialog==Load?L"两张牌桌都将回到上次保存时的状态。":L"本局进度将丢失，未完成的对局不计入战绩。",17);
            button({x+119,420,154,48},Close,L"取消",false);
            button({x+291,420,154,48},Confirm,L"确认",true);
        }
    }
public:
    Scene(App& app,Graphics& graphics,int w,int h)
        : Paint(graphics),a(app),session(a.work.active()),v(session.game().view()) {
        a.targets.clear();
        a.scale=std::min(w/1200.f,h/740.f);
        a.dx=(w-1200*a.scale)/2;
        a.dy=(h-740*a.scale)/2;
        g.Clear(Color(0xff091718));
        g.TranslateTransform(a.dx,a.dy);
        g.ScaleTransform(a.scale,a.scale);
        g.DrawImage(a.felt.get(),0,74,914,666);
        rect({18,92,878,630},0,56,0x45ead194,1.5f);
        rect({23,97,868,620},0,51,0x20ead194);
        for(float x:{20.5f,893.5f}) diamond(x,407,5,0xadbfa877);
        header();
        side();
        caption(114,v.opponent,v.topScore,false);
        hand(v.top,false);
        middle();
        caption(v.trump<0?419:428,L"你",v.bottomScore,true);
        hand(v.bottom,true);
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
        if(!a.toast.empty()) {
            rect({300,81,314,43},0xfff9e9c8,18);
            label(center,102,a.toast,16,dark,true);
        }
        if(a.dialog!=None) modal();
    }
};

static App* app=nullptr;
static LRESULT CALLBACK window(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    App& a=*app;
    switch(msg) {
    case WM_GETMINMAXINFO: {
        auto info=reinterpret_cast<MINMAXINFO*>(lp);
        info->ptMinTrackSize={840,560};
        return 0;
    }
    case WM_ERASEBKGND: return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc=BeginPaint(hwnd,&ps);
        RECT r;
        GetClientRect(hwnd,&r);
        if(r.right && r.bottom) {
            Bitmap buffer(r.right,r.bottom,PixelFormat32bppPARGB);
            {
                Graphics graphics(&buffer);
                Scene scene(a,graphics,r.right,r.bottom);
            }
            Graphics target(dc);
            target.DrawImage(&buffer,0,0);
        }
        EndPaint(hwnd,&ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int cmd=a.locate(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));
        SetCursor(LoadCursor(nullptr,cmd==None?IDC_ARROW:IDC_HAND));
        if(cmd!=a.hot) { a.hot=cmd; InvalidateRect(hwnd,nullptr,FALSE); }
        return 0;
    }
    case WM_LBUTTONDOWN:
        a.run(hwnd,a.locate(GET_X_LPARAM(lp),GET_Y_LPARAM(lp)));
        InvalidateRect(hwnd,nullptr,FALSE);
        UpdateWindow(hwnd);
        return 0;
    case WM_MOUSEWHEEL:
        if(a.dialog==None) {
            int limit=std::max(0,int(a.work.active().game().log().size())-8);
            a.scroll=std::max(0,std::min(limit,a.scroll+(GET_WHEEL_DELTA_WPARAM(wp)>0?1:-1)));
            InvalidateRect(hwnd,nullptr,FALSE);
        }
        return 0;
    case WM_KEYDOWN:
        if(wp==VK_ESCAPE && a.dialog!=None) a.run(hwnd,Close);
        else if(a.dialog==None && !(lp&(1<<30))) {
            if(wp==VK_F1) a.run(hwnd,Help);
            if(GetKeyState(VK_CONTROL)<0 && wp=='S') a.run(hwnd,Save);
            if(GetKeyState(VK_CONTROL)<0 && wp=='O') a.run(hwnd,Load);
        }
        InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    case WM_TIMER:
        KillTimer(hwnd,1);
        a.toast.clear();
        InvalidateRect(hwnd,nullptr,FALSE);
        return 0;
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
static int launch(HINSTANCE h,int show,bool demo=false) {
    App state;
    if(demo) {
        state.work=Workshop(42);
        state.file+=L".demo";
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
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"牌桌工坊  ·  Card Workshop",WS_OVERLAPPEDWINDOW,
        (area.left+area.right-w)/2,(area.top+area.bottom-hgt)/2,w,hgt,nullptr,nullptr,h,nullptr);
    if(!hwnd) return 1;
    ShowWindow(hwnd,show);
    MSG msg={};
    while(GetMessageW(&msg,nullptr,0,0)>0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
}
int WINAPI wWinMain(HINSTANCE h,HINSTANCE,PWSTR args,int show) {
    SetProcessDPIAware();
    Gdiplus::GdiplusStartupInput input;
    ULONG_PTR token;
    if(Gdiplus::GdiplusStartup(&token,&input,nullptr)!=Gdiplus::Ok) return 1;
    int result=ui::launch(h,show,ui::Text(args)==L"--demo");
    Gdiplus::GdiplusShutdown(token);
    return result;
}
