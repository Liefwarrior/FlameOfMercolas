#pragma once

// THE CONTAINER PAGE (PHASE 15+, LANE T): a body or a box, split down the
// middle -- what's in THERE on the left, YOUR PACK on the right.
//
// Oblivion's container screen for FEEL, in this game's own words and its
// terminal register (panel.hpp):
//
//   HEADER      the container's name knocked out of a fill -- the dead man's
//               name, or the room's box -- and what it is ("THE DEAD", "A
//               LODGER'S BOX"), with the load you're carrying against what
//               your legs will take on the right.
//   WARNING     an OWNED container: the frame and the THEIRS pane go red and
//               a line says what taking from it is (the Gull's own word,
//               BURGLARY) before a hand goes in. Never on a corpse -- the dead
//               own nothing (tavern.hpp takeFromCorpse: never a crime).
//   FILTER ROW  ALL and the five ItemCategory words.
//   TWO PANES   THEIRS and YOUR PACK, stacks grouped: name, xN, drams, worth.
//   DETAIL      the item's words, or the last thing that happened.
//   FOOT        TAKE ALL as a button, the load bar, then the keys.
//   QUANTITY    a stack of more than one asks "TAKE HOW MANY?" in a box over
//               the page: left/right to choose, ENTER to take. The pack side
//               asks "PUT IN HOW MANY?" the same way (PHASE 15+ A3: a body
//               takes things back).
//
// Pure render view: holds no simulation state. Every word arrives worded.

#include <cstdint>
#include <string>
#include <vector>

#include "granadad/render/framebuffer.hpp"
#include "granadad/render/panel.hpp"

namespace granadad::render {

struct ContainerRow {
    std::string itemId;
    std::string name;
    std::int32_t count = 0;
    /// Drams for ONE.
    std::int32_t drams = 0;
    /// Worth in royals for ONE (0 for "nothing a fence would name").
    std::int32_t royals = 0;
    /// THEIRS -- carried stolen (the pack side), or the whole box (owned).
    bool stolen = false;
    /// Worn on you right now (the pack side): never moved by this page.
    bool worn = false;
    std::string desc;
};

inline constexpr int kContainerFilterCount = 6;

struct ContainerViewState {
    bool open = false;
    /// The name in the header fill: "OX GULLBANE", "THE BOX IN ROOM 3".
    std::string title;
    /// What it is, dim beside the name: "THE DEAD", "A LODGER'S STRONGBOX".
    std::string kind;
    /// Somebody else's. Red frame, red THEIRS pane, and `warning` on show.
    bool owned = false;
    /// The crime line for an owned container.
    std::string warning;

    /// 0 = THEIRS (left), 1 = YOUR PACK (right).
    int activeColumn = 0;
    int theirCursor = 0;
    int packCursor = 0;
    /// Already filtered by `filter`.
    std::vector<ContainerRow> theirRows;
    std::vector<ContainerRow> packRows;
    /// Coin loose in the container, shown as its own line at the top of
    /// THEIRS (0 for none).
    std::int32_t coin = 0;
    int filter = 0;
    std::vector<std::string> filterNames;

    std::int32_t loadDrams = 0;
    std::int32_t loadBudget = 0;
    /// When the pack side can't go in (a strongbox gives up everything at
    /// once and is shut after), the honest line the pane wears instead of a
    /// verb that does nothing. Empty on a body.
    std::string packNote;
    /// PHASE 15+ (A3): the pack side's verb is PUT IN (a body takes things
    /// back); false, it's LOOK.
    bool packCanPut = false;
    /// The box gives up everything at once (a strongbox): TAKE is TAKE ALL.
    bool allAtOnce = false;

    std::string statusLine;
    bool statusError = false;

    // --- the quantity prompt ------------------------------------------------
    bool quantityOpen = false;
    /// "TAKE HOW MANY?" or "PUT IN HOW MANY?".
    std::string quantityTitle = "TAKE HOW MANY?";
    std::string quantityItem;
    int quantity = 1;
    int quantityMax = 1;

    std::string confirmKey = "ENTER";
    std::string backKey = "ESC";
    std::string takeAllKey = "T";
    std::string toggleKey = "TAB";
    std::string filterKeys = "[ ]";
    std::string slideKeys = "LEFT RIGHT";

    float openAmount = 1.0F;
};

struct ContainerLayout {
    bool usable = false;
    PanelMetric metric;
    PanelRect frameBounds;
    PanelRect header;
    PanelRect warningRow;
    PanelRect filterRow;
    PanelRect leftPane;
    PanelRect rightPane;
    int listSlots = 0;
    PanelRect detail;
    PanelRect foot;
    /// The TAKE ALL button, in pixels.
    PanelRect takeAll;
    int filterCell[kContainerFilterCount] = {};
    int filterCells[kContainerFilterCount] = {};
    PanelRect quantityBox;
    PanelRect quantityLess;
    PanelRect quantityMore;
    PanelRect quantityYes;
    PanelRect quantityNo;
};
[[nodiscard]] ContainerLayout containerLayout(const ContainerViewState& state, int width,
                                              int height);

enum class ContainerHitKind : std::uint8_t {
    None = 0,
    Row = 1,
    Filter = 2,
    TakeAll = 3,
    QuantityLess = 4,
    QuantityMore = 5,
    QuantityYes = 6,
    QuantityNo = 7,
};
struct ContainerHit {
    ContainerHitKind kind = ContainerHitKind::None;
    /// Row: 0 theirs, 1 pack. Filter: the tab.
    int column = 0;
    /// Row: index into that column's rows.
    int value = -1;
};
[[nodiscard]] ContainerHit containerHitAt(const ContainerViewState& state, int width, int height,
                                          int px, int py);

void drawContainer(Framebuffer& target, const ContainerViewState& state);

}  // namespace granadad::render
