#pragma once
#include "ui/DeviceArt.h"

namespace strata::hardware
{
inline void valve (G& g, float x, float y, C hot, float scale)
{
    G::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::scale (scale).translated (x, y));
    const auto white = hex (0xfff7dc), black = hex (0x080809);
    glow (g, 0, -27, 85, hot.withAlpha (.48f));
    Rect glass { -24,-106,48,101 };
    fade (g, {-4,-109,8,11}, hex (0x89857d), black, 4);
    fade (g, glass, hex (0x999796), hot.darker (.48f), 19);
    fade (g, glass.reduced (1.3f), hex (0x4c4947), black, 18);
    for (float dx : { -16.f, 16.f })
    {
        fade (g, {dx, -87, 2, 78}, white, hot);
        for (int j = 0; j < 3; ++j) fill (g, {dx - 1, -64.f + (float) j * 14, 4, 8}, black);
    }
    fade (g, {-13,-83,26,60}, hex (0x161417), hex (0x382828), 2);
    for (int i = 0; i < 12; ++i)
        fill (g, {-10, -80.f + 4.7f * (float) i, 20, 1.3f}, hex (0x151210));
    for (float h : { -87.f, -62.f, -23.f })
        fade (g, {-20,h,40,4}, hex (0x878485), black);
    for (float dx : { -9.f, -3.f, 3.f, 9.f })
    {
        fade (g, {dx, -28, 1.8f, 20}, hot, white);
        glow (g, dx,-17,16, hot.withAlpha (.77f));
        circle (g, dx,-17,1.9f,white);
        circle (g,dx,-83,1.4f, hot);
    }
    glow (g, 0,-83,20, hot.withAlpha (.48f));
    fade (g, {-21,-95,4,78}, white.withAlpha (.48f), white.withAlpha (.01f), 2);
    fade (g, {13,-99,5,72}, white.withAlpha (.33f), white.withAlpha (.02f), 2);
    fade (g, {-27,-11,54,13}, hex (0x272428), black, 3);
    fill (g, {-27,-10,54,1.4f}, hot.withAlpha (.78f));
    glow (g, 0, -14, 40, hot.withAlpha (.42f));
}

inline void wireScreen (G& g, Rect r, float d, float strength)
{
    G::ScopedSaveState save (g);
    g.reduceClipRegion (r.toNearestInt());
    const float h = r.getHeight();
    for (int i = 0; i < 2; ++i)
    {
        const float k = i == 0 ? 1.f : -1.f;
        for (float x = r.getX() - h; x < r.getRight() + h; x += d)
        {
            g.setColour (hex (0x020304).withAlpha (strength));
            g.drawLine (x, r.getY(), x + k * h, r.getBottom(), d * .144f);
            g.setColour (hex (i ? 0x727274 : 0x424044).withAlpha (strength));
            g.drawLine (x, r.getY() - d*.041f, x + k * h, r.getBottom() - d*.041f, d * .052f);
        }
    }
}

inline void tread (G& g, float x, float y)
{
    G::ScopedSaveState save (g);
    g.addTransform (juce::AffineTransform::translation (x, y));
    juce::Path p;
    p.startNewSubPath (0,0); p.lineTo (150,0); p.lineTo (180,49); p.lineTo (155,108);
    p.lineTo (166,148); p.lineTo (0,148); p.closeSubPath();
    g.setColour (hex (0x0b0c0d));
    g.strokePath (p, juce::PathStrokeType (7));
    g.reduceClipRegion (p);
    fade (g, {0,0,180,148}, hex (0x353639), hex (0x1d1e20));
    for (int j = 0; j < 9; ++j)
        for (int i = 0; i < 10; ++i)
        {
            const float dx = (float) i * 21, dy = (float) j * 20, d = (i+j)%2 ? 8.f : -8.f;
            for (float t : { 1.f, -1.f })
                stroke (g, {{dx-8,dy-d+t},{dx+2,dy-2+t},{dx+8,dy+d+t},{dx-2,dy+2+t}},
                        t > 0 ? hex (0x050608) : hex (0x636365),1,true);
        }
    grain (g, {0,0,180,148}, .15f);
}

