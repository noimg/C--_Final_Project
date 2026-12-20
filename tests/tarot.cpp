// Render the production tarot card painter into review sheets.
#include "../src/paint.h"
#include <cassert>
#include <iostream>
using namespace cards;
using namespace ui;

class TarotSheet : public Paint {
public:
    explicit TarotSheet(Graphics& target) : Paint(target) {}
    void sheet(int w,int h) {
        LinearGradientBrush bg(Point(0,0),Point(w,h),Color(255,11,48,43),Color(255,5,20,19));
        g.FillRectangle(&bg,0,0,w,h);
        rect({22,22,w-44.f,h-44.f},0,28,0x42ead194,1.5f);
        rect({29,29,w-58.f,h-58.f},0,24,0x16ead194);
        left(68,50,L"桌游工坊",19,gold,true);
        label(w-68,50,L"TAROT  ·  MAJOR ARCANA",12,dim,true,serif,StringAlignmentFar);
        line(68,75,w-68.f,75,0x32ead194);
        label(w/2.f,102,L"大阿卡纳 · 22 张牌面",37,paper,true);
        label(w/2.f,140,L"TWENTY-TWO MAJOR ARCANA  ·  GOLD LINE SERIES",12,gold,true,serif);

        const float scale=.57f,gapX=250.f,rowH=300.f;
        const float baseX=175.f,baseY=182.f;
        std::vector<TarotCard> pack=TarotCard::majorPack();
        for(size_t i=0;i<=pack.size();++i) {
            int row=int(i)/6,col=int(i)%6;
            float cx=baseX+(col+(row==3?.5f:0.f))*gapX;
            float top=baseY+row*rowH,cy=top+430*scale/2.f;
            if(i<pack.size()) {
                drawCard(CardVisual{CardKind::Tarot,pack[i].number(),true,false},
                         CardPose{cx,cy,scale});
                label(cx,top+264,to_wstring(i)+L"  "+pack[i].name(),14,paper,true);
                label(cx,top+283,pack[i].english(),9.2f,dim,false,serif);
            } else {
                drawCard(CardVisual{CardKind::Tarot,pack[0].number(),false,false},
                         CardPose{cx,cy,scale});
                label(cx,top+264,L"牌背  ·  CARD BACK",14,gold,true);
            }
        }
        label(w/2.f,h-38,L"程序化 GDI+ 矢量牌面  ·  米白 / 深绿 / 金色  ·  22 张正位 + 1 张牌背",12,dim);
    }
    void star(int w,int h) {
        LinearGradientBrush bg(Point(0,0),Point(w,h),Color(255,13,52,46),Color(255,5,20,19));
        g.FillRectangle(&bg,0,0,w,h);
        ring(w/2.f,h/2.f,238,0x24c7a65e,1.f);
        ring(w/2.f,h/2.f,252,0x14c7a65e,1.f);
        drawCard(CardVisual{CardKind::Tarot,17,true,false},
                 CardPose{w/2.f,h/2.f,1.82f});
    }
};

int main() {
    std::vector<TarotCard> pack=TarotCard::majorPack();
    assert(pack.size()==22);
    assert(pack[17].typeKey()=="tarot" && pack[17].name()==L"星星");
    assert(pack[17].english()==L"THE STAR" && pack[17].motto()==L"希望 · 灵感 · 指引");
    assert(pack[17].reversedMotto()==L"失望 · 迷茫 · 内耗");
    assert(pack[17].arcana()==TarotArcana::Major && pack[17].suit()==TarotSuit::None);
    bool rejected=false;
    try { TarotCard invalid(22); } catch(const std::out_of_range&) { rejected=true; }
    assert(rejected);

    GdiplusStartupInput input;
    ULONG_PTR token;
    assert(GdiplusStartup(&token,&input,nullptr)==Ok);
    {
        CLSID png={0x557cf406,0x1a04,0x11d3,{0x9a,0x73,0x00,0x00,0xf8,0x1e,0xf3,0x2e}};
        Bitmap preview(1600,1460,PixelFormat32bppARGB);
        { Graphics g(&preview); TarotSheet p(g); p.sheet(1600,1460); }
        assert(preview.Save(L"tarot-preview.png",&png,nullptr)==Ok);
        Bitmap star(540,900,PixelFormat32bppARGB);
        { Graphics g(&star); TarotSheet p(g); p.star(540,900); }
        assert(star.Save(L"tarot-star.png",&png,nullptr)==Ok);
    }
    GdiplusShutdown(token);
    std::cout<<"PASS  Tarot rendering: 22 Major Arcana + card back preview generated\n";
}
