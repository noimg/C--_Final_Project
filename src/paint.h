#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <algorithm>
#include "table.h"

namespace ui {
using namespace Gdiplus;
using namespace cards;
using Ink = unsigned;
const Ink paper=0xfffaf7ed, gold=0xffffd490, dim=0xffa6bfba, white=0xfff4f8f4;
const Ink border=0x36c1e0cf, dark=0xff102423, red=0xffcb3944, black=0xff17232e;
const wchar_t *const serif=L"Georgia", *const sans=L"Microsoft YaHei UI",
    *const symbol=L"Segoe UI Symbol", *const icon=L"Segoe MDL2 Assets";
struct Box {
    float x,y,w,h;
    bool hit(float px,float py) const { return px>=x && py>=y && px<x+w && py<y+h; }
};

class Paint {
protected:
    Graphics& g;
    explicit Paint(Graphics& target) : g(target) {
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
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
    void back() {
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
    void face(Card c) {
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
    void card(float cx,float y,float scale,int id,bool muted=false,bool hot=false) {
        GraphicsState save=g.Save();
        g.TranslateTransform(cx-53*scale,y);
        g.ScaleTransform(scale,scale);
        for(float a:{1.f,3.f,5.f}) rect({-a,a,106+a*2,149+a},0x2002060a,10+a);
        rect({0,0,106,148},paper,9,hot?gold:0xffdedaca,hot?4:1);
        if(id<0) back(); else face(Card(id));
        if(muted) rect({0,0,106,148},0x93062421,9);
        g.Restore(save);
    }
};
}
