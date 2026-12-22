#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <cmath>
#include <string>
#include "adblock.hpp"

namespace Vortex {

inline void DrawVectorIcon(Gdiplus::Graphics& g, int iconKind, const RECT& rc, const Gdiplus::Color& col, bool filled = false) {
    float cx = (rc.left + rc.right) * 0.5f;
    float cy = (rc.top + rc.bottom) * 0.5f;
    float sz = 14.0f;
    float half = sz * 0.5f;

    Gdiplus::Pen pen(col, 1.55f);
    pen.SetStartCap(Gdiplus::LineCapRound);
    pen.SetEndCap(Gdiplus::LineCapRound);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Gdiplus::SolidBrush br(col);

    switch (iconKind) {
        case 1: // Minimize
            g.DrawLine(&pen, cx - 5.0f, cy + 1.0f, cx + 5.0f, cy + 1.0f);
            break;
        case 2: // Maximize
            g.DrawRectangle(&pen, cx - 4.5f, cy - 4.5f, 9.0f, 9.0f);
            break;
        case 3: // Close X
            g.DrawLine(&pen, cx - 4.2f, cy - 4.2f, cx + 4.2f, cy + 4.2f);
            g.DrawLine(&pen, cx + 4.2f, cy - 4.2f, cx - 4.2f, cy + 4.2f);
            break;
        case 4: // Plus (+)
            g.DrawLine(&pen, cx - 4.8f, cy, cx + 4.8f, cy);
            g.DrawLine(&pen, cx, cy - 4.8f, cx, cy + 4.8f);
            break;
        case 5: // Back arrow
            g.DrawLine(&pen, cx + 4.5f, cy, cx - 4.5f, cy);
            g.DrawLine(&pen, cx - 0.5f, cy - 4.0f, cx - 4.5f, cy);
            g.DrawLine(&pen, cx - 0.5f, cy + 4.0f, cx - 4.5f, cy);
            break;
        case 6: // Forward arrow
            g.DrawLine(&pen, cx - 4.5f, cy, cx + 4.5f, cy);
            g.DrawLine(&pen, cx + 0.5f, cy - 4.0f, cx + 4.5f, cy);
            g.DrawLine(&pen, cx + 0.5f, cy + 4.0f, cx + 4.5f, cy);
            break;
        case 7: // Reload
            g.DrawArc(&pen, cx - 5.0f, cy - 5.0f, 10.0f, 10.0f, -45.0f, 290.0f);
            g.DrawLine(&pen, cx + 3.5f, cy - 5.8f, cx + 4.2f, cy - 2.2f);
            g.DrawLine(&pen, cx + 1.0f, cy - 2.5f, cx + 4.2f, cy - 2.2f);
            break;
        case 8: { // Home
            Gdiplus::PointF roof[3] = {{cx - 5.8f, cy - 0.5f}, {cx, cy - 5.8f}, {cx + 5.8f, cy - 0.5f}};
            g.DrawLines(&pen, roof, 3);
            Gdiplus::PointF body[4] = {{cx - 4.2f, cy - 1.0f}, {cx - 4.2f, cy + 5.2f}, {cx + 4.2f, cy + 5.2f}, {cx + 4.2f, cy - 1.0f}};
            g.DrawLines(&pen, body, 4);
            break;
        }
        case 9: { // Star (Bookmark)
            Gdiplus::PointF pts[10];
            for (int i = 0; i < 10; ++i) {
                float ang = -1.5707963f + i * 0.6283185f;
                float r = (i % 2 == 0) ? 6.2f : 2.6f;
                pts[i] = {cx + std::cos(ang) * r, cy + std::sin(ang) * r};
            }
            if (filled) g.FillPolygon(&br, pts, 10);
            g.DrawPolygon(&pen, pts, 10);
            break;
        }
        case 10: { // Shield (AdBlock)
            Gdiplus::GraphicsPath p;
            p.AddLine(cx, cy - 6.2f, cx + 5.2f, cy - 4.0f);
            p.AddLine(cx + 5.2f, cy - 4.0f, cx + 4.8f, cy + 0.8f);
            p.AddBezier(cx + 4.8f, cy + 0.8f, cx + 4.2f, cy + 3.6f, cx + 2.0f, cy + 5.4f, cx, cy + 6.4f);
            p.AddBezier(cx, cy + 6.4f, cx - 2.0f, cy + 5.4f, cx - 4.2f, cy + 3.6f, cx - 4.8f, cy + 0.8f);
            p.AddLine(cx - 4.8f, cy + 0.8f, cx - 5.2f, cy - 4.0f);
            p.CloseFigure();
            if (filled) {
                Gdiplus::SolidBrush fillBr(Gdiplus::Color(48, col.GetR(), col.GetG(), col.GetB()));
                g.FillPath(&fillBr, &p);
            }
            g.DrawPath(&pen, &p);
            if (filled) {
                Gdiplus::PointF chk[3] = {{cx - 2.4f, cy + 0.1f}, {cx - 0.6f, cy + 2.0f}, {cx + 2.7f, cy - 1.8f}};
                g.DrawLines(&pen, chk, 3);
            }
            break;
        }
        case 11: { // Split View (2 side-by-side panes)
            Gdiplus::GraphicsPath p;
            float r = 1.8f, x = cx - 6.0f, y = cy - 4.8f, w = 12.0f, h = 9.6f;
            p.AddArc(x, y, r * 2, r * 2, 180, 90);
            p.AddArc(x + w - r * 2, y, r * 2, r * 2, 270, 90);
            p.AddArc(x + w - r * 2, y + h - r * 2, r * 2, r * 2, 0, 90);
            p.AddArc(x, y + h - r * 2, r * 2, r * 2, 90, 90);
            p.CloseFigure();
            g.DrawPath(&pen, &p);
            g.DrawLine(&pen, cx, y, cx, y + h);
            break;
        }
        case 12: { // Crescent Moon (Tab Sleep)
            Gdiplus::GraphicsPath p;
            p.AddArc(cx - 5.5f, cy - 5.5f, 11.0f, 11.0f, 40.0f, 260.0f);
            p.AddArc(cx - 2.2f, cy - 5.8f, 9.2f, 9.2f, 290.0f, -195.0f);
            p.CloseFigure();
            g.DrawPath(&pen, &p);
            break;
        }
        case 13: { // Lightning Bolt (Game Mode)
            Gdiplus::PointF pts[6] = {
                {cx + 0.8f, cy - 6.0f},
                {cx - 4.2f, cy + 0.5f},
                {cx - 0.3f, cy + 0.5f},
                {cx - 1.2f, cy + 6.0f},
                {cx + 4.4f, cy - 0.8f},
                {cx + 0.4f, cy - 0.8f},
            };
            if (filled) g.FillPolygon(&br, pts, 6);
            g.DrawPolygon(&pen, pts, 6);
            break;
        }
        case 14: { // Pushpin (Always-on-top)
            g.DrawLine(&pen, cx - 3.6f, cy - 4.8f, cx + 3.6f, cy - 4.8f);
            g.DrawLine(&pen, cx - 2.6f, cy - 4.8f, cx - 2.0f, cy - 0.6f);
            g.DrawLine(&pen, cx + 2.6f, cy - 4.8f, cx + 2.0f, cy - 0.6f);
            g.DrawLine(&pen, cx - 4.5f, cy + 0.6f, cx + 4.5f, cy + 0.6f);
            g.DrawLine(&pen, cx, cy + 0.6f, cx, cy + 6.0f);
            break;
        }
        case 15: { // Gear / Settings
            g.DrawEllipse(&pen, cx - 2.4f, cy - 2.4f, 4.8f, 4.8f);
            for (int i = 0; i < 8; ++i) {
                float a = i * 0.785398f;
                g.DrawLine(&pen, cx + std::cos(a) * 4.2f, cy + std::sin(a) * 4.2f,
                                 cx + std::cos(a) * 5.8f, cy + std::sin(a) * 5.8f);
            }
            g.DrawEllipse(&pen, cx - 4.2f, cy - 4.2f, 8.4f, 8.4f);
            break;
        }
        case 16: { // Notes (pencil/pad)
            g.DrawRectangle(&pen, cx - 4.8f, cy - 5.2f, 9.6f, 10.4f);
            g.DrawLine(&pen, cx - 2.6f, cy - 1.8f, cx + 2.6f, cy - 1.8f);
            g.DrawLine(&pen, cx - 2.6f, cy + 1.0f, cx + 2.6f, cy + 1.0f);
            g.DrawLine(&pen, cx - 2.6f, cy + 3.4f, cx + 0.8f, cy + 3.4f);
            break;
        }
        case 17: { // History (clock)
            g.DrawEllipse(&pen, cx - 5.4f, cy - 5.4f, 10.8f, 10.8f);
            g.DrawLine(&pen, cx, cy - 3.2f, cx, cy + 0.2f);
            g.DrawLine(&pen, cx, cy + 0.2f, cx + 2.5f, cy + 1.6f);
            break;
        }
        case 18: { // Globe + Zap dot (Zapret)
            g.DrawEllipse(&pen, cx - 5.2f, cy - 5.2f, 10.4f, 10.4f);
            g.DrawEllipse(&pen, cx - 2.4f, cy - 5.2f, 4.8f, 10.4f);
            g.DrawLine(&pen, cx - 5.0f, cy, cx + 5.0f, cy);
            if (filled) {
                Gdiplus::SolidBrush dotBr(col);
                g.FillEllipse(&dotBr, cx + 2.2f, cy - 5.5f, 4.2f, 4.2f);
            }
            break;
        }
        default:
            (void)half;
            break;
    }
}

inline void DrawTabBadge(Gdiplus::Graphics& g, const RECT& tabRc, const std::wstring& url) {
    float bw = 16.0f, bh = 16.0f, r = 4.0f;
    float bx = static_cast<float>(tabRc.left + 7);
    if ((tabRc.right - tabRc.left) <= 38) {
        // Center badge neatly inside narrow square sidebar buttons
        bx = static_cast<float>(tabRc.left) + ((tabRc.right - tabRc.left) - bw) * 0.5f;
    }
    float by = static_cast<float>(tabRc.top) + ((tabRc.bottom - tabRc.top) - bh) * 0.5f;

    Gdiplus::GraphicsPath p;
    p.AddArc(bx, by, r * 2, r * 2, 180, 90);
    p.AddArc(bx + bw - r * 2, by, r * 2, r * 2, 270, 90);
    p.AddArc(bx + bw - r * 2, by + bh - r * 2, r * 2, r * 2, 0, 90);
    p.AddArc(bx, by + bh - r * 2, r * 2, r * 2, 90, 90);
    p.CloseFigure();

    std::wstring low = ToLowerAsciiW(url);
    Gdiplus::Color bg(255, 63, 63, 78);
    std::wstring txt;
    bool playTri = false;

    if (low.find(L"youtube.com") != std::wstring::npos || low.find(L"youtu.be") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 220, 38, 38);
        playTri = true;
    } else if (low.find(L"vkvideo.ru") != std::wstring::npos || low.find(L"vk.com") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 37, 99, 235);
        txt = L"V";
    } else if (low.find(L"github.com") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 45, 45, 56);
        txt = L"G";
    } else if (low.find(L"discord.com") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 88, 101, 242);
        txt = L"D";
    } else if (low.find(L"telegram.org") != std::wstring::npos || low.find(L"t.me") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 14, 165, 233);
        txt = L"T";
    } else if (low.find(L"translate.yandex") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 217, 119, 6);
        txt = L"A";
    } else if (low.find(L"yandex.") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 239, 68, 68);
        txt = L"Я";
    } else if (low.find(L"google.") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 59, 130, 246);
        txt = L"G";
    } else if (low.find(L"point-rp.ru") != std::wstring::npos) {
        bg = Gdiplus::Color(255, 124, 58, 237);
        txt = L"R";
    } else if (low.rfind(L"vortex://home", 0) == 0) {
        bg = Gdiplus::Color(255, 124, 58, 237);
        txt = L"V";
    } else if (low.rfind(L"vortex://settings", 0) == 0) {
        bg = Gdiplus::Color(255, 90, 90, 112);
        txt = L"S";
    } else if (low.rfind(L"vortex://zapret", 0) == 0) {
        bg = Gdiplus::Color(255, 16, 185, 129);
        txt = L"Z";
    } else if (low.rfind(L"vortex://bookmarks", 0) == 0) {
        bg = Gdiplus::Color(255, 217, 119, 6);
        txt = L"★";
    } else if (low.rfind(L"vortex://history", 0) == 0) {
        bg = Gdiplus::Color(255, 79, 70, 229);
        txt = L"H";
    } else {
        std::wstring host = ExtractHostW(low);
        if (host.rfind(L"www.", 0) == 0) host = host.substr(4);
        if (!host.empty()) {
            wchar_t c = host[0];
            if (c >= L'a' && c <= L'z') c = static_cast<wchar_t>(c - L'a' + L'A');
            txt.push_back(c);
        } else {
            txt = L"•";
        }
    }

    Gdiplus::SolidBrush fill(bg);
    g.FillPath(&fill, &p);

    Gdiplus::SolidBrush white(Gdiplus::Color(255, 255, 255, 255));
    if (playTri) {
        Gdiplus::PointF tri[3] = {
            {bx + 6.0f, by + 4.3f},
            {bx + 6.0f, by + 11.7f},
            {bx + 12.2f, by + 8.0f}
        };
        g.FillPolygon(&white, tri, 3);
    } else if (!txt.empty()) {
        Gdiplus::Font f(L"Segoe UI", 7.2f, Gdiplus::FontStyleBold);
        Gdiplus::StringFormat sf;
        sf.SetAlignment(Gdiplus::StringAlignmentCenter);
        sf.SetLineAlignment(Gdiplus::StringAlignmentCenter);
        g.DrawString(txt.c_str(), -1, &f, Gdiplus::RectF(bx, by, bw, bh), &sf, &white);
    }
}

} // namespace Vortex
