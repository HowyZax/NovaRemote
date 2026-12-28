#include "painter.h"
#include "theme.h"
#include <algorithm>
#include <cmath>
#include <map>

Painter::Painter(wxDC& dc)
    : dc_(dc)
    , font_(wxFontInfo(12).Family(wxFONTFAMILY_SWISS))
{
    wxSize sz = dc.GetSize();
    clip_ = Rect{ 0, 0, (float)sz.x, (float)sz.y };
    dc_.SetFont(font_);
}

wxGraphicsContext* Painter::makeGc() {
    wxGraphicsContext* gc = wxGraphicsContext::CreateFromUnknownDC(dc_);
    if (!gc) return nullptr;
    if (clip_.w > 0 && clip_.h > 0)
        gc->Clip(clip_.x, clip_.y, clip_.w, clip_.h);
    return gc;
}

void Painter::setClip(const Rect& r) {
    clip_ = r;
    dc_.DestroyClippingRegion();
    if (r.w > 0 && r.h > 0)
        dc_.SetClippingRegion((int)r.x, (int)r.y, (int)r.w, (int)r.h);
}

void Painter::setPen(Color c) { pen_ = c; }
void Painter::setPen(const std::string& name) { pen_ = NamedColor(name, pen_); }
void Painter::setBrush(Color c) { (void)c; }

void Painter::setFont(int pixelSize, bool bold, bool mono) {
    px_ = std::max(8, pixelSize);
    bold_ = bold;
    mono_ = mono;
    // Every page draws again 20 times a second, and making a font is slow, so keep them.
    // Never freed: wxWidgets is already shut down when statics are destroyed.
    static auto& fonts = *new std::map<int, wxFont>;
    wxFont& f = fonts[px_ * 4 + (bold ? 2 : 0) + (mono ? 1 : 0)];
    if (!f.IsOk()) {
        wxFontInfo info(wxSize(0, px_));
        info.Family(mono ? wxFONTFAMILY_TELETYPE : wxFONTFAMILY_SWISS);
#if defined(__WXMSW__)
        info.FaceName(mono ? "Consolas" : bold ? "Segoe UI Semibold" : "Segoe UI");
        if (mono && bold) info.Bold();
#else
        if (mono) info.FaceName("Menlo");
        if (bold) info.Bold();
#endif
        f = wxFont(info);
    }
    font_ = f;
    dc_.SetFont(font_);
}

void Painter::fill(Color c) { fillRect(clip_, c); }
void Painter::fill(const std::string& name) { fill(NamedColor(name)); }

void Painter::fillRect(const Rect& r, Color c) {
    if (r.w <= 0 || r.h <= 0) return;
    dc_.SetPen(*wxTRANSPARENT_PEN);
    dc_.SetBrush(wxBrush(wx(c)));
    dc_.DrawRectangle((int)r.x, (int)r.y, (int)r.w, (int)r.h);
}

void Painter::fillRect(const Rect& r, const std::string& name) {
    fillRect(r, NamedColor(name));
}

// Two fills, border then face, on whole pixels. A pen would straddle pixels and blur.
void Painter::drawRounded(const Rect& in, Color fill, Color border, int radius, int borderSize) {
    const float x = std::ceil(in.x), y = std::ceil(in.y);
    const float w = std::floor(in.right()) - x, h = std::floor(in.bottom()) - y;
    if (w <= 0 || h <= 0) return;
    wxGraphicsContext* gc = makeGc();
    if (!gc) {
        fillRect(Rect{ x, y, w, h }, fill);
        return;
    }
    gc->SetPen(*wxTRANSPARENT_PEN);
    const double b = borderSize;
    if (b > 0) {
        gc->SetBrush(wxBrush(wx(border)));
        gc->DrawRoundedRectangle(x, y, w, h, radius);
    }
    if (w > 2 * b && h > 2 * b) {
        gc->SetBrush(wxBrush(wx(fill)));
        gc->DrawRoundedRectangle(x + b, y + b, w - 2 * b, h - 2 * b, std::max(1.0, radius - b));
    }
    delete gc;
}
void Painter::polyline(const std::vector<std::pair<float, float>>& pts, Color c, int width) {
    if (pts.size() < 2) return;
    wxGraphicsContext* gc = makeGc();
    if (!gc) return;
    wxGraphicsPath path = gc->CreatePath();
    path.MoveToPoint(pts[0].first, pts[0].second);
    for (size_t i = 1; i < pts.size(); ++i) path.AddLineToPoint(pts[i].first, pts[i].second);
    gc->SetPen(wxPen(wx(c), width));
    gc->StrokePath(path);
    delete gc;
}

