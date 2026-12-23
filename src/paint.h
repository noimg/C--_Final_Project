#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <algorithm>
#include <map>
#include <memory>
#include "table.h"

namespace ui {
using namespace Gdiplus;
using namespace cards;
using Ink = unsigned;
const Ink paper=0xfffaf7ed, gold=0xffffd490, dim=0xffa6bfba, white=0xfff4f8f4;
const Ink border=0x36c1e0cf, dark=0xff102423, red=0xffcb3944, black=0xff17232e;
const Ink tarotPaper=0xfff8f3e6, tarotGold=0xfff0cc80, tarotGoldDim=0xffc7a65e,
    tarotGreen=0xff123a33, tarotTeal=0xff2d7668, tarotInk=0xff102d29;
const wchar_t *const serif=L"Georgia", *const sans=L"Microsoft YaHei UI",
    *const symbol=L"Segoe UI Symbol", *const icon=L"Segoe MDL2 Assets";
struct Box {
    float x,y,w,h;
    bool hit(float px,float py) const { return px>=x && py>=y && px<x+w && py<y+h; }
};
enum class CardKind { Poker, Tarot };
struct CardVisual {
    CardKind kind;
    int id;
    bool faceUp;
    bool reversed;
    CardVisual(CardKind kind_=CardKind::Poker,int id_=-1,bool faceUp_=true,bool reversed_=false)
        : kind(kind_),id(id_),faceUp(faceUp_),reversed(reversed_) {}
};
struct CardPose {
    float cx,cy,scale;
    bool hot,muted;
    float rotation,squashX;
    float lift,sheen;
    CardPose(float cx_=0,float cy_=0,float scale_=1,bool hot_=false,bool muted_=false,
             float rotation_=0,float squashX_=1,float lift_=0,float sheen_=0)
        : cx(cx_),cy(cy_),scale(scale_),hot(hot_),muted(muted_),rotation(rotation_),squashX(squashX_),
          lift(lift_),sheen(sheen_) {}
};
inline bool cardContains(const CardPose& pose,CardKind kind,float x,float y) {
    float dx=x-pose.cx,dy=y-pose.cy;
    float a=pose.rotation*3.14159265f/180.f,c=std::cos(a),s=std::sin(a);
    float lx=dx*c+dy*s,ly=-dx*s+dy*c;
    float w=kind==CardKind::Poker?106.f:250.f,h=kind==CardKind::Poker?148.f:430.f;
    return std::fabs(lx)<=w*.5f*pose.scale*std::max(.001f,std::fabs(pose.squashX))
        && std::fabs(ly)<=h*.5f*pose.scale;
}

struct CardArtCache {
    std::map<int,std::unique_ptr<Bitmap>> sprites;
};

class Paint {
protected:
    Graphics& g;
    CardArtCache* spriteCache;
    explicit Paint(Graphics& target,CardArtCache* cache=nullptr) : g(target),spriteCache(cache) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
    }
    Bitmap* cardSprite(const CardVisual& visual) {
        if(!spriteCache) return nullptr;
        const bool poker=visual.kind==CardKind::Poker;
        const bool showFace=visual.faceUp && visual.id>=0;
        const int key=(poker?0:1000)+(showFace?1+visual.id:0);
        auto found=spriteCache->sprites.find(key);
        if(found!=spriteCache->sprites.end()) return found->second.get();
        const int w=poker?106:250,h=poker?148:430;
        std::unique_ptr<Bitmap> sprite(new Bitmap(w*2,h*2,PixelFormat32bppPARGB));
        Graphics sg(sprite.get());
        Paint painter(sg,nullptr);
        sg.ScaleTransform(2.f,2.f);
        if(poker) {
            painter.rect({0,0,106,148},paper,9,0xffdedaca,1);
            if(showFace) painter.pokerFace(PokerCard(visual.id));
            else painter.pokerBack();
        } else {
            if(showFace) painter.tarotFace(TarotCard(visual.id));
            else painter.tarotBack();
        }
        Bitmap* result=sprite.get();
        spriteCache->sprites.emplace(key,std::move(sprite));
        return result;
    }
    void rect(Box b,Ink fill,float r=0,Ink stroke=0,float pen=1) {
        GraphicsPath p;
        float d=2*r,x=b.x,y=b.y,w=b.w,h=b.h;
        if(r>0) {
            p.AddArc(x,y,d,d,180.f,90.f);
            p.AddArc(x+w-d,y,d,d,270.f,90.f);
            p.AddArc(x+w-d,y+h-d,d,d,0.f,90.f);
            p.AddArc(x,y+h-d,d,d,90.f,90.f);
            p.CloseFigure();
        } else p.AddRectangle(RectF(x,y,w,h));
        if(fill) { SolidBrush a(fill); g.FillPath(&a,&p); }
        if(stroke) { Pen a(stroke,pen); g.DrawPath(&a,&p); }
    }
    void line(float x,float y,float u,float v,Ink c,float width=1) {
        Pen pen(c,width);
        g.DrawLine(&pen,x,y,u,v);
    }
    void circle(float x,float y,float r,Ink c,Ink edge=0) {
        SolidBrush b(c);
        g.FillEllipse(&b,x-r,y-r,2*r,2*r);
        if(edge) { Pen p(edge); g.DrawEllipse(&p,x-r,y-r,2*r,2*r); }
    }
    void diamond(float x,float y,float r,Ink c) {
        PointF a[]={{x-r,y},{x,y-r},{x+r,y},{x,y+r}};
        SolidBrush b(c);
        g.FillPolygon(&b,a,4);
    }
    void ring(float x,float y,float r,Ink c,float width=1) {
        Pen p(c,width);
        g.DrawEllipse(&p,x-r,y-r,2*r,2*r);
    }
    void oval(float x,float y,float rx,float ry,Ink c,float width=1) {
        Pen p(c,width);
        g.DrawEllipse(&p,x-rx,y-ry,2*rx,2*ry);
    }
    void arc(float x,float y,float r,float start,float sweep,Ink c,float width=1) {
        Pen p(c,width);
        p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        g.DrawArc(&p,x-r,y-r,2*r,2*r,start,sweep);
    }
    void stroke(const std::vector<PointF>& pts,Ink c,float width=1,bool closed=false) {
        if(pts.empty()) return;
        Pen p(c,width);
        p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
        p.SetLineJoin(LineJoinRound);
        if(closed) g.DrawPolygon(&p,pts.data(),int(pts.size()));
        else g.DrawLines(&p,pts.data(),int(pts.size()));
    }
    void poly(const std::vector<PointF>& pts,Ink fill=0,Ink outline=0,float width=1) {
        if(fill) {
            SolidBrush b(fill);
            g.FillPolygon(&b,pts.data(),int(pts.size()));
        }
        if(outline) {
            Pen p(outline,width);
            p.SetLineJoin(LineJoinRound);
            g.DrawPolygon(&p,pts.data(),int(pts.size()));
        }
    }
    void star(float x,float y,float outer,float inner,int points,float rotation,
              Ink fill=0,Ink outline=0,float width=1) {
        std::vector<PointF> pts;
        for(int i=0;i<points*2;i++) {
            float a=rotation+float(i)*3.14159265f/points;
            float r=(i&1)?inner:outer;
            pts.push_back(PointF(x+std::cos(a)*r,y+std::sin(a)*r));
        }
        poly(pts,fill,outline,width);
    }
    void label(float x,float y,const Text& s,float size,Ink ink=white,bool bold=false,
               const wchar_t* face=sans,StringAlignment align=StringAlignmentCenter) {
        Font f(face,size,bold?FontStyleBold:FontStyleRegular,UnitPixel);
        SolidBrush brush(ink);
        StringFormat fmt(StringFormat::GenericTypographic());
        fmt.SetAlignment(align);
        fmt.SetLineAlignment(StringAlignmentCenter);
        fmt.SetFormatFlags(StringFormatFlagsNoWrap|StringFormatFlagsNoClip);
        g.DrawString(s.c_str(),-1,&f,PointF(x,y),&fmt,&brush);
    }
    void left(float x,float y,const Text& s,float size,Ink ink=white,bool bold=false) {
        label(x,y,s,size,ink,bold,sans,StringAlignmentNear);
    }
    void glyph(float x,float y,const Text& s,float size,Ink c) {
        label(x,y,s,size,c,false,icon);
    }
    void pokerBack() {
        rect({3,3,100,142},0xff163354,7);
        GraphicsState state=g.Save();
        g.SetClip(RectF(9,9,88,130));
        for(int x=-135;x<230;x+=13) {
            line(x,7,x+134,141,0x78dfbe82,.8);
            line(x,7,x-134,141,0x78dfbe82,.8);
        }
        g.Restore(state);
        rect({8,8,90,132},0,4,0xffdfbd80,1.2f);
        rect({11,11,84,126},0,2,0xc9dfbd80,.7f);
        for(float x:{15.f,91.f}) for(float y:{15.f,133.f}) diamond(x,y,4,gold);
        for(int i=0;i<24;i++) {
            float t=i*3.141593f/12;
            line(53+18*std::cos(t),74+18*std::sin(t),53+31*std::cos(t),74+31*std::sin(t),gold,1);
        }
        diamond(53,74,29,gold);
        diamond(53,74,26,0xff163354);
        circle(53,74,20,0xff163354,gold);
        label(53,72,L"♠",32,gold,false,symbol);
    }
    void pokerFace(PokerCard c) {
        Ink ink=c.suit()==1 || c.suit()==2 ? red:black;
        Text s=c.name().substr(0,1),r=c.name().substr(1);
        for(int i=0;i<2;i++) {
            label(15,16,r,r.size()>1?17:21,ink,true,c.rank()>10 || c.rank()==1?serif:L"Segoe UI");
            label(15,35,s,19,ink,false,symbol);
            g.TranslateTransform(106,148);
            g.RotateTransform(180);
        }
        int n=c.rank();
        auto pip=[&](float x,float y,float size) {
            GraphicsState save=g.Save();
            g.TranslateTransform(x,y);
            if(y>75) g.RotateTransform(180);
            label(0,-1,s,size,ink,false,symbol);
            g.Restore(save);
        };
        if(n>=11) {
            rect({26,22,54,104},0,5,0x99c99b52,1.4f);
            rect({29,25,48,98},0,3,0x88c99b52);
            label(53,44,L"♛",27,0xffae7727,false,symbol);
            pip(53,74,48);
            label(53,107,r,20,ink,true,serif);
        } else if(n==1) pip(53,74,69);
        else if(n<=3) {
            pip(53,31,32); pip(53,117,32);
            if(n==3) pip(53,74,32);
        } else {
            for(float x:{35.f,71.f}) {
                pip(x,29,25); pip(x,119,25);
                if(n>=6 && n<=8) pip(x,74,25);
                if(n>=9) { pip(x,59,25); pip(x,89,25); }
            }
            if(n==5 || n==9) pip(53,74,25);
            if(n==7 || n==8) pip(53,50,25);
            if(n==8) pip(53,98,25);
            if(n==10) { pip(53,44,25); pip(53,104,25); }
        }
    }
    void tarotBack() {
        rect({1.5f,1.5f,247,427},tarotGreen,15,0xffb99a5c,2.4f);
        GraphicsState state=g.Save();
        g.SetClip(RectF(22,22,206,386));
        for(int x=-190;x<340;x+=22) {
            line(x,20,x+206,406,0x24c8ac70,.8f);
            line(x,20,x-206,406,0x24c8ac70,.8f);
        }
        g.Restore(state);
        rect({12,12,226,406},0,8,0xffc8ad78,1.2f);
        rect({17,17,216,386},0,6,0x8a2d7668,.7f);
        ring(125,215,67,0x66c7a65e,1.0f);
        circle(125,215,61,tarotGreen,0xffc7a65e);
        ring(125,215,55,0x409bc0ad,.8f);
        star(125,215,45,17,8,-1.5707963f,0,tarotGold,1.8f);
        ring(125,215,17,0xffc7a65e,1.0f);
        circle(125,215,6,tarotGold);
        for(float x:{34.f,216.f}) for(float y:{44.f,386.f}) diamond(x,y,4,0xffc7a65e);
        diamond(125,78,4,0xffc7a65e);
        diamond(125,352,4,0xffc7a65e);
    }
    void tarotEmblem(int n) {
        switch(n) {
        case 0: { // The Fool: sun above a winding path
            ring(0,-18,12,tarotGold,1.4f);
            circle(0,-18,4,tarotGold);
            for(int i=0;i<8;i++) {
                float a=float(i)*3.14159265f/4;
                line(std::cos(a)*17,std::sin(a)*17-18,std::cos(a)*24,std::sin(a)*24-18,tarotGold,1.2f);
            }
            stroke({PointF(-34,36),PointF(-23,24),PointF(-14,30),PointF(-4,20),PointF(8,29),PointF(20,21),PointF(34,32)},tarotTeal,1.8f);
            stroke({PointF(-27,42),PointF(-17,32),PointF(-7,38),PointF(3,27),PointF(15,36),PointF(27,28)},0xb02d7668,1.0f);
            circle(-23,13,3.2f,tarotGold);
            break;
        }
        case 1: { // The Magician: infinity and a wand
            ring(-13,-4,17,tarotGold,1.8f);
            ring(13,-4,17,tarotGold,1.8f);
            line(0,-41,0,41,tarotGold,1.6f);
            diamond(0,-43,4,tarotGold);
            diamond(0,43,4,tarotGold);
            break;
        }
        case 2: { // The High Priestess: pillars and crescent
            line(-35,-33,-35,34,tarotGold,1.8f);
            line(-43,-33,-27,-33,tarotGold,1.6f);
            line(-43,34,-27,34,tarotGold,1.6f);
            line(35,-33,35,34,tarotGold,1.8f);
            line(27,-33,43,-33,tarotGold,1.6f);
            line(27,34,43,34,tarotGold,1.6f);
            circle(-5,-5,26,tarotGold);
            circle(10,-11,25,tarotGreen);
            circle(2,1,3,tarotPaper);
            break;
        }
        case 3: { // The Empress: Venus and kernels of wheat
            ring(0,-12,24,tarotGold,1.8f);
            line(0,12,0,38,tarotGold,1.8f);
            line(-14,25,14,25,tarotGold,1.8f);
            for(int s:{-1,1}) {
                line(s*39,28,s*43,-22,tarotTeal,1.2f);
                diamond(s*39,-12,3.2f,tarotGold);
                diamond(s*42,-1,2.6f,tarotGold);
            }
            break;
        }
        case 4: { // The Emperor: crown and orb
            poly({PointF(-31,0),PointF(-35,-25),PointF(-16,-13),PointF(0,-33),PointF(16,-13),PointF(35,-25),PointF(31,0)},0x24f0cc80,tarotGold,1.8f);
            line(-31,10,31,10,tarotGold,1.8f);
            ring(0,26,9,tarotGold,1.6f);
            line(0,35,0,42,tarotGold,1.4f);
            line(-12,37,12,37,tarotGold,1.4f);
            break;
        }
        case 5: { // The Hierophant: triple cross
            line(0,-40,0,41,tarotGold,1.8f);
            line(-13,-25,13,-25,tarotGold,1.7f);
            line(-21,-6,21,-6,tarotGold,1.7f);
            line(-29,14,29,14,tarotGold,1.7f);
            diamond(0,-43,4,tarotGold);
            break;
        }
        case 6: { // The Lovers: heart
            circle(-10,-9,14,tarotGold);
            circle(10,-9,14,tarotGold);
            poly({PointF(-22,-1),PointF(22,-1),PointF(0,30)},tarotGold);
            diamond(-27,-31,2.5f,tarotGold);
            diamond(27,-31,2.5f,tarotGold);
            break;
        }
        case 7: { // The Chariot: wheel under a canopy
            ring(0,4,28,tarotGold,1.8f);
            ring(0,4,8,tarotGold,1.4f);
            circle(0,4,3,tarotGold);
            for(int i=0;i<8;i++) {
                float a=float(i)*3.14159265f/4;
                line(std::cos(a)*9,std::sin(a)*9+4,std::cos(a)*28,std::sin(a)*28+4,tarotGold,1.3f);
            }
            poly({PointF(-22,-30),PointF(0,-43),PointF(22,-30)},0x22f0cc80,tarotGold,1.5f);
            line(-27,-28,27,-28,tarotGold,1.6f);
            break;
        }
        case 8: { // Strength: lion-sun
            for(int i=0;i<12;i++) {
                float a=float(i)*3.14159265f/6;
                line(std::cos(a)*25,std::sin(a)*25,std::cos(a)*34,std::sin(a)*34,tarotGold,1.2f);
            }
            ring(0,0,22,tarotGold,1.8f);
            ring(0,0,16,0xb02d7668,1.0f);
            circle(-7,-4,2.4f,tarotGold);
            circle(7,-4,2.4f,tarotGold);
            diamond(0,2,3.5f,tarotGold);
            line(0,6,0,11,tarotGold,1.1f);
            stroke({PointF(-8,13),PointF(0,10),PointF(8,13)},tarotGold,1.1f);
            break;
        }
        case 9: { // The Hermit: lantern and staff
            line(31,-37,24,38,tarotGold,1.6f);
            arc(31,-40,5,180,100,tarotGold,1.2f);
            arc(-10,-20,10,180,180,tarotGold,1.5f);
            stroke({PointF(-24,-10),PointF(-17,-18),PointF(-3,-18),PointF(4,-10),PointF(4,14),PointF(-3,22),PointF(-17,22),PointF(-24,14)},tarotGold,1.5f,true);
            star(-10,2,10,4,4,-1.5707963f,tarotGold);
            break;
        }
        case 10: { // Wheel of Fortune
            ring(0,0,30,tarotGold,1.8f);
            ring(0,0,9,tarotGold,1.3f);
            circle(0,0,3,tarotGold);
            for(int i=0;i<8;i++) {
                float a=float(i)*3.14159265f/4;
                line(std::cos(a)*10,std::sin(a)*10,std::cos(a)*30,std::sin(a)*30,tarotGold,1.3f);
            }
            for(int i=0;i<4;i++) {
                float a=float(i)*3.14159265f/2;
                diamond(std::cos(a)*36,std::sin(a)*36,3,tarotGold);
            }
            break;
        }
        case 11: { // Justice: scales
            line(0,-38,0,41,tarotGold,1.6f);
            line(-34,-27,34,-27,tarotGold,1.7f);
            diamond(0,-31,4,tarotGold);
            for(int s:{-1,1}) {
                float x=s*32.f;
                line(x,-27,x,-1,tarotGold,1.2f);
                line(x-16,-1,x+16,-1,tarotGold,1.2f);
                arc(x,-1,13,0,180,tarotGold,1.4f);
            }
            diamond(0,38,4,tarotGold);
            break;
        }
        case 12: { // The Hanged Man: beam and inverted figure
            stroke({PointF(-30,-36),PointF(30,-36)},tarotGold,1.8f);
            line(-30,-36,-30,38,tarotGold,1.8f);
            line(-30,38,-18,38,tarotGold,1.2f);
            line(4,-36,4,-20,tarotGold,1.2f);
            line(4,-20,4,-2,tarotGold,1.4f);
            stroke({PointF(4,-20),PointF(17,-12),PointF(4,-2)},tarotGold,1.2f);
            line(4,-2,4,14,tarotGold,1.4f);
            line(4,2,-14,11,tarotGold,1.2f);
            line(4,2,21,12,tarotGold,1.2f);
            ring(4,25,9,tarotGold,1.6f);
            ring(4,25,16,0x88f0cc80,1.0f);
            break;
        }
        case 13: { // Death: a quiet skull
            ring(0,-8,26,tarotGold,1.8f);
            stroke({PointF(-17,11),PointF(-15,29),PointF(-5,36),PointF(5,36),PointF(15,29),PointF(17,11)},tarotGold,1.6f);
            circle(-10,-11,6.2f,tarotGreen);
            circle(10,-11,6.2f,tarotGreen);
            poly({PointF(0,0),PointF(5,8),PointF(-5,8)},tarotGreen);
            for(int x:{-8,-3,2,7}) line(x,23,x,32,tarotGold,1.2f);
            break;
        }
        case 14: { // Temperance: two cups exchanging a stream
            auto cup=[&](float x) {
                poly({PointF(x-12,-11),PointF(x+12,-11),PointF(x,6)},0x22f0cc80,tarotGold,1.4f);
                line(x,6,x,21,tarotGold,1.4f);
                line(x-8,21,x+8,21,tarotGold,1.4f);
            };
            cup(-24);
            cup(24);
            Pen p(tarotGold,1.3f);
            p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            g.DrawBezier(&p,-24,-14,-8,-33,8,-33,24,-14);
            diamond(0,-30,2.5f,tarotGold);
            break;
        }
        case 15: { // The Devil: inverted pentagram with horns
            ring(0,-2,41,tarotGold,1.5f);
            star(0,-2,34,14,5,1.5707963f,0,tarotGold,1.8f);
            arc(-24,-29,13,140,160,tarotGold,1.5f);
            arc(24,-29,13,240,160,tarotGold,1.5f);
            diamond(0,-31,2.8f,tarotGold);
            break;
        }
        case 16: { // The Tower: battlements and lightning
            stroke({PointF(-36,-39),PointF(-21,-24),PointF(-29,-22),PointF(-13,-7),PointF(-23,-6)},tarotGold,1.8f);
            rect({-18,-6,36,44},0x24f0cc80,2,tarotGold,1.6f);
            rect({-23,-21,14,15},0x24f0cc80,0,tarotGold,1.4f);
            rect({-5,-23,11,17},0x24f0cc80,0,tarotGold,1.4f);
            rect({10,-21,14,15},0x24f0cc80,0,tarotGold,1.4f);
            diamond(0,16,6,tarotGold);
            line(-25,38,25,38,tarotGold,1.5f);
            break;
        }
        case 17: { // The Star
            star(0,0,36,16,8,-1.5707963f,tarotGold,0xffd9ba73,0.9f);
            circle(0,0,6.5f,0xfffff6dd);
            ring(0,0,6.5f,tarotGoldDim,0.8f);
            circle(-36,-27,1.8f,tarotGold);
            circle(36,-27,1.8f,tarotGold);
            circle(-39,5,1.4f,tarotGold);
            circle(39,5,1.4f,tarotGold);
            circle(-27,30,1.4f,tarotGold);
            circle(27,30,1.4f,tarotGold);
            break;
        }
        case 18: { // The Moon: crescent and falling stars
            ring(0,0,40,0x55c7a65e,1.0f);
            circle(-7,-4,27,tarotGold);
            circle(8,-11,26,tarotGreen);
            diamond(27,-21,4,tarotGold);
            diamond(20,16,2.6f,tarotGold);
            circle(23,28,2,tarotGold);
            circle(-27,22,2,tarotGold);
            circle(-35,-22,1.5f,tarotGold);
            break;
        }
        case 19: { // The Sun
            star(0,0,38,24,12,0,tarotGold);
            circle(0,0,19,tarotGreen);
            ring(0,0,19,tarotGold,1.6f);
            circle(0,0,6,tarotGold);
            break;
        }
        case 20: { // Judgement: herald's trumpet
            line(-27,30,8,-7,tarotGold,2.4f);
            circle(-28,31,4,tarotGold);
            poly({PointF(2,-11),PointF(27,-38),PointF(38,-25),PointF(14,1)},0x24f0cc80,tarotGold,1.6f);
            diamond(-5,-36,2.6f,tarotGold);
            diamond(14,-44,2.2f,tarotGold);
            diamond(-20,-27,2.2f,tarotGold);
            break;
        }
        case 21: { // The World: wreath around a completed star
            oval(0,-2,29,41,tarotGold,1.7f);
            oval(0,-2,22,33,0xaa2d7668,1.0f);
            for(int i=0;i<16;i++) {
                float a=float(i)*6.2831853f/16;
                diamond(std::cos(a)*29,-2+std::sin(a)*41,2.2f,tarotGold);
            }
            star(0,-2,16,6,8,-1.5707963f,tarotGold);
            circle(0,-2,3.2f,tarotPaper);
            for(int i=0;i<4;i++) {
                float a=float(i)*3.14159265f/2+0.7853982f;
                diamond(std::cos(a)*43,std::sin(a)*43,2.6f,tarotGold);
            }
            break;
        }
        default: break;
        }
    }
    void tarotFace(const TarotCard& c) {
        rect({1.5f,1.5f,247,427},tarotPaper,15,0xffb99a5c,2.4f);
        rect({12,12,226,406},0,8,0xffc8ad78,1.2f);
        rect({17,17,216,396},0,6,0x8c2f6c5f,.7f);
        static const wchar_t* numerals[]={
            L"0",L"I",L"II",L"III",L"IV",L"V",L"VI",L"VII",L"VIII",L"IX",L"X",
            L"XI",L"XII",L"XIII",L"XIV",L"XV",L"XVI",L"XVII",L"XVIII",L"XIX",L"XX",L"XXI"
        };
        diamond(125,30,3.2f,tarotGoldDim);
        line(70,39,111,39,tarotGoldDim,.8f);
        line(139,39,180,39,tarotGoldDim,.8f);
        for(int s:{-1,1}) diamond(125+s*72,43,2.2f,tarotGoldDim);
        label(125,50,numerals[c.number()],25,0xff8b6a32,false,serif);

        GraphicsState emblemState=g.Save();
        g.TranslateTransform(125,180);
        ring(0,0,72,tarotGoldDim,.8f);
        circle(0,0,66,tarotGreen,0xffc7a65e);
        ring(0,0,59,0x729bc0ad,.7f);
        tarotEmblem(c.number());
        g.Restore(emblemState);

        auto wave=[&](float x0,float x1,float y,float amp,Ink c,float width) {
            Pen p(c,width);
            p.SetLineCap(LineCapRound,LineCapRound,DashCapRound);
            float step=(x1-x0)/4.f;
            for(int i=0;i<4;i++)
                g.DrawBezier(&p,x0+i*step,y,x0+(i+.33f)*step,y-amp,
                             x0+(i+.67f)*step,y+amp,x0+(i+1)*step,y);
        };
        wave(56,196,274,10,tarotTeal,1.8f);
        wave(63,188,286,9,tarotGoldDim,1.15f);
        wave(74,176,297,6,0x992d7668,0.9f);

        line(53,310,110,310,tarotGoldDim,.8f);
        line(140,310,197,310,tarotGoldDim,.8f);
        diamond(125,310,4.2f,0xffb18b49);
        label(125,341,c.name(),31,tarotInk,true);
        float enSize=c.english().size()<=12?12.5f:c.english().size()<=18?10.8f:9.3f;
        label(125,367,c.english(),enSize,0xff8b6a32,false,serif);
        label(125,393,c.motto(),10.2f,0xff56736b);
    }
    // Stylised flip lighting: darken toward the edge-on midpoint, then sweep a
    // soft warm gloss across the card. These are screen-space art effects, not
    // a physical light or a 3D camera; lift fades them in/out.
    void cardLight(float x,float y,float w,float h,float r,float lift,float sheen) {
        lift=std::max(0.f,std::min(1.f,lift));
        if(lift<=.001f) return;
        rect({x,y,w,h},(Ink(int(52.f*lift))<<24)|0x00081210,r);
        GraphicsState state=g.Save();
        GraphicsPath clip;
        float d=2*r,xx=x,yy=y,ww=w,hh=h;
        clip.AddArc(xx,yy,d,d,180.f,90.f);
        clip.AddArc(xx+ww-d,yy,d,d,270.f,90.f);
        clip.AddArc(xx+ww-d,yy+hh-d,d,d,0.f,90.f);
        clip.AddArc(xx,yy+hh-d,d,d,90.f,90.f);
        clip.CloseFigure();
        g.SetClip(&clip,CombineModeIntersect);
        float p=std::max(0.f,std::min(1.f,sheen));
        float cx=x+w*(.24f+.52f*p);
        const float widths[]={.46f,.36f,.26f,.16f,.06f};
        const int alphas[]={5,7,9,11,13};
        for(int i=0;i<5;i++) {
            int alpha=int(alphas[i]*lift);
            if(alpha<=0) continue;
            float bw=w*widths[i];
            rect({cx-bw/2.f,y,bw,h},(Ink(alpha)<<24)|0x00fff1d6,0);
        }
        g.Restore(state);
    }
    // Edge-on glint: only visible near the midpoint, independent of squashX.
    void cardEdge(const CardPose& pose,CardKind kind,float alpha) {
        if(alpha<=.001f) return;
        alpha=std::min(1.f,alpha);
        if(pose.muted) alpha*=.55f;
        float h=kind==CardKind::Poker?148.f:430.f;
        float lift=std::max(0.f,std::min(1.f,pose.lift));
        float boom=1.f+.035f*lift;
        GraphicsState state=g.Save();
        g.TranslateTransform(pose.cx,pose.cy-7.f*pose.scale*lift);
        g.RotateTransform(pose.rotation);
        g.ScaleTransform(pose.scale*boom,pose.scale*boom);
        float ew=1.8f/std::max(.2f,pose.scale*boom);
        rect({-ew/2.f,-h/2.f+1.f,ew,h-2.f},(Ink(int(225.f*alpha))<<24)|0x00f2d18f,1.f);
        g.Restore(state);
    }
    // The only card entry point. (cx,cy) is the card box centre; the local origin
    // is the box's top-left corner. Poker is 106x148, tarot 250x430.
    void drawCard(const CardVisual& visual,const CardPose& pose) {
        float lift=std::max(0.f,std::min(1.f,pose.lift));
        float boom=1.f+.035f*lift;
        float liftY=-7.f*pose.scale*lift;
        GraphicsState state=g.Save();
        g.TranslateTransform(pose.cx,pose.cy+liftY);
        g.RotateTransform(pose.rotation);
        float squash=std::max(.001f,std::fabs(pose.squashX));
        g.ScaleTransform(pose.scale*boom*squash,pose.scale*boom);
        Bitmap* sprite=spriteCache?cardSprite(visual):nullptr;
        const bool showFace=visual.faceUp && visual.id>=0;
        if(visual.kind==CardKind::Poker) {
            g.TranslateTransform(-53,-74);
            for(float a:{1.f,3.f,5.f}) {
                float s=a*(1.f+.28f*lift);
                rect({-s,s,106+s*2,149+s},0x2002060a,10+s);
            }
            if(sprite) {
                if(showFace && visual.reversed) {
                    g.TranslateTransform(53,74);
                    g.RotateTransform(180);
                    g.TranslateTransform(-53,-74);
                }
                g.DrawImage(sprite,RectF(0,0,106,148),0,0,212,296,UnitPixel);
                if(pose.hot) rect({0,0,106,148},0,9,gold,4);
                cardLight(0,0,106,148,9,lift,pose.sheen);
                if(pose.muted) rect({0,0,106,148},0x93062421,9);
            } else {
                rect({0,0,106,148},paper,9,pose.hot?gold:0xffdedaca,pose.hot?4:1);
                if(showFace && visual.reversed) {
                    g.TranslateTransform(53,74);
                    g.RotateTransform(180);
                    g.TranslateTransform(-53,-74);
                }
                if(showFace) pokerFace(PokerCard(visual.id)); else pokerBack();
                cardLight(0,0,106,148,9,lift,pose.sheen);
                if(pose.muted) rect({0,0,106,148},0x93062421,9);
            }
        } else {
            g.TranslateTransform(-125,-215);
            for(float a:{2.f,5.f,8.f}) {
                float s=a*(1.f+.22f*lift);
                rect({1.5f-s,1.5f-s,247+s*2,427+s*2},0x2002060a,18+s);
            }
            if(sprite) {
                if(showFace && visual.reversed) {
                    g.TranslateTransform(125,215);
                    g.RotateTransform(180);
                    g.TranslateTransform(-125,-215);
                }
                g.DrawImage(sprite,RectF(0,0,250,430),0,0,500,860,UnitPixel);
                cardLight(1.5f,1.5f,247,427,15,lift,pose.sheen);
                if(pose.hot) rect({1.5f,1.5f,247,427},0,15,tarotGold,3.2f);
                if(pose.muted) rect({1.5f,1.5f,247,427},0x93062421,15);
            } else {
                if(showFace && visual.reversed) {
                    g.TranslateTransform(125,215);
                    g.RotateTransform(180);
                    g.TranslateTransform(-125,-215);
                }
                if(visual.faceUp) tarotFace(TarotCard(visual.id)); else tarotBack();
                cardLight(1.5f,1.5f,247,427,15,lift,pose.sheen);
                if(pose.hot) rect({1.5f,1.5f,247,427},0,15,tarotGold,3.2f);
                if(pose.muted) rect({1.5f,1.5f,247,427},0x93062421,15);
            }
        }
        g.Restore(state);
        float edge=std::max(0.f,std::min(1.f,(.22f-squash)/.18f));
        cardEdge(pose,visual.kind,edge);
    }
};
}
