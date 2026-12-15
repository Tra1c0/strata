#pragma once
#include "ui/DeviceArt.h"

namespace strata::hardware
{
enum class Effect { Crush, Gate, Drive, Width, Chorus, Echo, Room };

inline C jewel (Effect id, int drive = 0)
{
    const unsigned colours[] = { 0xff3830, 0xff492b, 0xaaff56, 0x54dcff, 0xcd8bff, 0xff6742, 0xffb762 };
    const unsigned other[] = { 0xaaff56,0xff653b,0x82c9ff,0x7dffb5 };
    return hex (id == Effect::Drive ? other[juce::jlimit (0,3,drive)] : colours[(int) id]);
}

inline void pedal (G& g, Rect r, Effect id, int drive = 0)
{
    const int n = (int) id;
    const unsigned bases[] = { 0x535356,0x554842,0x38472c,0x404449,0x493656,0x46423e,0x363436 };
    const char* names[] = { "COMPRESSOR","GATE","","DOUBLER","CHORUS","DELAY","REVERB" };
    const char* captions[] = { "CRUSH  //  DYNAMICS", "THE VOID  //  ULTRA-GATE", "", "DUPLICITY  //  STEREO", "ABYSS  //  MODULATION", "VOID ECHO  //  DELAY","CATHEDRAL  //  AMBIENCE" };
    const C ink = jewel (id, drive), black = hex (0x07080a), paper = hex (0xe7e2dc);
    const C base = id == Effect::Drive ? hex (0x232524).interpolatedWith (ink,.16f) : hex (bases[n]);
    const float x = r.getX(), y = r.getY(), w = r.getWidth(), cx = r.getCentreX(), mid = w*.5f;
    shadow (g,r,17);
    for (float dx : { 15.f, w - 45 })
    {
        fill (g,{x+dx,r.getBottom(),30,10},black,3);
        fade (g,{x+dx,y-6,30,11},hex (0xa5a29b),black,5);
    }
    plug (g,x+1,y+103,-1);
    plug (g,x+w-1,y+103,1);
    casting (g,r,base,16,104+n);
    auto art = id == Effect::Width || id == Effect::Chorus || id == Effect::Drive ? ink : paper;
    G::ScopedSaveState save (g);
    juce::Path clip;
    clip.addRoundedRectangle (r.reduced (6),10);
    g.reduceClipRegion (clip);
    g.addTransform (juce::AffineTransform::translation (cx, y));
    for (float sign : { -1.f,1.f })
    {
        G::ScopedSaveState half (g);
        g.addTransform (juce::AffineTransform::scale (sign,1));
        if (id == Effect::Crush)
        {
            for (float d : {0.f,12.f,24.f})
            {
                const float f = mid - d;
                stroke (g,{{f-10,149+d},{f-44,172+d},{f-44,232+d},{f-97,257+d},{f-111,311+d}},
                        paper.withAlpha (.3f),10);
                stroke (g,{{f-10,150+d},{f-44,173+d},{f-44,233+d},{f-97,258+d},{f-111,312+d}},black,7);
            }
            for (int j=0;j<5;++j)
            {
                const float h=243+12.f*(float)j;
                stroke (g,{{mid-12,h},{mid-61,h+26}},black,6);
                stroke (g,{{mid-12,h-4},{mid-61,h+22}},paper.withAlpha (.3f),1);
            }
        }
        if (id == Effect::Gate)
        {
            for (float yy : {75.f,316.f})
            {
                G::ScopedSaveState stripe (g);
                g.reduceClipRegion (juce::Rectangle<int> (0,(int)yy-12,(int)mid,17));
                for (float dx = yy < 100 ? 48.f : 34.f; dx<mid+15; dx+=29)
                    stroke (g,{{dx,yy+8},{dx+24,yy-16}},hex (0xdccda9).withAlpha (.43f),11);
            }
            for (int j = 0;j<22;++j)
            {
                float dx = mid-7-(float)((j*19)%17), h = (float)((j*31)%171);
                glow (g,dx,h+54,(float)(3+j%12),hex (0xa04d21).withAlpha (.31f));
            }
        }
        if (id == Effect::Drive)
        {
            for (float d : {0.f,16.f,32.f})
            {
                const auto paint = art.withAlpha (d==16 ? .62f : .31f);
                stroke (g,{{0,114-d},{64,52-d},{118,52-d},{mid,8-d}},paint, d==16 ? 8.f : 3.f);
                stroke (g,{{mid-12-d,40},{mid-12-d,173},{57+d,237},{32+d,353}},paint,d==16 ? 7.f : 3.f);
                stroke (g,{{mid-3,237+d},{mid-48,269+d},{mid-66,353+d}},paint,5);
            }
            glow (g,mid,0,108,ink.withAlpha (.32f));
        }
        if (id == Effect::Width || id == Effect::Echo)
        {
            const bool delay = id == Effect::Echo;
            for (int j=0; j<38; ++j)
            {
                const float t=(float)j*2.7f, tail=1-t/108.f;
                const float a=delay ? 12.f + 19.f*std::sin (t*.12f) : 14.f+31.f*std::sin (t*.19f);
                const float h=std::abs (a)*tail*(.63f+.31f*std::sin(t*1.76f))+2.f;
                const float cy=delay?195.f:235.f;
                if (!delay || j>13)
                    stroke (g,{{t,cy-h},{t,cy+h}},art.withAlpha (.2f+.62f*tail),1.6f);
            }
            if (!delay) glow (g,0,235,65,ink.withAlpha (.18f));
            else
                for (int j=0;j<7;++j)
                {
                    juce::Path wave;
                    wave.startNewSubPath (36,195);
                    const float h=90.f*(float)(j-3)/3;
                    wave.cubicTo (63,195-h,66,195+h,115,195);
                    g.setColour (art.withAlpha (.35f));
                    g.strokePath (wave,juce::PathStrokeType (1.f));
                }
        }
        if (id == Effect::Chorus)
        {
            for (float d : {0.f,9.f,18.f})
            {
                stroke (g,{{0,179+d},{86-d,282},{0,263-d},{0,179+d}},art.withAlpha (.56f),1);
                stroke (g,{{0,298-d},{72-d,198},{0,224+d}},art.withAlpha (.52f),1);
                ring (g,0,237,42+d,art.withAlpha (.36f));
                ring (g,74,275,9+d,art.withAlpha (.34f));
                stroke (g,{{mid-d-14,168},{mid-d-14,304},{60-d,349}},art.withAlpha (.45f));
            }
        }
        if (id == Effect::Room)
        {
            for (float d : {0.f,6.f,12.f,18.f})
            {
                for (float column : { 26.f,64.f })
                {
                    const float e = column + d, crest = column < 40 ? 54.f : 5.f;
                    stroke (g,{{e,306},{e,259-crest},{e+10,230-crest-d*.4f},{e+20,259-crest},{e+20,307},{e+63,350}},
                            paper.withAlpha (.39f),1);
                }
                stroke (g,{{0,162+d},{50,224+d},{50,276},{98,318+d}},paper.withAlpha (.32f),1.1f);
                ring (g,0,240,12+d,paper.withAlpha (.34f));
                stroke (g,{{0,293+d},{61+d,293+d},{mid,343+d}},paper.withAlpha (.32f));
            }
        }
    }
    if (id == Effect::Gate)
    {
        for (int i=0;i<3;++i)
        {
            G::ScopedSaveState arm (g);
            g.addTransform (juce::AffineTransform::rotation (2.0943951f*(float)i,0,189));
            ring (g,0,166,19,hex (0xc3b59d).withAlpha (.6f),6);
            circle (g,0,159,15,hex (0x39312f));
        }
        ring (g,0,189,22,hex (0xc3b59d).withAlpha (.65f),2);
    }
    if (id == Effect::Width || id == Effect::Room)
    {
        g.setColour (art.withAlpha (.44f));
        g.drawRoundedRectangle (-mid+10,10,w-20,333,9,1.3f);
    }
    if (id != Effect::Drive)
    {
        text (g,names[n],{-mid+19,13,w-38,29},23,theme::pale,true,J::centred,.032f);
        text (g,captions[n],{-mid+15,41,w-30,18},11,art.interpolatedWith (paper,.58f),false,J::centred,.053f);
    }
    for (float dx : {16-mid,mid-16}) for (float h : {17.f,335.f}) bolt (g,dx,h);
}
} // namespace strata::hardware
