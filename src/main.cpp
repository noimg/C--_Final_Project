#define UNICODE
#define _UNICODE
#include <windows.h>
#include "card_game.h"
#include <memory>
#include <sstream>

static std::unique_ptr<ICardGame> game;
static const int ID_HIT=101, ID_STAND=102, ID_NEW=103, ID_SAVE=104, ID_LOAD=105;
static HWND hitBtn, standBtn;

static std::wstring widen(const std::string& s) {
    return std::wstring(s.begin(), s.end());
}
static void addButton(HWND parent, const wchar_t* text, int id, int x, int y, int w) {
    CreateWindowW(L"BUTTON", text, WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON, x,y,w,38,parent,(HMENU)(INT_PTR)id,GetModuleHandleW(0),0);
}
static void refresh(HWND hwnd) {
    EnableWindow(hitBtn, game->canHit()); EnableWindow(standBtn, game->canStand()); InvalidateRect(hwnd,0,TRUE);
}
static void paintCards(HDC dc, const std::vector<Card>& cards, int x, int y) {
    for (std::size_t i=0;i<cards.size();++i) {
        RECT r={x+static_cast<int>(i)*76,y,x+62+static_cast<int>(i)*76,y+88};
        HBRUSH brush=CreateSolidBrush(RGB(255,255,255)); FillRect(dc,&r,brush); DeleteObject(brush);
        FrameRect(dc,&r,(HBRUSH)GetStockObject(GRAY_BRUSH));
        std::wstring label=widen(cards[i].label());
        SetTextColor(dc,(cards[i].suit==Suit::Hearts||cards[i].suit==Suit::Diamonds)?RGB(190,50,58):RGB(30,40,50));
        DrawTextW(dc,label.c_str(),-1,&r,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
    }
}
static void drawText(HDC dc, const std::wstring& s, int x,int y,int size,COLORREF color) {
    HFONT f=CreateFontW(size,0,0,0,FW_NORMAL,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
    HFONT old=(HFONT)SelectObject(dc,f); SetTextColor(dc,color); SetBkMode(dc,TRANSPARENT); TextOutW(dc,x,y,s.c_str(),(int)s.size()); SelectObject(dc,old); DeleteObject(f);
}
static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch(msg) {
    case WM_CREATE:
        hitBtn=CreateWindowW(L"BUTTON",L"Hit",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,38,370,112,38,hwnd,(HMENU)(INT_PTR)ID_HIT,GetModuleHandleW(0),0);
        standBtn=CreateWindowW(L"BUTTON",L"Stand",WS_CHILD|WS_VISIBLE|BS_PUSHBUTTON,160,370,112,38,hwnd,(HMENU)(INT_PTR)ID_STAND,GetModuleHandleW(0),0);
        addButton(hwnd,L"New round",ID_NEW,282,370,112); addButton(hwnd,L"Save",ID_SAVE,404,370,92); addButton(hwnd,L"Load",ID_LOAD,506,370,92);
        return 0;
    case WM_COMMAND:
        switch(LOWORD(wp)) {
        case ID_HIT: game->hit(); break;
        case ID_STAND: game->stand(); break;
        case ID_NEW: game->newRound(); break;
        case ID_SAVE: game->save("blackjack.save"); break;
        case ID_LOAD: game->load("blackjack.save"); break;
        } refresh(hwnd); return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps; HDC dc=BeginPaint(hwnd,&ps); RECT client; GetClientRect(hwnd,&client);
        HBRUSH bg=CreateSolidBrush(RGB(19,91,72)); FillRect(dc,&client,bg); DeleteObject(bg);
        drawText(dc,L"CARD TABLE  /  TWENTY-ONE",38,22,25,RGB(244,239,218));
        drawText(dc,L"DEALER     score  "+widen(game->dealerScore()),38,92,17,RGB(226,235,222));
        paintCards(dc,game->dealerCards(),38,124);
        drawText(dc,L"YOU     score  "+widen(game->playerScore()),38,235,17,RGB(226,235,222));
        paintCards(dc,game->playerCards(),38,266);
        const std::wstring status=widen(game->status());
        // Keep the outcome clear of the player's cards and the bottom controls.
        if (!status.empty()) {
            HFONT f=CreateFontW(30,0,0,0,FW_BOLD,FALSE,FALSE,FALSE,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");
            HFONT old=(HFONT)SelectObject(dc,f); SetTextColor(dc,RGB(255,226,137)); SetBkMode(dc,TRANSPARENT);
            RECT outcome={330,150,620,270};
            DrawTextW(dc,status.c_str(),-1,&outcome,DT_CENTER|DT_VCENTER|DT_WORDBREAK);
            SelectObject(dc,old); DeleteObject(f);
        }
        EndPaint(hwnd,&ps); return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE,LPWSTR,int show) {
    game.reset(new BlackjackGame());
    WNDCLASSW wc={}; wc.lpfnWndProc=windowProc; wc.hInstance=instance; wc.lpszClassName=L"CardSimulatorWindow"; wc.hCursor=LoadCursor(0,IDC_ARROW); wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
    RegisterClassW(&wc);
    HWND hwnd=CreateWindowW(wc.lpszClassName,L"Card Simulator — Twenty-One",WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX,CW_USEDEFAULT,CW_USEDEFAULT,650,470,0,0,instance,0);
    if (!hwnd) return 1;
    ShowWindow(hwnd,show); UpdateWindow(hwnd);
    MSG msg; while(GetMessageW(&msg,0,0,0)>0){TranslateMessage(&msg);DispatchMessageW(&msg);} return (int)msg.wParam;
}