void Painter::icon(const std::string& name, const Rect& r, Color c) {
    const float s = std::min(r.w, r.h);
    if (s <= 2) return;
    const float x0 = r.x + (r.w - s) * 0.5f;
    const float y0 = r.y + (r.h - s) * 0.5f;
    auto X = [&](float f) { return (double)(x0 + f * s); };
    auto Y = [&](float f) { return (double)(y0 + f * s); };
    wxGraphicsContext* gc = makeGc();
    if (!gc) return;
    gc->SetBrush(wxBrush(wx(c)));
    gc->SetPen(*wxTRANSPARENT_PEN);
    wxGraphicsPath path = gc->CreatePath();
    if (name == "home") {
        static const float pts[][2] = {
            { 0.50f, 0.06f }, { 0.97f, 0.50f }, { 0.83f, 0.50f }, { 0.83f, 0.94f },
            { 0.60f, 0.94f }, { 0.60f, 0.66f }, { 0.40f, 0.66f }, { 0.40f, 0.94f },
            { 0.17f, 0.94f }, { 0.17f, 0.50f }, { 0.03f, 0.50f },
        };
        path.MoveToPoint(X(pts[0][0]), Y(pts[0][1]));
        for (size_t i = 1; i < sizeof(pts) / sizeof(pts[0]); ++i)
            path.AddLineToPoint(X(pts[i][0]), Y(pts[i][1]));
        path.CloseSubpath();
        gc->FillPath(path);
    } else if (name == "reply") {
        path.MoveToPoint(X(0.04f), Y(0.40f));
        path.AddLineToPoint(X(0.44f), Y(0.08f));
        path.AddLineToPoint(X(0.44f), Y(0.72f));
        path.CloseSubpath();
        gc->FillPath(path);
        wxGraphicsPath tail = gc->CreatePath();
        tail.MoveToPoint(X(0.40f), Y(0.40f));
        tail.AddCurveToPoint(X(0.78f), Y(0.40f), X(0.96f), Y(0.56f), X(0.92f), Y(0.94f));
        wxPen pen(wx(c), std::max(1, (int)(s * 0.16f)));
        pen.SetCap(wxCAP_BUTT);
        gc->SetPen(pen);
        gc->StrokePath(tail);
    } else if (name == "headphones") {
        wxGraphicsPath band = gc->CreatePath();
        const double pi = 3.14159265358979;
        band.AddArc(X(0.5f), Y(0.56f), s * 0.38, pi, 2 * pi, true);
        gc->SetPen(wxPen(wx(c), std::max(1, (int)(s * 0.10f))));
        gc->StrokePath(band);
        gc->SetPen(*wxTRANSPARENT_PEN);
        gc->DrawRoundedRectangle(X(0.06f), Y(0.50f), s * 0.22, s * 0.44, s * 0.06);
        gc->DrawRoundedRectangle(X(0.72f), Y(0.50f), s * 0.22, s * 0.44, s * 0.06);
    }
    delete gc;
}

