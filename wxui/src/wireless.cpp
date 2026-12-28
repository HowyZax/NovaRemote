// AI: receiver pages, after the old Lua page (NovaTouch devaqt/rx12/view.lua). app.cpp
// builds two: RX8 / RX12 for a receiver on the serial port, and Nova Receivers for
// the Nova's own MRX modules. Each has its own rx::Receivers and meter prefix.
// One cell per receiver module with its A and B channels side by side; single
// mode hides B and shows both antennas on A. Clicking a channel calls the edit
// callback, and app.cpp asks for the frequency. The cells are built once and only
// moved between rows, because the canvas keeps a pointer to a pressed button.
#include "pages.h"
#include "meter.h"
#include "painter.h"
#include "receivers.h"
#include "theme.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {

constexpr int kModules = rx::Receivers::kMaxModules;
constexpr int kRows = 4;

const Color kWhite = theme::kText;
const Color kGood = Color::rgb(0x28BA62);
const Color kBad = Color::rgb(0xEF4444);

bool BlinkOff() {
    using namespace std::chrono;
    return (duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count() / 500) % 2 != 0;
}

// Stepped bars like the old WirelessSignal: RF 30-80 fills them, red when unlocked.
void PaintSignal(Painter& p, const Rect& r, int rf, bool locked) {
    int bars = 25;
    float barW = std::floor(r.w / bars) - 1;
    while (barW < 2 && bars > 4) {
        --bars;
        barW = std::floor(r.w / bars) - 1;
    }
    if (barW < 1 || r.h < 4) return;
    const float level = std::clamp((rf - 30) / 50.f, 0.f, 1.f);
    const Color on = locked ? kGood : kBad;
    const Color off = theme::mix(theme::kLine, on, locked ? 0.f : 0.25f);
    float x = r.x;
    for (int i = 1; i <= bars; ++i) {
        float h = r.h * i / (bars + 1);
        p.fillRect(Rect{ x, r.bottom() - h, barW, h }, (float)i / bars > level ? off : on);
        x += barW + 1;
    }
    p.setFont(std::max(9, (int)(r.h * 0.5f)), true);
    p.textIn(std::to_string(rf), Rect{ r.x, r.y, r.w * 0.5f, r.h * 0.6f }, "left", true, kWhite);
}

// Transmitter battery, shown only while locked. Red at a quarter, blinking when nearly empty.
void PaintBattery(Painter& p, const Rect& r, int battery, bool locked) {
    if (!locked || r.w < 4 || r.h < 2) return;
    if (battery <= 1 && BlinkOff()) return;
    const float level = std::clamp(battery / 15.f, 0.f, 1.f);
    const bool low = level <= 0.25f;
    p.fillRect(r, low ? theme::mix(theme::kLine, kBad, 0.35f) : theme::kLine);
    p.fillRect(Rect{ r.x, r.y, r.w * level, r.h }, low ? kBad : kGood);
}

Color TransportColor(int transport, bool locked) {
    if (!locked) return theme::kDim;
    switch (transport) {
    case 1: return kWhite;
    case 2: return theme::kPlay;
    case 3: return NamedColor("orangered");
    default: return NamedColor("lightgray");
    }
}

class RxChannelView : public Button {
public:
    std::string title, freq, txId, txName;
    int rf[2] = { 0, 0 };       // [1] is antenna B, shown in single mode
    bool twoAntennas = false;
    bool locked = false;
    bool stereo = false;
    int battery = 0;
    int transport = 0;
    Meter meterL, meterR;

    RxChannelView() {
        style = "none";
        meterL.vertical = meterR.vertical = true;
    }