inline void amp (G& g, int model, bool gen2)
{
    const C metals[] = { hex (0x353537),hex (0x986047),hex (0x797d80),hex (0x41404a) };
    const C lights[] = { hex (0xff481b),hex (0xff8a30),hex (0x75dafa),hex (0xb692ff) };
    const C metal = metals[model], light = lights[model], black = hex (0x080809);
    const bool copper = model == 1, glass = model == 2;
    const Rect box { 71,79,978,344 }, grille { 101,104,918,147 };
    fade (g, {0,390,1120,72},hex (0x222020),black);
    grain (g, {0,390,1120,72},.15f,0,true);
    shadow (g,box.translated (0,4),24);
    for (float x : { 111.f, 918.f }) fade (g, { x, 415, 91, 23 }, hex (0x343435), black, 4);
    juce::Path handle;
    handle.startNewSubPath (410,82); handle.cubicTo (452,54,668,54,710,82);
    for (auto width : { 16.f, 12.f, 6.f, 1.f })
    {
        g.setColour (width == 16 ? black : width == 12 ? metal.brighter (.35f) : width == 6 ? metal.darker (.9f) : hex (0xc1b8a5));
        g.strokePath (handle, juce::PathStrokeType (width));
    }
    for (float x : { 380.f, 680.f }) fade (g, {x,68,60,18}, metal.brighter (1.5f), black, 3);
    casting (g,box,metal,21,108);
    for (float x : { 73.f, 1004.f })
        for (float y : {80.f,381.f})
        {
            fade (g, {x,y,43,43},metal.brighter (1.f), black,9);
            fade (g, {x+2,y+2,39,39},metal.brighter (.14f), metal.darker (.85f),7);
            grain (g,{x+2,y+2,39,39},.26f,7);
            bolt (g, x+19,y+21);
        }
    fill (g, box.reduced (19), metal.brighter (.7f), 10);
    fill (g, box.reduced (21), black, 8);
    fill (g, grille, glass ? hex (0x0d1521) : black, 4);
    const char* names[] = { "OBSIDIAN", "COPPER", "GLASS", "CAPTURE" };
    const auto title = juce::String (names[model]) + (gen2 && model < 3 ? " II" : "");
    {
        G::ScopedSaveState frame (g);
        g.reduceClipRegion (grille.toNearestInt());
        for (float x : { 205.f, 744.f })
        {
            fade (g,{x,133,145,117},hex (0x443f3d),black,13);
            for (int j=0;j<20;++j) fill (g, {x+8.f+6.6f*(float)j,140,2,106},hex (0x161515));
        }
        if (! glass && ! copper)
        {
            for (float x : { 358.f,439.f,520.f,601.f,682.f,763.f }) valve (g,x,249,light,1.14f);
            wireScreen (g,grille,31,.96f);
            tread (g,101,104);
            stroke (g, {{789,251},{912,104},{1020,104},{1020,251}},hex (0x161719),1,true);
            wireScreen (g,{918,104,101,147},11,.55f);
            stroke (g,{{790,251},{913,104},{1018,104}},metal.brighter (.46f),6);
            stroke (g,{{940,151},{925,151},{870,216},{870,247}},metal.brighter (.36f),5);
            Rect badge {375,141,370,76};
            shadow (g,badge,6);
            fade (g,badge,hex (0xaaa79f),black,5);
            fade (g,badge.reduced (2),hex (0x38383b),hex (0x171719),4);
            grain (g,badge.reduced (2),.2f,4,true);
            for (float x : {387.f,733.f}) screw (g,x,178);
            text (g,title,badge.translated (1,4),49,black,true,J::centred,.036f);
            text (g,title,badge.translated (0,-1),49,hex (0xddd9d2),true,J::centred,.036f);
            grain (g,badge.reduced (4),.117f,3,true);
        }
        else
        {
            if (copper)
            {
                casting (g,{101,104,321,147},metal,8,18);
                for (int k=0;k<12;++k)
                    for (float top : {114.f,211.f})
                    {
                        const Rect slot { 125+24.f*(float)k,top,12,30 };
                        fill (g,slot.translated (0,1.5f),hex (0xeda470),5);
                        fill (g,slot,black,5);
                    }
                for (float x : {494.f,605.f,716.f}) valve (g,x,247,light,1.2f);
                wireScreen (g,{426,104,355,147},12,.52f);
                casting (g,{784,104,235,147},metal.darker (.32f),8,71);
            }
            else
            {
                for (float x : { 213.f,394.f,467.f,660.f,733.f })
                    valve (g,x,243,hex (0x987bee),1.16f);
                for (float sign : {-1.f,1.f})
                {
                    G::ScopedSaveState side (g);
                    g.addTransform (juce::AffineTransform::scale (sign,1).translated (560,177));
                    for (int j = 0; j < 3; ++j)
                    {
                        const float q = 6.f * (float)j;
                        stroke (g,{{0,-61+q},{21-q,-34},{6,-19},{6,20},{64,-30+q},{95,0},{46,46-q},{0,7-q}},
                                light.withAlpha (.91f),1.55f);
                        stroke (g,{{0,-29+q},{33,0},{96,q},{223,q}},light.withAlpha (.68f),1.3f);
                    }
                }
                glow (g,560,175,114,light.withAlpha (.24f));
                stroke (g,{{101,104},{695,104},{195,251},{101,251}},hex (0xcbdbee).withAlpha (.079f),1,true);
            }
            const Rect badge {128,146,265,64};
            shadow (g,badge,8);
            fade (g,badge,copper ? hex (0xc18a6c) : light,metal.darker (1.f),8);
            fade (g,badge.reduced (2),copper ? hex (0x946045) : hex (0x22343c),copper ? hex (0x593226) : hex (0x12212a),7);
            text (g,title,badge.translated (0,-6),32,copper ? hex (0xffdeac) : hex (0xc9f9ff),true,J::centred,.054f);
            text (g,copper ? "ORGANIC HIGH GAIN" : "CLEAN + AMBIENT",{146,188,229,15},10,theme::pale,true,J::centred,.16f);
            for (float x : {140.f,381.f}) screw (g,x,178);
            meterFace (g,900,175,1.f);
            text (g,"OUTPUT",{836,226,128,18},10,theme::pale,true,J::centred,.14f);
        }
        for (float x : {119.f,1001.f}) for (float y : {121.f,234.f}) bolt (g,x,y);
        grain (g,grille,.052f);
    }
    const Rect panel {101,255,918,139};
    fade (g,panel,metal,metal.darker (1.52f),5);
    fade (g,panel.withHeight (13),black.withAlpha (.69f),black.withAlpha (0.f));
    grain (g,panel,.11f,4,true);
    for (float x : {112.f,1008.f}) for (float y : {269.f,380.f}) screw (g,x,y);
    jack (g,151,312);
    text (g,"INPUT",{115,273,72,17},11,theme::pale,true,J::centred,.09f);
    juce::Path lead;
    lead.startNewSubPath (151,319); lead.cubicTo (145,406,106,436,97,473);
    g.setColour (black); g.strokePath (lead,juce::PathStrokeType (12));
    g.setColour (hex (0x343638)); g.strokePath (lead,juce::PathStrokeType (2));
    fade (g,{142,306,18,47},hex (0x99958a),black,5);
    for (int i = 0; i < 6; ++i) fill (g,{144,331.f+(float)i*3,14,1},black);
    text (g,"POWER",{896,349,102,18},11,theme::pale,true,J::centred,.1f);
}
} // namespace strata::hardware