void Painter::styledRect(const Rect& r, const std::string& style, Color color,
                         const std::string& state) {
    if (style == "fill" || style == "bar") {
        fillRect(r, color);
        return;
    }
    const bool plain = color.lightness() == 0;   // black means no color was chosen
    if (style == "panel" || style == "panel.bg") {
        drawRounded(r, plain ? theme::kPanel : color, theme::kLine, 8, 1);
        return;
    }
    if (style == "panel.tint") {
        drawRounded(r, theme::mix(theme::kPanel, color, 0.10f), theme::mix(theme::kPanel, color, 0.55f), 8, 1);
        return;
    }
    if (style == "timecode") {
        drawRounded(r, color, theme::kLine, 8, 1);
        return;
    }

    Color face = plain ? theme::kButton : color;
    if (state == "down") face = theme::mix(face, theme::kWell, 0.35f);
    else if (state == "hover") face = face.lighter(10);

    if (style == "tab.bar") {
        fillRect(r, color);
        fillRect(Rect{ r.x, r.bottom() - 3, r.w, 3 }, theme::kTabOn);
        return;
    }
    if (style == "tab.nav" || style == "tab.nav.active") {
        // Round at the top, cut off square at the bottom. The tab being shown stands
        // taller and runs into the line under the tabs, which is the same color.
        const bool active = style == "tab.nav.active";
        const Rect old = clip_;
        const float top = active ? 2.f : 7.f;
        setClip(Rect{ r.x, r.y, r.w, r.h - (active ? 0.f : 3.f) });
        drawRounded(Rect{ r.x + 2, r.y + top, r.w - 4, r.h - top + 12 }, face,
                    active ? face : theme::mix(face, theme::kText, 0.22f), 9, 1);
        setClip(old);
        return;
    }
    if (style == "tab.back") {   // goes back a page, so it is a button and not a tab
        drawRounded(Rect{ r.x + 8, r.y + 7, r.w - 16, r.h - 15 }, face, theme::mix(face, theme::kText, 0.28f), 6, 1);
        return;
    }
    if (style == "cell.panel") {
        drawRounded(r, face, face, 6, 0);
        return;
    }
    if (style == "button.selected") {
        drawRounded(r, theme::mix(face, theme::kAccent, 0.22f), theme::kAccent, 6, 2);
        return;
    }
    // button, button.cell, tab
    drawRounded(r, face, theme::mix(face, theme::kText, 0.28f), 6, 1);
}
void Painter::box(const Rect& r, Color c) {
    if (r.w <= 0 || r.h <= 0) return;
    dc_.SetBrush(*wxTRANSPARENT_BRUSH);
    dc_.SetPen(wxPen(wx(c)));
    if ((int)r.w == 1)
        dc_.DrawLine((int)r.x, (int)r.y, (int)r.x, (int)r.bottom() - 1);
    else if ((int)r.h == 1)
        dc_.DrawLine((int)r.x, (int)r.y, (int)r.right() - 1, (int)r.y);
    else
        dc_.DrawRectangle((int)r.x, (int)r.y, (int)r.w, (int)r.h);
}

void Painter::box(const Rect& r, const std::string& name) {
    box(r, NamedColor(name));
}

void Painter::text(const std::string& s, float x, float y) {
    dc_.SetTextForeground(wx(pen_));
    dc_.SetFont(font_);
    dc_.DrawText(wxString::FromUTF8(s.c_str()), (int)x, (int)y);
}

void Painter::textIn(const std::string& s, const Rect& r,
                     const std::string& align, bool fit, Color color) {
    if (s.empty() || r.w <= 1 || r.h <= 1) return;
    dc_.SetFont(font_);
    wxString ws = wxString::FromUTF8(s.c_str());
    wxSize sz = dc_.GetTextExtent(ws);
    if (fit) {
        // Jump near the size that fits, then step down.
        const float ratio = std::min(sz.x > 0 ? r.w / sz.x : 1.f, sz.y > 0 ? (r.h + 4) / sz.y : 1.f);
        if (ratio < 1.f) {
            setFont((int)std::ceil(px_ * ratio) + 1, bold_, mono_);
            sz = dc_.GetTextExtent(ws);
        }
        // Segoe UI has empty space above and below the letters, so let it overhang a little.
        while (px_ > 8 && (sz.x > r.w || sz.y > r.h + 4)) {
            setFont(px_ - 1, bold_, mono_);
            sz = dc_.GetTextExtent(ws);
        }
    }
    float x = r.x;
    float y = r.y + (r.h - sz.y) * 0.5f;
    if (align == "center") x = r.x + (r.w - sz.x) * 0.5f;
    else if (align == "right") x = r.right() - sz.x;
    else if (align == "left") x = r.x + 4;
    dc_.SetTextForeground(wx(color));
    wxDCClipper clip(dc_, (int)r.x, (int)r.y, (int)r.w, (int)r.h);
    dc_.DrawText(ws, (int)x, (int)y);
}

wxSize Painter::textBounds(const std::string& s) const {
    return dc_.GetTextExtent(wxString::FromUTF8(s.c_str()));
}
