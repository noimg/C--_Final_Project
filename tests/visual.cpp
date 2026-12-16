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
    { Graphics g(&image); Scene draw(a,g,w,h); }
    CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
    assert(image.Save(file,&png,nullptr)==Ok);
}
int main() {
    GdiplusStartupInput input;
    ULONG_PTR token;
    assert(GdiplusStartup(&token,&input,nullptr)==Ok);
    {
        App a;
        a.work=Workshop(42);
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
    }
    assert(SetTimer(nullptr,0,500,closeTestWindow));
    assert(ui::launch(GetModuleHandleW(nullptr),SW_HIDE,true)==0 && closed);
    GdiplusShutdown(token);
    std::cout<<"PASS  12 GUI rendering, click regions, scaling, modal and cancellation\n";
}
