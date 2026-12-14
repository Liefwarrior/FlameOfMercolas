// The options page. See options_page.hpp.

#include "granadad/render/options_page.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/panel.hpp"

namespace granadad::render {

namespace {

/// Each tab carries its own hue, so the page says which tab it is before a
/// word of it is read: the keys page's own palette.
[[nodiscard]] Rgb tabAccent(int tab) noexcept {
    switch (tab) {
        case 1:
            return Rgb{0.52F, 0.72F, 0.92F};  // VIDEO
        case 2:
            return Rgb{0.52F, 0.82F, 0.48F};  // SOUND
        case 3:
            return Rgb{0.74F, 0.62F, 0.86F};  // GAME
        case 0:
        default:
            return Rgb{0.98F, 0.86F, 0.42F};  // CONTROLS
    }
}

constexpr Rgb kAlertInk{0.90F, 0.52F, 0.30F};

struct Composition {
    PanelMetric metric;
    PanelRect bounds;
    PanelRect interior;
    int tabRow = 0;
    int bodyRow = 0;
    int bodyRows = 0;
    std::vector<int> ruleRows;
    MasterDetail body;
    PanelRect tabBand;
    PanelRect bodyBand;
    PanelRect navBand;
    bool usable = false;
};

/// The list's share of the body. Narrower than the keys page's: a setting's
/// row is short, and its detail -- the bar, the default, the help -- is the
/// half of this page that does the explaining.
constexpr int kMasterShare = 48;
constexpr int kMinMasterCells = 22;
constexpr int kMinDetailCells = 26;
/// The most rows a list column holds before it scrolls, so a tall window
/// doesn't string twenty-five rows into one strip down the left.
constexpr int kMostRows = 26;

[[nodiscard]] Composition compose(int frameWidth, int frameHeight) {
    Composition out;
    out.metric = panelMetric(frameWidth, frameHeight);
    const int cells = out.metric.cellsIn(frameWidth);
    const int rows = out.metric.rowsIn(frameHeight);
    if (cells < 8 || rows < 10) {
        return out;
    }
    out.bounds = PanelRect{(frameWidth - out.metric.widthOf(cells)) / 2,
                           (frameHeight - out.metric.heightOf(rows)) / 2,
                           out.metric.widthOf(cells), out.metric.heightOf(rows)};
    out.interior = PanelRect{out.bounds.x + out.metric.cellW(), out.bounds.y + out.metric.cellH(),
                             out.metric.widthOf(cells - 2), out.metric.heightOf(rows - 2)};
    const std::vector<PanelRect> bands = splitRows(out.interior, out.metric,
                                                   {
                                                       spanCells(1),   // the tab row
                                                       spanCells(1),   // rule
                                                       spanWeight(1),  // the body
                                                       spanCells(1),   // rule
                                                       spanCells(1),   // the foot
                                                   });
    const auto rowOf = [&out](const PanelRect& band) {
        return (band.y - out.interior.y) / out.metric.cellH();
    };
    out.tabBand = bands[0];
    out.tabRow = rowOf(bands[0]);
    out.bodyBand = bands[2];
    out.bodyRow = rowOf(bands[2]);
    out.bodyRows = out.metric.rowsIn(bands[2].h);
    out.navBand = bands[4];
    out.ruleRows = {rowOf(bands[1]), rowOf(bands[3])};
    out.body = splitMasterDetail(out.bodyBand, out.metric, kMasterShare, kMinMasterCells,
                                 kMinDetailCells);
    out.usable = out.bodyRows > 2 && out.body.split;
    return out;
}

[[nodiscard]] std::vector<PanelTab> tabsOf(const OptionsPageState& state) {
    std::vector<PanelTab> tabs;
    tabs.reserve(state.tabs.size());
    for (const std::string& name : state.tabs) {
        tabs.push_back(PanelTab{"", name});
    }
    return tabs;
}

[[nodiscard]] OptionListStyle listStyle() {
    OptionListStyle style;
    style.showKeys = false;
    style.maxColumns = 1;
    style.gutterCells = 2;
    style.minRows = 0;
    style.alignValues = true;
    return style;
}

[[nodiscard]] std::vector<PanelOption> optionsFor(const OptionsPageState& state) {
    std::vector<PanelOption> out;
    out.reserve(state.rows.size());
    const Rgb accent = tabAccent(state.tab);
    for (const OptionsPageRow& row : state.rows) {
        PanelOption option;
        option.label = row.label;
        option.value = row.listening ? std::string("...") : row.value;
        option.accent = accent;
        option.valueInk = row.binding ? InkRole::Key : InkRole::Number;
        option.selectable = true;
        out.push_back(std::move(option));
    }
    return out;
}

/// The list's rect, and the slice of rows that fits it.
struct ListSlice {
    PanelRect rect;
    OptionListPlan plan;
    int first = 0;
    int shown = 0;
    int below = 0;
};

[[nodiscard]] ListSlice sliceOf(const Composition& comp, const OptionsPageState& state) {
    ListSlice out;
    const int listRows = std::min(kMostRows, comp.bodyRows - 1);
    out.rect = PanelRect{comp.body.master.x, comp.body.master.y, comp.body.master.w,
                         comp.metric.heightOf(listRows)};
    out.plan = planOptionList(optionsFor(state), out.rect, comp.metric, listStyle());
    const int count = static_cast<int>(state.rows.size());
    const int perScreen = std::max(1, std::min(listRows, std::max(1, out.plan.rows)));
    const int cursor = std::clamp(state.cursor, 0, std::max(0, count - 1));
    out.first = (cursor / perScreen) * perScreen;
    out.shown = std::min(count - out.first, perScreen);
    out.below = std::max(0, count - (out.first + out.shown));
    return out;
}

/// THE 60 FPS RULE: everything the page draws that is a string or a list,
/// built once per revision and frame size and kept. The draw below reads only
/// this and the state's animation values.
struct KeptOptions {
    std::uint64_t revision = 0;
    int width = 0;
    int height = 0;
    Composition comp;
    ListSlice slice;
    std::vector<PanelOption> page;
    std::vector<PanelTab> tabs;
    std::string note;
    std::vector<PanelFact> facts;
    std::vector<PanelLine> help;
    std::vector<PanelOption> nav;
    std::string more;
    std::vector<PanelRect> panes;
    std::vector<PanelBar> bars{PanelBar{}};
};

void prepare(KeptOptions& kept, const OptionsPageState& state, int width, int height) {
    kept.revision = state.revision;
    kept.width = width;
    kept.height = height;
    kept.comp = compose(width, height);
    kept.page.clear();
    kept.facts.clear();
    kept.help.clear();
    kept.note.clear();
    kept.more.clear();
    if (!kept.comp.usable) {
        return;
    }
    const PanelMetric metric = kept.comp.metric;
    kept.tabs = tabsOf(state);
    const int count = static_cast<int>(state.rows.size());
    if (count > 0) {
        kept.slice = sliceOf(kept.comp, state);
        const std::vector<PanelOption> all = optionsFor(state);
        kept.page.assign(all.begin() + kept.slice.first,
                         all.begin() + kept.slice.first + kept.slice.shown);
        if (kept.slice.below > 0) {
            // ROUND 5 (the director): "BELOW" -- on the rule over the
            // foot, "14 MORE" read on down into the TABS key under it.
            kept.more = std::to_string(kept.slice.below) + " MORE BELOW";
        }
        const OptionsPageRow& row =
            state.rows[static_cast<std::size_t>(std::clamp(state.cursor, 0, count - 1))];
        if (row.binding) {
            kept.facts.push_back(PanelFact{
                "KEY", row.listening ? std::string("...") : (row.value.empty() ? "--" : row.value),
                InkRole::Key});
            kept.facts.push_back(PanelFact{"ALSO", row.alternate.empty() ? "--" : row.alternate,
                                           row.alternate.empty() ? InkRole::Dim : InkRole::Key});
        } else {
            kept.facts.push_back(PanelFact{"NOW", row.value, InkRole::Number});
            kept.facts.push_back(PanelFact{
                "DEFAULT", row.fallback.empty() ? "--" : row.fallback, InkRole::Dim});
        }
        if (!row.help.empty()) {
            kept.help.push_back(
                PanelLine{Bullet::None, "", row.help, InkRole::Prose, tabAccent(state.tab)});
        }
    }
    const PanelRect detail = kept.comp.body.detail;
    kept.panes = splitRows(detail, metric,
                           {
                               spanCells(1),   // the badge
                               spanCells(1),   // the note
                               spanCells(2),   // the facts
                               spanCells(1),   // the bar
                               spanCells(1),   // air
                               spanWeight(1),  // help, then the verb
                           });
    if (!state.note.empty()) {
        kept.note = clipColumns(state.note, metric.cellsIn(detail.w), metric.scale);
    }
    kept.nav = {
        PanelOption{state.navMoveKeys, "MOVE", "", panelInk().accent, InkRole::Dim, false},
        PanelOption{state.navTabKeys, "TABS", "", panelInk().accent, InkRole::Dim, false},
        PanelOption{state.navChangeKeys, "CHANGE", "", panelInk().accent, InkRole::Dim, false},
        PanelOption{state.navBackKey, "BACK", "", panelInk().accent, InkRole::Dim, false},
    };
}

/// Everything the page paints, into `target` (the frame, or the kept layer).
std::uint64_t gOptionsPagePaints = 0;

void paintPage(Framebuffer& target, const OptionsPageState& state, KeptOptions& kept) {
    ++gOptionsPagePaints;
    const Composition& comp = kept.comp;
    const float alpha = std::clamp(state.openAmount, 0.0F, 1.0F);
    const PanelMetric metric = comp.metric;
    const PanelInk& ink = panelInk();
    const Rgb accent = tabAccent(state.tab);

    FrameStyle style;
    style.junction = Motif::Diamond;
    style.alpha = alpha;
    style.stipple = false;
    style.groundAlpha = kPageGroundAlpha;
    PanelFrame frame(target, comp.bounds, metric, style);
    for (const int r : comp.ruleRows) {
        frame.addRule(r);
    }
    frame.addDivider(comp.body.dividerCell, comp.bodyRow, comp.bodyRows);
    frame.draw();

    // --- the tab row: the page's name, its four tabs, where it came from ---
    drawTabRow(target, frame.band(comp.tabRow, 1), metric, state.title, kept.tabs, state.tab,
               state.readout, accent, alpha);

    // --- the master list ---------------------------------------------------
    const int count = static_cast<int>(state.rows.size());
    if (count == 0) {
        return;
    }
    const ListSlice& slice = kept.slice;
    const int cursor = std::clamp(state.cursor, 0, count - 1);
    drawOptionListPlanned(target, slice.rect, metric, kept.page, cursor - slice.first, slice.plan,
                          alpha);
    // What the list didn't need, textured -- the keys page's own field.
    {
        const int listRows = metric.rowsIn(comp.body.master.h);
        const int spare = listRows - slice.shown;
        if (spare >= 3) {
            const PanelRect rest{slice.rect.x, slice.rect.y + metric.heightOf(slice.shown + 1),
                                 slice.rect.w, metric.heightOf(spare - 1)};
            drawStipple(target, rest, metric, ink.rule, kPaneStippleAlpha * alpha);
        }
    }
    if (!kept.more.empty() && comp.ruleRows.size() >= 2) {
        const PanelRect ruleBand{comp.body.master.x,
                                 comp.interior.y + metric.heightOf(comp.ruleRows[1]),
                                 comp.body.master.w, metric.cellH()};
        drawRuleLabelRight(target, ruleBand, metric, 1, kept.more, ink.dim, alpha);
    }

    // --- the detail pane ---------------------------------------------------
    const OptionsPageRow& row = state.rows[static_cast<std::size_t>(cursor)];
    const PanelRect detail = comp.body.detail;
    const std::vector<PanelRect>& panes = kept.panes;
    if (panes.size() < 6) {
        return;
    }
    const int badge = static_cast<int>(row.label.size()) + 2;
    drawInvertedFill(target, panes[0], metric, 0, 0, badge, accent, alpha);
    drawCellTextKnockout(target, panes[0], metric, 1, 0, row.label, ink.knockout, alpha);
    if (static_cast<std::size_t>(state.tab) < state.tabs.size()) {
        drawCellTextRight(target, panes[0], metric, 0, 0,
                          state.tabs[static_cast<std::size_t>(state.tab)], ink.dim, alpha);
    }
    if (!kept.note.empty()) {
        drawCellText(target, panes[1], metric, 0, 0, kept.note, kAlertInk, alpha);
    }
    drawFacts(target, panes[2], metric, kept.facts, -1, alpha);
    if (row.total > 0) {
        PanelBar& bar = kept.bars.front();
        bar.filled = std::clamp(row.filled, 0, row.total);
        bar.total = row.total;
        bar.accent = accent;
        // One length for every slider, so two settings compare at a glance.
        const int barCells = std::max(4, std::min(24, metric.cellsIn(panes[3].w) - 2));
        drawBars(target, panes[3], metric, kept.bars, barCells, alpha);
    }
    const int proseRows = std::max(0, metric.rowsIn(panes[5].h) - 2);
    const PanelRect prose{panes[5].x, panes[5].y, panes[5].w, metric.heightOf(proseRows)};
    int used = 0;
    if (!kept.help.empty()) {
        used = drawProse(target, prose, metric, kept.help, alpha);
    }
    const int spare = proseRows - used;
    if (spare >= 3) {
        const PanelRect rest{prose.x, prose.y + metric.heightOf(used + 1), prose.w,
                             metric.heightOf(spare - 1)};
        drawStipple(target, rest, metric, ink.rule, kPaneStippleAlpha * alpha);
    }
    if (!row.verb.empty()) {
        drawCommitVerb(target, detail, metric, row.verb, row.verbCost, ink.key, alpha);
        drawCommitPulse(target, detail, metric, row.verb, row.verbCost, accent, alpha,
                        state.commitPulse);
    }

    // --- the foot ------------------------------------------------------------
    // ROUND 5 (the director): EACH KEY BESIDE ITS WORD. Planned as four
    // columns, the keys sat at their columns' left and the words at a shared
    // value column ("TAB" a long way from "TABS"), and at TEXT SIZE LARGE the
    // fourth column -- ESC BACK -- was the one that didn't fit. Laid in a
    // line now, a key, its word, three cells, the next; the line holds all
    // four at every size and text size (test_layout_audit.cpp).
    {
        const int room = metric.cellsIn(comp.navBand.w);
        int need = 0;
        for (const PanelOption& o : kept.nav) {
            need += (need > 0 ? 3 : 0) + static_cast<int>(o.key.size()) + 1 + static_cast<int>(o.label.size());
        }
        const int gap = need <= room ? 3 : 2;
        int cell = 0;
        for (const PanelOption& o : kept.nav) {
            cell += drawCellText(target, comp.navBand, metric, cell, 0, o.key, ink.accent, alpha);
            cell += 1;
            cell += drawCellText(target, comp.navBand, metric, cell, 0, o.label, ink.dim, alpha);
            cell += gap;
        }
    }
}

}  // namespace

std::uint64_t optionsPagePaintCount() noexcept { return gOptionsPagePaints; }

void drawOptionsPage(Framebuffer& target, const OptionsPageState& state, bool owns) {
    // `owns`: the caller left the overlay UNCLEARED for this page to fill. A
    // held page fills every pixel by its copy; every other path clears first.
    if (!state.open || state.openAmount <= 0.0F) {
        if (owns) {
            target.clearTransparent();
        }
        return;
    }
    static KeptOptions kept;
    if (state.revision == 0 || kept.revision != state.revision || kept.width != target.width() ||
        kept.height != target.height()) {
        prepare(kept, state, target.width(), target.height());
    }
    if (!kept.comp.usable) {
        if (owns) {
            target.clearTransparent();
        }
        return;
    }
    // THE 60 FPS RULE. A page sliding in, pulsing, or carrying a one-frame
    // warning is painted straight onto the frame. A page that is just being
    // read is painted ONCE into a kept layer and laid over the frame after
    // that -- a copy, not a full-screen raster of frame, stipple and text.
    const bool still = state.revision != 0 && state.openAmount >= 1.0F && state.commitPulse <= 0.0F;
    if (!still) {
        if (owns) {
            target.clearTransparent();
        }
        paintPage(target, state, kept);
        return;
    }
    static Framebuffer layer(1, 1);
    static std::uint64_t layerRevision = 0;
    if (layer.width() != target.width() || layer.height() != target.height()) {
        layer = Framebuffer(target.width(), target.height());
        layerRevision = 0;
    }
    if (layerRevision != state.revision) {
        layer.clearTransparent();
        paintPage(layer, state, kept);
        layerRevision = state.revision;
    }
    // LAYOUT PASS (P15+): THE HELD PAGE THAT OWNS THE OVERLAY IS ONE COPY.
    // Clear-then-composite was two full passes over the frame and a branch a
    // pixel (2-3 ms at 1080p); the page laid down AS the overlay is one
    // pass, the same bytes the clear and the composite gave.
    if (owns) {
        copyLayer(target, layer);
    } else {
        compositeOver(target, layer);
    }
}

int optionsRowAtPixel(const OptionsPageState& state, int frameWidth, int frameHeight, int px,
                      int py) {
    const Composition comp = compose(frameWidth, frameHeight);
    if (!comp.usable || state.rows.empty()) {
        return -1;
    }
    const ListSlice slice = sliceOf(comp, state);
    const int at = optionListAt(slice.rect, comp.metric, slice.plan, slice.shown, px, py);
    return at < 0 ? -1 : slice.first + at;
}

int optionsTabAtPixel(const OptionsPageState& state, int frameWidth, int frameHeight, int px,
                      int py) {
    const Composition comp = compose(frameWidth, frameHeight);
    if (!comp.usable) {
        return -1;
    }
    // The tab row sits one cell in from the frame, where frame.band() puts it.
    const PanelRect band{comp.interior.x, comp.interior.y + comp.metric.heightOf(comp.tabRow),
                         comp.interior.w, comp.metric.cellH()};
    return tabRowTabAt(band, comp.metric, state.title, tabsOf(state), state.tab, state.readout,
                       px, py);
}

}  // namespace granadad::render
