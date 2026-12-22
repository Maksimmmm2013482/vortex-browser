#pragma once
#include <windows.h>
#include <gdiplus.h>
#include <cmath>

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

} // namespace Vortex