    void onPaintContents(Painter& p) override {
        const Color back = Color::rgb(locked ? 0x2A2F37 : 0x43282B);
        p.styledRect(bounds, "cell.panel", back, pressed ? "down" : hover ? "hover" : "up");
        const Rect r = bounds.shrink(5, 4);
        if (r.w < 24 || r.h < 48) return;
        const float lineH = std::clamp(r.h * 0.14f, 14.f, 30.f);
        const Rect top{ r.x, r.y, r.w, lineH };
        const Rect sig{ r.x, top.bottom() + 4, r.w, std::clamp(r.h * 0.2f, 14.f, 56.f) };
        const Rect tx{ r.x, r.bottom() - lineH, r.w, lineH };
        const Rect meters{ r.x, sig.bottom() + 6, r.w, tx.y - 6 - (sig.bottom() + 6) };

        p.setFont((int)(lineH * 0.85f), true);
        p.textIn(title, Rect{ top.x - 4, top.y, top.w * 0.5f, top.h }, "left", true, kWhite);
        p.setFont((int)(lineH * 0.85f), true);
        p.textIn(freq, Rect{ top.x + top.w * 0.4f, top.y, top.w * 0.6f, top.h }, "right", true,
                 NamedColor("gold"));

        Rect mid;
        if (twoAntennas) {
            const float w = sig.w * 0.38f;
            PaintSignal(p, Rect{ sig.x, sig.y, w, sig.h }, rf[0], locked);
            PaintSignal(p, Rect{ sig.right() - w, sig.y, w, sig.h }, rf[1], locked);
            mid = Rect{ sig.x + w + 4, sig.y, sig.w - 2 * w - 8, sig.h };
        } else {
            const float w = sig.w * 0.6f;
            PaintSignal(p, Rect{ sig.x, sig.y, w, sig.h }, rf[0], locked);
            mid = Rect{ sig.x + w + 6, sig.y, sig.w - w - 6, sig.h };
        }
        static const char* const kTransport[] = { "---", "STOP", "PLAY", "REC" };
        const Rect state{ mid.x, mid.y, mid.w, mid.h * 0.55f };
        p.setFont(std::max(9, (int)(state.h * 0.8f)), true);
        p.textIn(kTransport[transport & 3], state, "center", true, TransportColor(transport, locked));
        PaintBattery(p, Rect{ mid.x + mid.w * 0.1f, mid.y + mid.h * 0.65f, mid.w * 0.8f, mid.h * 0.3f },
                     battery, locked);

        if (meters.h > 8) {
            const float w = std::min(meters.w * 0.25f, 40.f);
            if (stereo) {
                meterL.bounds = Rect{ meters.hcenter() - 3 - w, meters.y, w, meters.h };
                meterR.bounds = Rect{ meters.hcenter() + 3, meters.y, w, meters.h };
                meterL.onPaintContents(p);
                meterR.onPaintContents(p);
            } else {
                meterL.bounds = Rect{ meters.hcenter() - w * 0.5f, meters.y, w, meters.h };
                meterL.onPaintContents(p);
            }
        }

        const Rect idBox{ tx.x, tx.y, std::min(tx.w * 0.25f, tx.h * 2.5f), tx.h };
        const Rect nameBox{ idBox.right() + 3, tx.y, tx.right() - idBox.right() - 3, tx.h };
        p.styledRect(idBox, "cell.panel", theme::kPanel);
        p.styledRect(nameBox, "cell.panel", theme::kPanel);
        p.setFont((int)(tx.h * 0.75f), true);
        p.textIn(txId, idBox, "center", true, NamedColor("gold"));
        p.setFont((int)(tx.h * 0.75f), false);
        p.textIn(txName, nameBox, "center", true, locked ? kWhite : NamedColor("lightgray"));
    }
};

class RxModuleCell : public Panel {
public:
    RxChannelView* side[2] = {};
    Label* empty = nullptr;

    RxModuleCell() : Panel(LayoutDir::Row) {
        style = "panel.bg";
        background = theme::kPanel;
        margin = 3;
    }
};

class RxPage : public Page {
public:
    Label* info = nullptr;
    Panel* rows[kRows] = {};
    RxModuleCell* cells[kModules] = {};
    int shown = 0;

    explicit RxPage(const std::string& title) : Page(title) {}
};

// Cells shown for a module count: 2x2, 3x2, then four across.
int CellsFor(int count) {
    const int cols = count <= 4 ? 2 : count <= 6 ? 3 : 4;
    const int rows = std::min(kRows, (count + cols - 1) / cols);
    return rows * cols;
}

void ArrangeGrid(RxPage& page, int count) {
    const int shown = CellsFor(count);
    const int cols = shown == 4 ? 2 : shown == 6 ? 3 : 4;
    std::vector<std::unique_ptr<Control>> owned(kModules);
    for (Panel* row : page.rows) {
        for (auto& child : row->children) {
            for (int m = 0; m < kModules; ++m)
                if (child.get() == page.cells[m]) owned[m] = std::move(child);
        }
        row->children.clear();
    }
    for (int m = 0; m < kModules; ++m) {
        owned[m]->visible = m < shown;
        page.rows[m < shown ? m / cols : 0]->add(std::move(owned[m]));
    }
    for (int r = 0; r < kRows; ++r)
        page.rows[r]->visible = r * cols < shown;
    page.shown = shown;
}

bool Show(Control* c, bool visible) {
    if (c->visible == visible) return false;
    c->visible = visible;
    return true;
}

} // namespace

std::unique_ptr<Page> BuildWirelessPage(const std::string& title, const std::string& meterPrefix) {
    auto page = std::make_unique<RxPage>(title);
    page->dir = LayoutDir::Column;
    page->margin = 6;

    auto info = std::make_unique<Label>();
    info->id = "RxInfo";
    info->style = "fill";
    info->background = theme::kBar;
    info->bold = true;
    info->fixedFrac = 0.06f;
    page->info = info.get();
    page->add(std::move(info));

    auto grid = std::make_unique<Panel>(LayoutDir::Column);
    grid->style = "none";
    grid->margin = 0;
    for (int r = 0; r < kRows; ++r) {
        auto row = std::make_unique<Panel>(LayoutDir::Row);
        row->style = "none";
        row->margin = 4;
        page->rows[r] = row.get();
        grid->add(std::move(row));
    }
    for (int m = 0; m < kModules; ++m) {
        auto cell = std::make_unique<RxModuleCell>();
        cell->id = "RxModule" + std::to_string(m + 1);
        for (int s = 0; s < 2; ++s) {
            auto ch = std::make_unique<RxChannelView>();
            ch->id = "RxChannel" + std::to_string(2 * m + s + 1);
            ch->title = "RX " + std::to_string(2 * m + s + 1);
            ch->meterL.source = ch->meterR.source = rx::MeterSource(meterPrefix, m);
            ch->meterL.tag = 2 * s + 1;
            ch->meterR.tag = 2 * s + 2;
            ch->visible = false;
            cell->side[s] = ch.get();
            cell->add(std::move(ch));
        }
        auto empty = std::make_unique<Label>();
        empty->text = "No module";
        empty->align = "center";
        empty->style = "none";
        empty->color = NamedColor("lightgray");
        cell->empty = empty.get();
        cell->add(std::move(empty));
        page->cells[m] = cell.get();
        page->rows[0]->add(std::move(cell));
    }
    page->add(std::move(grid));
    ArrangeGrid(*page, 4);
    return page;
}

void SetWirelessEdit(Page& page, std::function<void(int module, int side)> edit) {
    auto* rp = dynamic_cast<RxPage*>(&page);
    if (!rp) return;
    for (int m = 0; m < kModules; ++m)
        for (int s = 0; s < 2; ++s)
            rp->cells[m]->side[s]->click = [edit, m, s] { edit(m, s); };
}

bool SyncWirelessPage(Page& page, const rx::Receivers& receivers, const std::string& info, bool alert) {
    auto* rp = dynamic_cast<RxPage*>(&page);
    if (!rp) return false;
    bool relayout = false;
    if (CellsFor(receivers.moduleCount()) != rp->shown) {
        ArrangeGrid(*rp, receivers.moduleCount());
        relayout = true;
    }
    rp->info->text = info;
    rp->info->background = alert ? theme::kAlert : theme::kBar;
    for (int m = 0; m < rp->shown; ++m) {
        const rx::Module& mod = receivers.modules[m];
        RxModuleCell* cell = rp->cells[m];
        relayout |= Show(cell->side[0], mod.present);
        relayout |= Show(cell->side[1], mod.present && !mod.single);
        relayout |= Show(cell->empty, !mod.present);
        for (int s = 0; s < 2; ++s) {
            const rx::Side& side = mod.side[s];
            RxChannelView* ch = cell->side[s];
            char freq[16];
            std::snprintf(freq, sizeof(freq), "%d.%d", side.freq / 10, side.freq % 10);
            ch->freq = freq;
            ch->rf[0] = side.rf;
            ch->rf[1] = mod.side[1].rf;
            ch->twoAntennas = mod.single;
            ch->locked = side.locked;
            ch->stereo = side.stereo;
            ch->battery = side.battery;
            ch->transport = side.transport;
            ch->txId = (side.txId || !side.txName.empty()) ? std::to_string(side.txId) : "";
            ch->txName = side.txName;
        }
    }
    return relayout;
}
