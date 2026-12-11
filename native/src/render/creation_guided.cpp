// PHASE 15+ LANE C -- MAKE YOUR OWN, the guided steps.
//
// NAME -> HOMELAND -> OMEN -> CALLING -> REVIEW, with a step bar over them that
// goes anywhere at any time. Every screen here is the same CreationPage the
// door, the roster, the quiz and the past already are: a master list, a detail
// pane, a commit verb that says what ENTER does now, a foot that names the
// device in your hand. Nothing new to learn between steps, which is the point.
//
// No step is a gate. The bar walks freely, REVIEW names what is missing, and
// BEGIN with a hole in it takes you to the hole -- the "never a dead button"
// rule BEGIN on the quick starts' sheet already keeps.
//
// The words on these screens come off the raws (homelands/*.json, omens.json,
// specialisations.json); the canon each one leans on is cited in the raws
// themselves and in LANE-NOTES.md, never on screen.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "creation_internal.hpp"
#include "granadad/render/creation.hpp"
#include "granadad/render/creation_page.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/panel.hpp"
#include "granadad/sim/barks.hpp"
#include "granadad/sim/chargen_origin.hpp"

namespace granadad::render::creation_detail {

const ActorSheet& creationActors(const std::filesystem::path& contentDir) {
    static std::map<std::string, std::unique_ptr<ActorSheet>> sheets;
    std::unique_ptr<ActorSheet>& slot = sheets[contentDir.string()];
    if (!slot) {
        slot = std::make_unique<ActorSheet>(ActorSheet::load(contentDir));
    }
    return *slot;
}

std::string upperAscii(std::string_view text) {
    std::string out = sim::foldToAscii(text);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

std::string leadSentences(std::string_view text, std::size_t maxChars) {
    std::size_t end = 0;
    std::size_t at = 0;
    while (at < text.size()) {
        const std::size_t stop = text.find_first_of(".?!", at);
        const std::size_t next = stop == std::string_view::npos ? text.size() : stop + 1;
        if (end > 0 && next > maxChars) {
            break;
        }
        end = next;
        at = next;
        if (end >= maxChars) {
            break;
        }
    }
    std::string out(text.substr(0, end));
    while (!out.empty() && out.front() == ' ') {
        out.erase(out.begin());
    }
    return out;
}

}  // namespace granadad::render::creation_detail

namespace granadad::render {

using namespace creation_detail;

namespace {

/// The step bar. Keyless tabs: the keys are in the foot (Q E / LB RB - STEP),
/// one line for all five, rather than five hotkeys the row cannot hold at 720p.
[[nodiscard]] std::vector<PanelTab> guidedTabs() {
    return {PanelTab{"", "NAME"}, PanelTab{"", "HOMELAND"}, PanelTab{"", "OMEN"},
            PanelTab{"", "CALLING"}, PanelTab{"", "REVIEW"}};
}

[[nodiscard]] std::string_view stepKeys(InputDevice dev) noexcept {
    return dev == InputDevice::Pad ? std::string_view("LB RB") : std::string_view("Q E");
}

/// The foot every guided step wears: back, move, the step's own verb, and the
/// bar.
[[nodiscard]] std::vector<PanelOption> guidedFeet(InputDevice dev, std::string_view backVerb,
                                                  std::string_view confirmVerb) {
    std::vector<PanelOption> nav = navFeet(dev, backVerb, confirmVerb, "");
    nav.push_back(navOf(stepKeys(dev), "STEP"));
    return nav;
}

/// Paper, for rows that are not a pick (NEXT, BEGIN, the past).
constexpr Rgb kPaper{0.86F, 0.74F, 0.52F};
/// What a missing pick reads in on REVIEW: the warning ochre, not an error red
/// -- nothing is wrong yet, it just isn't done.
constexpr Rgb kMissing{0.92F, 0.56F, 0.30F};
/// The omen rows' own tone: night, not a trade.
constexpr Rgb kOmenInk{0.74F, 0.66F, 0.92F};
/// The homeland rows' own tone: earth.
constexpr Rgb kHomeInk{0.82F, 0.70F, 0.48F};

constexpr int kCustomRegisterRows = static_cast<int>(sim::kChargenAxisCount);
constexpr int kCustomAttributeRows = static_cast<int>(sim::kAttributeCount);

/// REVIEW's six rows, in order. The first four are the bar's own stages.
enum class ReviewRow : int { Name = 0, Homeland, Omen, Calling, Past, Begin, Count };
constexpr int kReviewRows = static_cast<int>(ReviewRow::Count);

[[nodiscard]] std::string upper(std::string_view text) {
    std::string out(text);
    for (char& c : out) {
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
    }
    return out;
}

/// "VIG +2, MGT +1".
[[nodiscard]] std::string leanLine(const sim::Homeland& land) {
    std::string out;
    for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
        const std::int32_t lean = land.attributeLean[i];
        if (lean == 0) {
            continue;
        }
        if (!out.empty()) {
            out += ", ";
        }
        out += upper(sim::attributeAbbrev(static_cast<sim::AttributeId>(i)));
        out += " " + signed32(lean);
    }
    return out.empty() ? std::string("NONE") : out;
}

}  // namespace

// ---------------------------------------------------------------------------
// where the route is
// ---------------------------------------------------------------------------

bool CreationFlow::guided() const noexcept { return chosenOrigin().id == "guided"; }

std::optional<GuidedStage> CreationFlow::guidedStage() const noexcept {
    if (!guided()) {
        return std::nullopt;
    }
    switch (step_) {
        case CreationStep::Name:
            return GuidedStage::Name;
        case CreationStep::Homeland:
            return GuidedStage::Homeland;
        case CreationStep::Omen:
            return GuidedStage::Omen;
        case CreationStep::Calling:
        case CreationStep::Quiz:
        case CreationStep::Custom:
            return GuidedStage::Calling;
        case CreationStep::Background:
        case CreationStep::Review:
            return GuidedStage::Review;
        case CreationStep::Origin:
        case CreationStep::Customize:
            return std::nullopt;
    }
    return std::nullopt;
}

CreationStep CreationFlow::stepOfStage(GuidedStage stage) const noexcept {
    switch (stage) {
        case GuidedStage::Name:
            return CreationStep::Name;
        case GuidedStage::Homeland:
            return CreationStep::Homeland;
        case GuidedStage::Omen:
            return CreationStep::Omen;
        case GuidedStage::Calling:
            // Back to whichever calling screen you left: the roster, the quiz
            // mid-way, or the builder.
            return callingStep_;
        case GuidedStage::Review:
            return CreationStep::Review;
    }
    return CreationStep::Name;
}

int CreationFlow::extraCallingRows() const noexcept {
    // ANSWER FOR YOURSELF only when the quiz loaded; MAKE YOUR OWN always (it
    // needs nothing but the skills).
    return guided() ? (quiz_.loaded() ? 2 : 1) : 0;
}

void CreationFlow::enterStep(CreationStep step) noexcept {
    step_ = step;
    editingName_ = false;
    osk_ = false;
    switch (step) {
        case CreationStep::Homeland: {
            guidedCursor_ = 0;
            const std::vector<sim::Homeland>& lands = homelands_.homelands();
            for (std::size_t i = 0; i < lands.size(); ++i) {
                if (lands[i].id == homelandId_) {
                    guidedCursor_ = static_cast<int>(i);
                }
            }
            break;
        }
        case CreationStep::Omen: {
            guidedCursor_ = 0;
            const std::vector<sim::OmenText>& omens = omens_.omens();
            for (std::size_t i = 0; i < omens.size(); ++i) {
                if (omens[i].omen == omen_) {
                    guidedCursor_ = static_cast<int>(i);
                }
            }
            break;
        }
        case CreationStep::Calling: {
            callingStep_ = step;
            choiceCursor_ = 0;
            const std::vector<sim::CallingTemplate>& roster = callings_.callings();
            for (std::size_t i = 0; i < roster.size(); ++i) {
                if (roster[i].id == chosenCallingId_) {
                    choiceCursor_ = static_cast<int>(i);
                }
            }
            if (customTaken_) {
                choiceCursor_ = static_cast<int>(roster.size()) + extraCallingRows() - 1;
            }
            break;
        }
        case CreationStep::Quiz:
        case CreationStep::Custom:
            callingStep_ = step;
            break;
        case CreationStep::Review: {
            // Land on what still needs doing, or on BEGIN.
            const std::optional<GuidedStage> missing = firstMissingStage();
            guidedCursor_ = missing.has_value() ? static_cast<int>(*missing)
                                                : static_cast<int>(ReviewRow::Begin);
            break;
        }
        case CreationStep::Name:
        case CreationStep::Origin:
        case CreationStep::Background:
        case CreationStep::Customize:
            break;
    }
}

void CreationFlow::stepBar(int delta) noexcept {
    const std::optional<GuidedStage> stage = guidedStage();
    if (!stage.has_value() || delta == 0) {
        return;
    }
    const int next = std::clamp(static_cast<int>(*stage) + (delta > 0 ? 1 : -1), 0,
                                kGuidedStageCount - 1);
    if (next == static_cast<int>(*stage)) {
        return;
    }
    jumpToStage(static_cast<GuidedStage>(next));
}

void CreationFlow::jumpToStage(GuidedStage stage) noexcept {
    if (!guided()) {
        return;
    }
    const CreationStep target = stepOfStage(stage);
    if (target == CreationStep::Name) {
        guidedCursor_ = 0;
    }
    enterStep(target);
}

void CreationFlow::backGuided() noexcept {
    if (editingName_) {
        editingName_ = false;
        osk_ = false;
        return;
    }
    switch (step_) {
        case CreationStep::Name:
            osk_ = false;
            step_ = CreationStep::Origin;
            return;
        case CreationStep::Custom:
            // The builder is a page of the roster: back is the roster, on the
            // row that opened it.
            enterStep(CreationStep::Calling);
            choiceCursor_ = static_cast<int>(callings_.callings().size()) + extraCallingRows() - 1;
            return;
        case CreationStep::Calling:
            enterStep(CreationStep::Omen);
            return;
        default:
            stepBar(-1);
            return;
    }
}

std::optional<GuidedStage> CreationFlow::firstMissingStage() const noexcept {
    if (name_.empty()) {
        return GuidedStage::Name;
    }
    if (homelandId_.empty() && !homelands_.homelands().empty()) {
        return GuidedStage::Homeland;
    }
    if (omen_ == sim::Omen::None && !omens_.omens().empty()) {
        return GuidedStage::Omen;
    }
    if (!customTaken_ && chosenCallingId_.empty()) {
        return GuidedStage::Calling;
    }
    return std::nullopt;
}

// ---------------------------------------------------------------------------
// the cursor and ENTER
// ---------------------------------------------------------------------------

namespace {

/// The builder's skill rows, grouped by register in the raws' own order so the
/// list reads HAND, MUDLARK, DISCIPLE top to bottom. Without the registers raw
/// the skills come in skills.json's order, the flame left out either way.
[[nodiscard]] std::vector<std::string> customSkillOrder(const sim::SkillTrack& skills,
                                                        const sim::SpecialisationRegistry& regs) {
    std::vector<std::string> out;
    if (regs.loaded()) {
        for (std::size_t i = 0; i < sim::kChargenAxisCount; ++i) {
            for (const std::string& id : regs.skillsOf(static_cast<sim::ChargenAxis>(i))) {
                out.push_back(id);
            }
        }
        return out;
    }
    for (const sim::SkillTrack::Entry& entry : skills.entries()) {
        if (entry.aptitudeTier != sim::AptitudeTier::Flame) {
            out.push_back(entry.id);
        }
    }
    return out;
}

}  // namespace

int CreationFlow::guidedRowCount() const noexcept {
    switch (step_) {
        case CreationStep::Name:
            return 3;
        case CreationStep::Homeland:
            return std::max(1, static_cast<int>(homelands_.homelands().size()));
        case CreationStep::Omen:
            return std::max(1, static_cast<int>(omens_.omens().size()));
        case CreationStep::Custom: {
            int skills = 0;
            for (const sim::SkillTrack::Entry& entry : skills_.entries()) {
                if (entry.aptitudeTier != sim::AptitudeTier::Flame) {
                    ++skills;
                }
            }
            return kCustomRegisterRows + kCustomAttributeRows + skills + 1;
        }
        case CreationStep::Review:
            return kReviewRows;
        default:
            return 0;
    }
}

void CreationFlow::moveGuidedCursor(int delta) noexcept {
    if (editingName_) {
        return;
    }
    const int count = guidedRowCount();
    if (count <= 0) {
        return;
    }
    guidedCursor_ = ((guidedCursor_ + delta) % count + count) % count;
}

void CreationFlow::setGuidedCursor(int row) noexcept {
    if (editingName_) {
        return;
    }
    const int count = guidedRowCount();
    if (count <= 0) {
        return;
    }
    guidedCursor_ = std::clamp(row, 0, count - 1);
}

void CreationFlow::adjustGuided(int delta) noexcept {
    if (editingName_ || delta == 0 || step_ != CreationStep::Name || guidedCursor_ != 1) {
        return;
    }
    const int count = static_cast<int>(sim::appearanceOptions().size());
    const int step = delta > 0 ? 1 : -1;
    appearanceIndex_ = ((appearanceIndex_ + step) % count + count) % count;
}

void CreationFlow::commitNameEntry() noexcept {
    if (step_ == CreationStep::Customize) {
        chooseCustomizeRow();
        return;
    }
    editingName_ = false;
    osk_ = false;
}

void CreationFlow::chooseGuided() noexcept {
    switch (step_) {
        case CreationStep::Name:
            if (guidedCursor_ == 0) {
                editingName_ = !editingName_;
                if (!editingName_) {
                    osk_ = false;
                }
            } else if (guidedCursor_ == 1) {
                adjustGuided(1);
            } else {
                jumpToStage(GuidedStage::Homeland);
            }
            return;
        case CreationStep::Homeland: {
            const std::vector<sim::Homeland>& lands = homelands_.homelands();
            if (guidedCursor_ >= 0 && guidedCursor_ < static_cast<int>(lands.size())) {
                homelandId_ = lands[static_cast<std::size_t>(guidedCursor_)].id;
                commitPulse_.trigger();
            }
            jumpToStage(GuidedStage::Omen);
            return;
        }
        case CreationStep::Omen: {
            const std::vector<sim::OmenText>& omens = omens_.omens();
            if (guidedCursor_ >= 0 && guidedCursor_ < static_cast<int>(omens.size())) {
                omen_ = omens[static_cast<std::size_t>(guidedCursor_)].omen;
                commitPulse_.trigger();
            }
            jumpToStage(GuidedStage::Calling);
            return;
        }
        case CreationStep::Custom: {
            const std::vector<std::string> order = customSkillOrder(skills_, registers_);
            const int skillFirst = kCustomRegisterRows + kCustomAttributeRows;
            const int takeRow = skillFirst + static_cast<int>(order.size());
            if (guidedCursor_ < kCustomRegisterRows) {
                custom_.setSpecialisation(static_cast<sim::ChargenAxis>(guidedCursor_));
                return;
            }
            if (guidedCursor_ < skillFirst) {
                (void)custom_.toggleFavoured(
                    static_cast<sim::AttributeId>(guidedCursor_ - kCustomRegisterRows));
                return;
            }
            if (guidedCursor_ < takeRow) {
                (void)custom_.toggleMajor(order[static_cast<std::size_t>(guidedCursor_ - skillFirst)],
                                          skills_);
                return;
            }
            // TAKE IT. With something missing, the press goes where the fix is.
            switch (custom_.problem()) {
                case sim::CustomProblem::NoSpecialisation:
                    guidedCursor_ = 0;
                    return;
                case sim::CustomProblem::FavouredShort:
                    for (int i = 0; i < kCustomAttributeRows; ++i) {
                        if (!custom_.isFavoured(static_cast<sim::AttributeId>(i))) {
                            guidedCursor_ = kCustomRegisterRows + i;
                            return;
                        }
                    }
                    return;
                case sim::CustomProblem::MajorsShort:
                    for (std::size_t i = 0; i < order.size(); ++i) {
                        if (!custom_.isMajor(order[i])) {
                            guidedCursor_ = skillFirst + static_cast<int>(i);
                            return;
                        }
                    }
                    return;
                case sim::CustomProblem::None:
                    break;
            }
            customTaken_ = true;
            chosenCallingId_.clear();
            chargen_ = sim::Chargen{};
            commitPulse_.trigger();
            enterStep(CreationStep::Review);
            return;
        }
        case CreationStep::Review: {
            const auto row = static_cast<ReviewRow>(guidedCursor_);
            switch (row) {
                case ReviewRow::Name:
                case ReviewRow::Homeland:
                case ReviewRow::Omen:
                case ReviewRow::Calling:
                    jumpToStage(static_cast<GuidedStage>(guidedCursor_));
                    return;
                case ReviewRow::Past:
                    if (!biography_.loaded()) {
                        return;
                    }
                    // Told already: telling it again starts it over.
                    if (bioDone_) {
                        bioAnswers_.clear();
                        bioDone_ = false;
                        effects_ = sim::ChargenEffects{};
                    }
                    choiceCursor_ = 0;
                    step_ = CreationStep::Background;
                    return;
                case ReviewRow::Begin: {
                    if (const std::optional<GuidedStage> missing = firstMissingStage()) {
                        jumpToStage(*missing);
                        if (*missing == GuidedStage::Name) {
                            editingName_ = true;
                        }
                        return;
                    }
                    (void)confirm();
                    return;
                }
                case ReviewRow::Count:
                    return;
            }
            return;
        }
        default:
            return;
    }
}

// ---------------------------------------------------------------------------
// the pages
// ---------------------------------------------------------------------------

CreationPage CreationFlow::page() const {
    if (guided()) {
        switch (step_) {
            case CreationStep::Name:
            case CreationStep::Homeland:
            case CreationStep::Omen:
            case CreationStep::Custom:
            case CreationStep::Review:
                return pageGuided();
            default:
                break;
        }
    }
    CreationPage out = pageClassic();
    if (guided()) {
        dressGuided(out);
    }
    return out;
}

CreationPage CreationFlow::pageGuided() const {
    CreationPage out;
    switch (step_) {
        case CreationStep::Name:
            out = (osk_ && editingName_) ? pageForOsk() : pageForName();
            break;
        case CreationStep::Homeland:
            out = pageForHomeland();
            break;
        case CreationStep::Omen:
            out = pageForOmen();
            break;
        case CreationStep::Custom:
            out = pageForCustom();
            break;
        default:
            out = pageForReview();
            break;
    }
    // You, in the look you picked, standing in every step's empty tail.
    if (out.figure == nullptr && step_ != CreationStep::Name) {
        out.figure = &actors_->forType(
            sim::appearanceOptions()[static_cast<std::size_t>(appearanceIndex_)].type, 0);
    }
    putPortrait(out);
    out.title = "CREATION";
    out.tabs = guidedTabs();
    out.tabsClickable = !(osk_ && editingName_);
    if (const std::optional<GuidedStage> stage = guidedStage()) {
        out.currentTab = static_cast<int>(*stage);
    }
    out.tutor = tutorValue();
    out.commitPulse = commitPulse_.value();
    out.alpha = pageAnim_.value();
    return out;
}

void CreationFlow::putPortrait(CreationPage& out) const {
    // CLIMAX (P12): the NAME step too -- LOOK is its second row, and the
    // bust is what LOOK changes.
    const sim::WardType mine = sim::appearanceOptions()[static_cast<std::size_t>(appearanceIndex_)].type;
    // Someone else's door (HESK's, a companion's) shows them, not you.
    if (!out.hasPortrait && out.figure != nullptr && out.figure != &actors_->forType(mine, 0)) {
        return;
    }
    CreationPortrait p;
    p.look = out.hasPortrait ? out.portrait.look : static_cast<std::uint8_t>(mine);
    p.homeland = portraitHomelandOf(homelandId_);
    p.omen = static_cast<std::uint8_t>(omen_);
    p.calling = portraitCallingOf(chosenCallingId_);
    // The one under the cursor, live, on its own page.
    if (step_ == CreationStep::Homeland) {
        const std::vector<sim::Homeland>& lands = homelands_.homelands();
        if (guidedCursor_ >= 0 && static_cast<std::size_t>(guidedCursor_) < lands.size()) {
            p.homeland = portraitHomelandOf(lands[static_cast<std::size_t>(guidedCursor_)].id);
        }
    } else if (step_ == CreationStep::Omen) {
        const std::vector<sim::OmenText>& omens = omens_.omens();
        if (guidedCursor_ >= 0 && static_cast<std::size_t>(guidedCursor_) < omens.size()) {
            p.omen = static_cast<std::uint8_t>(omens[static_cast<std::size_t>(guidedCursor_)].omen);
        }
    } else if (step_ == CreationStep::Calling) {
        const std::vector<sim::CallingTemplate>& roster = callings_.callings();
        if (choiceCursor_ >= 0 && static_cast<std::size_t>(choiceCursor_) < roster.size()) {
            p.calling = portraitCallingOf(roster[static_cast<std::size_t>(choiceCursor_)].id);
        }
    }
    out.hasPortrait = true;
    out.portrait = p;
}

void CreationFlow::dressGuided(CreationPage& out) const {
    out.tabs = guidedTabs();
    out.tabsClickable = true;
    if (const std::optional<GuidedStage> stage = guidedStage()) {
        out.currentTab = static_cast<int>(*stage);
    }
    out.nav.push_back(navOf(stepKeys(promptDevice_), "STEP"));
    putPortrait(out);
    if (step_ != CreationStep::Calling) {
        return;
    }
    // THE ROSTER'S TWO MORE ROWS: be told, or build your own.
    const int trades = static_cast<int>(callings_.callings().size());
    std::vector<std::pair<std::string, std::string>> extras;
    if (quiz_.loaded()) {
        extras.emplace_back("ANSWER FOR YOURSELF", "BE TOLD");
    }
    extras.emplace_back("MAKE YOUR OWN", customTaken_ ? "TAKEN" : "BUILD IT");
    for (std::size_t i = 0; i < extras.size(); ++i) {
        CreationPageRow row;
        row.key = std::to_string(trades + static_cast<int>(i) + 1);
        row.label = extras[i].first;
        row.value = extras[i].second;
        row.accent = kPaper;
        row.labelTakesAccent = true;
        out.rows.push_back(std::move(row));
    }
    const auto lineOf = [](std::string body, InkRole ink) {
        PanelLine line;
        line.body = std::move(body);
        line.bodyInk = ink;
        return line;
    };
    // The two panes they open on, measured with the rest so the frame holds.
    {
        CreationDetailMeasure quizSample;
        quizSample.hasBadge = true;
        quizSample.lines = {lineOf("TEN QUESTIONS. THE WARD TELLS YOU WHAT YOU ARE.", InkRole::Prose),
                            lineOf("YOU CAN SAY NO TO WHAT IT TELLS YOU.", InkRole::Dim)};
        quizSample.hasCommitVerb = true;
        out.detailHoldSamples.push_back(std::move(quizSample));
    }
    const int extraIndex = choiceCursor_ - trades;
    if (extraIndex < 0 || extraIndex >= static_cast<int>(extras.size())) {
        return;
    }
    out.accent = kPaper;
    out.bars.clear();
    out.facts.clear();
    out.lines.clear();
    out.commitCost.clear();
    out.detailBadge = extras[static_cast<std::size_t>(extraIndex)].first;
    out.detailStatus.clear();
    const bool isQuiz = quiz_.loaded() && extraIndex == 0;
    if (isQuiz) {
        out.lines = {lineOf("TEN QUESTIONS. THE WARD TELLS YOU WHAT YOU ARE.", InkRole::Prose),
                     lineOf("YOU CAN SAY NO TO WHAT IT TELLS YOU.", InkRole::Dim)};
        out.commitVerb = confirmVerbOf(promptDevice_, "ASK ME");
    } else {
        out.detailStatus = customTaken_ ? "TAKEN" : "";
        out.lines = {lineOf("PICK A REGISTER, FAVOUR TWO ATTRIBUTES, NAME SEVEN MAJORS.",
                            InkRole::Prose),
                     lineOf("MAJORS IN YOUR REGISTER START HIGHER.", InkRole::Dim)};
        out.commitVerb = confirmVerbOf(promptDevice_, customTaken_ ? "CHANGE IT" : "BUILD IT");
    }
}

CreationPage CreationFlow::pageForName() const {
    CreationPage out;
    out.accent = kPaper;
    out.readout = name_.empty() ? "NAMELESS" : name_;
    out.shape = CreationListShape::Columns;
    out.maxColumns = 1;
    out.masterShare = 34;
    out.bodyHoldRows = 9;
    out.instruction = editingName_ ? "TYPE A NAME." : "WHAT DO THEY CALL YOU?";

    const sim::AppearanceOption& look =
        sim::appearanceOptions()[static_cast<std::size_t>(appearanceIndex_)];
    {
        CreationPageRow row;
        row.key = "1";
        row.label = "NAME";
        row.value = name_.empty() ? std::string("--") : name_;
        row.measureValueCells = static_cast<int>(kMaxNameLength);
        row.accent = kPaper;
        out.rows.push_back(std::move(row));
    }
    int widestLook = 0;
    for (const sim::AppearanceOption& option : sim::appearanceOptions()) {
        widestLook = std::max(widestLook, static_cast<int>(option.label.size()));
    }
    {
        CreationPageRow row;
        row.key = "2";
        row.label = "LOOK";
        row.value = std::string(look.label);
        row.measureValueCells = widestLook;
        row.accent = kPaper;
        out.rows.push_back(std::move(row));
    }
    {
        CreationPageRow row;
        row.key = "3";
        row.label = "ON TO HOMELAND";
        row.accent = kHomeInk;
        row.labelTakesAccent = true;
        out.rows.push_back(std::move(row));
    }
    out.cursor = guidedCursor_;
    {
        CreationDetailMeasure sample;
        sample.hasBadge = true;
        sample.factCount = 2;
        PanelLine line;
        line.body = "THE WARD WILL SAY IT. KEEP IT SHORT ENOUGH TO SHOUT.";
        sample.lines.push_back(std::move(line));
        sample.hasCommitVerb = true;
        out.detailHoldSamples.push_back(std::move(sample));
    }
    out.figure = &actors_->forType(look.type, 0);
    out.hasPortrait = true;  // CLIMAX (P12): the LOOK under the cursor is the face
    out.portrait.look = static_cast<std::uint8_t>(look.type);
    out.nav = {navOf(promptBackKey(promptDevice_), editingName_ ? "STOP TYPING" : "BACK"),
               navOf(promptMoveKeys(promptDevice_), "MOVE"),
               navOf(std::string(kGlyphLeft) + std::string(kGlyphRight), "LOOK"),
               navOf(promptConfirmKey(promptDevice_), "OPEN"),
               navOf(stepKeys(promptDevice_), "STEP")};

    switch (guidedCursor_) {
        case 0: {
            out.detailBadge = "NAME";
            out.detailStatus = editingName_ ? "TYPING" : "";
            out.facts = {PanelFact{"TYPED", name_.empty() ? "--" : name_,
                                   name_.empty() ? InkRole::Dim : InkRole::Accent},
                         PanelFact{"LETTERS LEFT",
                                   std::to_string(kMaxNameLength - name_.size()),
                                   InkRole::Number}};
            PanelLine line;
            line.body = "THE WARD WILL SAY IT. KEEP IT SHORT ENOUGH TO SHOUT.";
            line.bodyInk = InkRole::Dim;
            out.lines.push_back(std::move(line));
            out.commitVerb =
                confirmVerbOf(promptDevice_, editingName_ ? "THAT IS MY NAME" : "TYPE A NAME");
            break;
        }
        case 1: {
            out.detailBadge = "LOOK";
            out.facts = {PanelFact{"SHOWING", std::string(look.label), InkRole::Accent},
                         PanelFact{"CHOICE",
                                   std::to_string(appearanceIndex_ + 1) + " OF " +
                                       std::to_string(sim::appearanceOptions().size()),
                                   InkRole::Number}};
            out.commitVerb = std::string(kGlyphLeft) + std::string(kGlyphRight) + " - CHANGE";
            break;
        }
        default: {
            out.detailBadge = "HOMELAND";
            out.accent = kHomeInk;
            PanelLine line;
            line.body = "WHERE YOU'RE FROM. GRANADAD HAS ALL OF THEM.";
            out.lines.push_back(std::move(line));
            out.commitVerb = confirmVerbOf(promptDevice_, "ON");
            break;
        }
    }
    return out;
}

CreationPage CreationFlow::pageForHomeland() const {
    CreationPage out;
    out.accent = kHomeInk;
    out.readout = name_.empty() ? "NAMELESS" : name_;
    out.shape = CreationListShape::Columns;
    out.maxColumns = 1;
    out.masterShare = 36;
    out.bodyHoldRows = 12;
    out.instruction = "WHERE ARE YOU FROM?";
    out.nav = guidedFeet(promptDevice_, "BACK", "TAKE");

    const std::vector<sim::Homeland>& lands = homelands_.homelands();
    const auto detailLines = [this](const sim::Homeland& land) {
        std::vector<PanelLine> lines;
        PanelLine flavour;
        flavour.body = land.oneLine;
        lines.push_back(std::move(flavour));
        PanelLine leans;
        leans.bullet = Bullet::Dot;
        leans.name = "LEANS";
        leans.nameInk = kHomeInk;
        leans.body = leanLine(land);
        leans.bodyInk = InkRole::Number;
        lines.push_back(std::move(leans));
        PanelLine knows;
        knows.bullet = Bullet::Dot;
        knows.name = "KNOWS";
        knows.nameInk = kHomeInk;
        knows.bodyInk = InkRole::Number;
        for (const auto& [skill, amount] : land.skillLean) {
            const sim::SkillTrack::Entry* entry = skills_.find(skill);
            if (!knows.body.empty()) {
                knows.body += ", ";
            }
            knows.body += (entry != nullptr ? entry->displayName : skill) + " " + signed32(amount);
        }
        lines.push_back(std::move(knows));
        PanelLine trait;
        trait.bullet = Bullet::Ring;
        trait.name = land.trait.name;
        trait.nameInk = kHomeInk;
        trait.body = land.trait.text;
        lines.push_back(std::move(trait));
        return lines;
    };

    if (lands.empty()) {
        CreationPageRow row;
        row.label = "NOWHERE IN PARTICULAR";
        row.accent = kPaper;
        out.rows.push_back(std::move(row));
        out.cursor = 0;
        out.detailBadge = "NO HOMELANDS";
        PanelLine line;
        line.body = "THIS BUILD COULD NOT READ ITS HOMELANDS. YOU CAN GO ON WITHOUT ONE.";
        out.lines.push_back(std::move(line));
        out.commitVerb = confirmVerbOf(promptDevice_, "ON");
        return out;
    }
    int widestLand = static_cast<int>(std::string_view("TAKEN").size());
    for (const sim::Homeland& land : lands) {
        widestLand = std::max(widestLand, static_cast<int>(land.land.size()));
    }
    for (std::size_t i = 0; i < lands.size(); ++i) {
        CreationPageRow row;
        row.key = std::to_string(i + 1);
        row.label = lands[i].people;
        row.value = lands[i].id == homelandId_ ? std::string("TAKEN") : lands[i].land;
        row.measureValueCells = widestLand;
        row.accent = kHomeInk;
        row.labelTakesAccent = true;
        out.rows.push_back(std::move(row));

        CreationDetailMeasure sample;
        sample.hasBadge = true;
        sample.lines = detailLines(lands[i]);
        sample.hasCommitVerb = true;
        out.detailHoldSamples.push_back(std::move(sample));
    }
    out.cursor = std::clamp(guidedCursor_, 0, static_cast<int>(lands.size()) - 1);
    const sim::Homeland& hovered = lands[static_cast<std::size_t>(out.cursor)];
    const bool taken = hovered.id == homelandId_;
    out.detailBadge = hovered.land;
    out.detailStatus = taken ? "TAKEN" : "";
    out.lines = detailLines(hovered);
    out.commitVerb = confirmVerbOf(promptDevice_, taken ? "KEEP IT" : "FROM HERE");
    return out;
}

CreationPage CreationFlow::pageForOmen() const {
    CreationPage out;
    out.accent = kOmenInk;
    out.readout = name_.empty() ? "NAMELESS" : name_;
    out.shape = CreationListShape::Columns;
    out.maxColumns = 1;
    out.masterShare = 40;
    out.bodyHoldRows = 11;
    out.instruction = "WHAT WERE YOU BORN UNDER?";
    out.nav = guidedFeet(promptDevice_, "BACK", "TAKE");

    const std::vector<sim::OmenText>& omens = omens_.omens();
    const auto detailLines = [](const sim::OmenText& text) {
        std::vector<PanelLine> lines;
        PanelLine flavour;
        flavour.body = text.oneLine;
        lines.push_back(std::move(flavour));
        PanelLine gift;
        gift.bullet = Bullet::Ring;
        gift.name = text.gift;
        gift.nameInk = kOmenInk;
        gift.body = text.giftText;
        lines.push_back(std::move(gift));
        PanelLine rule;
        rule.body = "ONCE A DAY. IT FIRES ON ITS OWN.";
        rule.bodyInk = InkRole::Dim;
        lines.push_back(std::move(rule));
        return lines;
    };
    if (omens.empty()) {
        CreationPageRow row;
        row.label = "NOTHING IN THE SKY";
        row.accent = kPaper;
        out.rows.push_back(std::move(row));
        out.cursor = 0;
        out.detailBadge = "NO OMENS";
        PanelLine line;
        line.body = "THIS BUILD COULD NOT READ ITS OMENS. YOU CAN GO ON WITHOUT ONE.";
        out.lines.push_back(std::move(line));
        out.commitVerb = confirmVerbOf(promptDevice_, "ON");
        return out;
    }
    int widestGift = static_cast<int>(std::string_view("TAKEN").size());
    for (const sim::OmenText& text : omens) {
        widestGift = std::max(widestGift, static_cast<int>(text.gift.size()));
    }
    for (std::size_t i = 0; i < omens.size(); ++i) {
        CreationPageRow row;
        row.key = std::to_string(i + 1);
        row.label = omens[i].name;
        row.value = omens[i].omen == omen_ ? std::string("TAKEN") : omens[i].gift;
        row.measureValueCells = widestGift;
        row.accent = kOmenInk;
        row.labelTakesAccent = true;
        out.rows.push_back(std::move(row));

        CreationDetailMeasure sample;
        sample.hasBadge = true;
        sample.lines = detailLines(omens[i]);
        sample.hasCommitVerb = true;
        out.detailHoldSamples.push_back(std::move(sample));
    }
    out.cursor = std::clamp(guidedCursor_, 0, static_cast<int>(omens.size()) - 1);
    const sim::OmenText& hovered = omens[static_cast<std::size_t>(out.cursor)];
    const bool taken = hovered.omen == omen_;
    out.detailBadge = hovered.name;
    out.detailStatus = taken ? "TAKEN" : "";
    out.lines = detailLines(hovered);
    out.commitVerb = confirmVerbOf(promptDevice_, taken ? "KEEP IT" : "BORN UNDER IT");
    return out;
}

CreationPage CreationFlow::pageForCustom() const {
    CreationPage out;
    out.accent = custom_.specialisation().has_value() ? axisAccent(*custom_.specialisation())
                                                       : kPaper;
    out.shape = CreationListShape::Columns;
    out.maxColumns = 2;
    out.masterShare = 54;
    out.bodyHoldRows = 12;
    out.nav = guidedFeet(promptDevice_, "BACK", "PICK");

    // THE LIVE CHECK, in the readout the eye is already on: what is set and
    // what is short, counted.
    const auto favouredCount = static_cast<int>(custom_.favoured().size());
    const auto majorCount = static_cast<int>(custom_.majors().size());
    out.readout = "FAVOURED " + std::to_string(favouredCount) + "/" +
                  std::to_string(sim::kCustomFavouredCount) + "  MAJORS " +
                  std::to_string(majorCount) + "/" + std::to_string(sim::kCustomMajorCount);
    switch (custom_.problem()) {
        case sim::CustomProblem::NoSpecialisation:
            out.instruction = "PICK A REGISTER.";
            break;
        case sim::CustomProblem::FavouredShort:
            out.instruction = sim::kCustomFavouredCount - favouredCount == 1
                                  ? "FAVOUR ONE MORE ATTRIBUTE."
                                  : "FAVOUR TWO ATTRIBUTES.";
            break;
        case sim::CustomProblem::MajorsShort: {
            const int short_ = sim::kCustomMajorCount - majorCount;
            out.instruction = "NAME " + std::to_string(short_) + " MORE MAJOR" +
                              (short_ == 1 ? "." : "S.");
            break;
        }
        case sim::CustomProblem::None:
            out.instruction = "READY. TAKE IT.";
            break;
    }

    const std::vector<std::string> order = customSkillOrder(skills_, registers_);
    const int skillFirst = kCustomRegisterRows + kCustomAttributeRows;
    const int takeRow = skillFirst + static_cast<int>(order.size());

    // --- the rows: registers, attributes, skills, TAKE IT ---------------------
    for (int i = 0; i < kCustomRegisterRows; ++i) {
        const auto axis = static_cast<sim::ChargenAxis>(i);
        CreationPageRow row;
        row.label = pageAxisName(axis);
        row.value = custom_.specialisation() == axis ? "YOURS" : "";
        row.measureValueCells = 5;
        row.accent = axisAccent(axis);
        row.labelTakesAccent = true;
        out.rows.push_back(std::move(row));
    }
    for (int i = 0; i < kCustomAttributeRows; ++i) {
        const auto attribute = static_cast<sim::AttributeId>(i);
        CreationPageRow row;
        row.label = upper(sim::attributeName(attribute));
        const bool favoured = custom_.isFavoured(attribute);
        row.value = favoured ? "FAVOURED" : "";
        row.measureValueCells = 8;
        row.accent = attributeAccent(attribute);
        row.labelTakesAccent = favoured;
        out.rows.push_back(std::move(row));
    }
    for (const std::string& id : order) {
        const sim::SkillTrack::Entry* entry = skills_.find(id);
        const std::optional<sim::ChargenAxis> reg = registers_.registerOf(id);
        CreationPageRow row;
        row.label = entry != nullptr ? entry->displayName : id;
        const bool major = custom_.isMajor(id);
        row.value = major ? "MAJ " + std::to_string(custom_.startOf(id, registers_)) : "";
        row.measureValueCells = 6;
        row.accent = reg.has_value() ? axisAccent(*reg) : kPaper;
        row.labelTakesAccent = major;
        out.rows.push_back(std::move(row));
    }
    {
        CreationPageRow row;
        row.label = "TAKE IT";
        row.accent = custom_.complete() ? kPaper : kMissing;
        row.labelTakesAccent = true;
        out.rows.push_back(std::move(row));
    }
    out.cursor = std::clamp(guidedCursor_, 0, takeRow);

    // The tallest panes: a register's skill list, the TAKE IT summary.
    {
        CreationDetailMeasure registerSample;
        registerSample.hasBadge = true;
        PanelLine meaning;
        meaning.body = "LETTERS, WEIGHING, THE LINK AND THE LONG GAME.";
        registerSample.lines.push_back(meaning);
        PanelLine list;
        list.bullet = Bullet::Dot;
        list.name = "ITS SKILLS";
        for (const std::string& id : order) {
            const sim::SkillTrack::Entry* entry = skills_.find(id);
            list.body += (list.body.empty() ? "" : ", ") + (entry != nullptr ? entry->displayName : id);
        }
        registerSample.lines.push_back(std::move(list));
        PanelLine rule;
        rule.body = "MAJORS IN IT START AT 25. THE REST AT 20.";
        registerSample.lines.push_back(std::move(rule));
        registerSample.hasCommitVerb = true;
        out.detailHoldSamples.push_back(std::move(registerSample));

        CreationDetailMeasure takeSample;
        takeSample.hasBadge = true;
        takeSample.barCount = static_cast<int>(sim::kAttributeCount);
        PanelLine majors;
        majors.bullet = Bullet::Dot;
        majors.name = "MAJORS";
        majors.body = "SKYRUNNING 25, CRACKSMANSHIP 25, STREETWISE 25, SIDEARMS 25, "
                      "FISHING 25, SEACRAFT 25, LINKCRAFT 20";
        takeSample.lines.push_back(std::move(majors));
        takeSample.hasCommitVerb = true;
        out.detailHoldSamples.push_back(std::move(takeSample));
    }

    const auto majorsLine = [this]() {
        PanelLine line;
        line.bullet = Bullet::Dot;
        line.name = "MAJORS";
        line.bodyInk = InkRole::Number;
        for (const std::string& id : custom_.majors()) {
            const sim::SkillTrack::Entry* entry = skills_.find(id);
            if (!line.body.empty()) {
                line.body += ", ";
            }
            line.body += (entry != nullptr ? entry->displayName : id) + " " +
                         std::to_string(custom_.startOf(id, registers_));
        }
        if (line.body.empty()) {
            line.body = "NONE YET";
            line.bodyInk = InkRole::Dim;
        }
        return line;
    };

    if (out.cursor < kCustomRegisterRows) {
        const auto axis = static_cast<sim::ChargenAxis>(out.cursor);
        const bool mine = custom_.specialisation() == axis;
        out.accent = axisAccent(axis);
        out.detailBadge = pageAxisName(axis);
        out.detailStatus = mine ? "YOURS" : "";
        PanelLine meaning;
        meaning.body = registers_.meaningOf(axis);
        out.lines.push_back(std::move(meaning));
        PanelLine list;
        list.bullet = Bullet::Dot;
        list.name = "ITS SKILLS";
        list.nameInk = out.accent;
        for (const std::string& id : registers_.skillsOf(axis)) {
            const sim::SkillTrack::Entry* entry = skills_.find(id);
            list.body += (list.body.empty() ? "" : ", ") + (entry != nullptr ? entry->displayName : id);
        }
        out.lines.push_back(std::move(list));
        PanelLine rule;
        rule.body = "MAJORS IN IT START AT " +
                    std::to_string(sim::kCustomMajorStart + sim::kCustomRegisterBonus) +
                    ". THE REST AT " + std::to_string(sim::kCustomMajorStart) + ".";
        rule.bodyInk = InkRole::Dim;
        out.lines.push_back(std::move(rule));
        out.commitVerb = confirmVerbOf(promptDevice_, mine ? "KEEP IT" : "MY REGISTER");
        return out;
    }
    if (out.cursor < skillFirst) {
        const auto attribute = static_cast<sim::AttributeId>(out.cursor - kCustomRegisterRows);
        const bool favoured = custom_.isFavoured(attribute);
        out.accent = attributeAccent(attribute);
        out.detailBadge = upper(sim::attributeName(attribute));
        out.detailStatus = favoured ? "FAVOURED" : "";
        out.facts = {PanelFact{"STARTS",
                               std::to_string(sim::kAttributeBase +
                                              (favoured ? sim::kCustomFavouredBonus : 0)),
                               InkRole::Number},
                     PanelFact{"FAVOURED", std::to_string(sim::kAttributeBase +
                                                          sim::kCustomFavouredBonus),
                               InkRole::Number}};
        PanelLine rule;
        rule.body = "TWO ARE FAVOURED. THE OTHER TWO STAY AT " +
                    std::to_string(sim::kAttributeBase) + ".";
        rule.bodyInk = InkRole::Dim;
        out.lines.push_back(std::move(rule));
        // STATE CHANGES THE VERB, never a greyed-out press.
        if (favoured) {
            out.commitVerb = confirmVerbOf(promptDevice_, "DROP IT");
        } else if (favouredCount >= sim::kCustomFavouredCount) {
            out.commitVerb = "TWO ALREADY - DROP ONE";
        } else {
            out.commitVerb = confirmVerbOf(promptDevice_, "FAVOUR IT");
        }
        return out;
    }
    if (out.cursor < takeRow) {
        const std::string& id = order[static_cast<std::size_t>(out.cursor - skillFirst)];
        const sim::SkillTrack::Entry* entry = skills_.find(id);
        const std::optional<sim::ChargenAxis> reg = registers_.registerOf(id);
        const bool major = custom_.isMajor(id);
        const bool inRegister = reg.has_value() && reg == custom_.specialisation();
        out.accent = reg.has_value() ? axisAccent(*reg) : kPaper;
        out.detailBadge = entry != nullptr ? entry->displayName : id;
        out.detailStatus = major ? "MAJOR" : "";
        const std::string governed =
            entry != nullptr && entry->governingAttribute.has_value()
                ? upper(sim::attributeName(*entry->governingAttribute))
                : std::string("--");
        out.facts = {
            PanelFact{"REGISTER", reg.has_value() ? meterName(pageAxisName(*reg)) : "--",
                      InkRole::Accent},
            PanelFact{"AS MAJOR",
                      std::to_string(sim::kCustomMajorStart +
                                     (inRegister ? sim::kCustomRegisterBonus : 0)),
                      InkRole::Number},
            PanelFact{"GOVERNED", governed, InkRole::Prose}};
        if (major) {
            out.commitVerb = confirmVerbOf(promptDevice_, "DROP IT");
        } else if (majorCount >= sim::kCustomMajorCount) {
            out.commitVerb = "SEVEN ALREADY - DROP ONE";
        } else {
            out.commitVerb = confirmVerbOf(promptDevice_, "MAKE IT MAJOR");
        }
        return out;
    }
    // TAKE IT
    out.detailBadge = "YOUR OWN CALLING";
    out.detailStatus = customTaken_ ? "TAKEN" : "";
    out.lines.push_back(majorsLine());
    sim::AttributeBlock sheet;
    for (const sim::AttributeId attribute : custom_.favoured()) {
        sheet.setValue(attribute, sim::kAttributeBase + sim::kCustomFavouredBonus);
    }
    for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
        const auto attribute = static_cast<sim::AttributeId>(i);
        PanelBar bar;
        bar.label = std::string(sim::attributeName(attribute));
        bar.filled = std::clamp(sheet.value(attribute) - sim::kAttributeBase, 0,
                                sim::kAttributeBonusPerAttributeCap);
        bar.total = sim::kAttributeBonusPerAttributeCap;
        bar.value = std::to_string(sheet.value(attribute));
        bar.accent = attributeAccent(attribute);
        out.bars.push_back(std::move(bar));
    }
    switch (custom_.problem()) {
        case sim::CustomProblem::NoSpecialisation:
            out.commitVerb = confirmVerbOf(promptDevice_, "PICK A REGISTER FIRST");
            break;
        case sim::CustomProblem::FavouredShort:
            out.commitVerb = confirmVerbOf(promptDevice_, "FAVOUR TWO FIRST");
            break;
        case sim::CustomProblem::MajorsShort:
            out.commitVerb = confirmVerbOf(promptDevice_, "SEVEN MAJORS FIRST");
            break;
        case sim::CustomProblem::None:
            out.commitVerb = confirmVerbOf(promptDevice_, "TAKE IT");
            break;
    }
    return out;
}

CreationPage CreationFlow::pageForReview() const {
    CreationPage out;
    out.accent = kPaper;
    out.shape = CreationListShape::Columns;
    out.maxColumns = 1;
    out.masterShare = 36;
    out.bodyHoldRows = 13;
    out.nav = guidedFeet(promptDevice_, "BACK", "OPEN");
    out.figure = &actors_->forType(
        sim::appearanceOptions()[static_cast<std::size_t>(appearanceIndex_)].type, 0);
    const std::optional<GuidedStage> missing = firstMissingStage();
    int missingCount = 0;
    const sim::Homeland* land = homelands_.find(homelandId_);
    const sim::OmenText* omen = omens_.find(omen_);
    const sim::CallingTemplate* calling =
        chosenCallingId_.empty() ? nullptr : callings_.find(chosenCallingId_);
    const std::string callingName = customTaken_       ? std::string("YOUR OWN")
                                    : calling != nullptr ? calling->name
                                                         : std::string();
    const auto addRow = [&out, &missingCount](std::string key, std::string label,
                                              std::string value, Rgb accent, bool required) {
        CreationPageRow row;
        row.key = std::move(key);
        row.label = std::move(label);
        if (value.empty() && required) {
            value = "NOT YET";
            accent = kMissing;
            ++missingCount;
        }
        row.value = std::move(value);
        row.measureValueCells = static_cast<int>(kMaxNameLength);
        row.accent = accent;
        row.labelTakesAccent = true;
        out.rows.push_back(std::move(row));
    };
    addRow("1", "NAME", name_, kPaper, true);
    addRow("2", "HOMELAND", land != nullptr ? land->people : "", kHomeInk,
           !homelands_.homelands().empty());
    addRow("3", "OMEN", omen != nullptr ? omen->name : "", kOmenInk, !omens_.omens().empty());
    addRow("4", "CALLING", callingName,
           calling != nullptr ? axisAccent(calling->dominantAxis)
           : custom_.specialisation().has_value() ? axisAccent(*custom_.specialisation())
                                                  : kPaper,
           true);
    addRow("5", "YOUR PAST", biography_.loaded() ? (bioDone_ ? "TOLD" : "UNTOLD") : "--", kPaper,
           false);
    addRow("6", "BEGIN", "", missing.has_value() ? kMissing : Rgb{0.52F, 0.82F, 0.48F}, false);
    out.cursor = std::clamp(guidedCursor_, 0, kReviewRows - 1);
    out.readout = missingCount == 0 ? std::string("READY")
                                    : std::to_string(missingCount) + " TO GO";
    out.instruction = missing.has_value() ? "NOT DONE YET." : "IS THIS YOU?";

    // The sheet as it would begin: the calling's attributes, the homeland's
    // lean on top -- exactly what onCharacterCreated will apply.
    sim::AttributeBlock sheet;
    if (customTaken_) {
        for (const sim::AttributeId attribute : custom_.favoured()) {
            sheet.setValue(attribute, sim::kAttributeBase + sim::kCustomFavouredBonus);
        }
    } else {
        for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
            const auto attribute = static_cast<sim::AttributeId>(i);
            sheet.setValue(attribute, sim::kAttributeBase + chargen_.attributeBonus(attribute));
        }
    }
    if (land != nullptr) {
        sheet = sim::leanAttributes(*land, sheet);
    }
    const auto sheetBars = [&sheet]() {
        std::vector<PanelBar> bars;
        for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
            const auto attribute = static_cast<sim::AttributeId>(i);
            PanelBar bar;
            bar.label = std::string(sim::attributeName(attribute));
            bar.filled = std::clamp(sheet.value(attribute) - sim::kAttributeBase, 0,
                                    sim::kAttributeBonusPerAttributeCap + sim::kHomelandAttributeLeanMax);
            bar.total = sim::kAttributeBonusPerAttributeCap + sim::kHomelandAttributeLeanMax;
            bar.value = std::to_string(sheet.value(attribute));
            bar.accent = attributeAccent(attribute);
            bars.push_back(std::move(bar));
        }
        return bars;
    };
    const auto lineOf = [](std::string name, Rgb ink, std::string body, InkRole bodyInk) {
        PanelLine line;
        line.bullet = name.empty() ? Bullet::None : Bullet::Dot;
        line.name = std::move(name);
        line.nameInk = ink;
        line.body = std::move(body);
        line.bodyInk = bodyInk;
        return line;
    };
    const auto whoLines = [&]() {
        std::vector<PanelLine> lines;
        if (land != nullptr) {
            lines.push_back(lineOf(land->trait.name, kHomeInk, land->trait.text, InkRole::Prose));
        }
        if (omen != nullptr) {
            lines.push_back(lineOf(omen->gift, kOmenInk, omen->giftText, InkRole::Prose));
        }
        return lines;
    };
    {
        // BEGIN's pane is the tallest: four bars, the trait, the gift.
        CreationDetailMeasure sample;
        sample.hasBadge = true;
        sample.barCount = static_cast<int>(sim::kAttributeCount);
        for (const sim::Homeland& each : homelands_.homelands()) {
            sample.lines.push_back(lineOf(each.trait.name, kHomeInk, each.trait.text, InkRole::Prose));
            break;
        }
        for (const sim::OmenText& each : omens_.omens()) {
            sample.lines.push_back(lineOf(each.gift, kOmenInk, each.giftText, InkRole::Prose));
            break;
        }
        sample.hasCommitVerb = true;
        out.detailHoldSamples.push_back(std::move(sample));
    }

    switch (static_cast<ReviewRow>(out.cursor)) {
        case ReviewRow::Name: {
            const sim::AppearanceOption& look =
                sim::appearanceOptions()[static_cast<std::size_t>(appearanceIndex_)];
            out.detailBadge = name_.empty() ? std::string("NAMELESS") : name_;
            out.facts = {PanelFact{"LOOK", std::string(look.label), InkRole::Accent}};
            out.commitVerb = confirmVerbOf(promptDevice_, name_.empty() ? "NAME YOURSELF" : "CHANGE IT");
            break;
        }
        case ReviewRow::Homeland: {
            out.accent = kHomeInk;
            if (land == nullptr) {
                out.detailBadge = "HOMELAND";
                out.detailStatus = "NOT YET";
                out.commitVerb = confirmVerbOf(promptDevice_, "PICK ONE");
                break;
            }
            out.detailBadge = land->land;
            out.lines = {lineOf("", kHomeInk, land->oneLine, InkRole::Prose),
                         lineOf("LEANS", kHomeInk, leanLine(*land), InkRole::Number),
                         lineOf(land->trait.name, kHomeInk, land->trait.text, InkRole::Prose)};
            out.commitVerb = confirmVerbOf(promptDevice_, "CHANGE IT");
            break;
        }
        case ReviewRow::Omen: {
            out.accent = kOmenInk;
            if (omen == nullptr) {
                out.detailBadge = "OMEN";
                out.detailStatus = "NOT YET";
                out.commitVerb = confirmVerbOf(promptDevice_, "PICK ONE");
                break;
            }
            out.detailBadge = omen->name;
            out.lines = {lineOf("", kOmenInk, omen->oneLine, InkRole::Prose),
                         lineOf(omen->gift, kOmenInk, omen->giftText, InkRole::Prose)};
            out.commitVerb = confirmVerbOf(promptDevice_, "CHANGE IT");
            break;
        }
        case ReviewRow::Calling: {
            if (callingName.empty()) {
                out.detailBadge = "CALLING";
                out.detailStatus = "NOT YET";
                out.commitVerb = confirmVerbOf(promptDevice_, "PICK ONE");
                break;
            }
            out.detailBadge = callingName;
            out.bars = sheetBars();
            if (customTaken_) {
                out.accent = custom_.specialisation().has_value()
                                 ? axisAccent(*custom_.specialisation())
                                 : kPaper;
                out.detailStatus = custom_.specialisation().has_value()
                                       ? meterName(pageAxisName(*custom_.specialisation()))
                                       : "";
                PanelLine majors;
                majors.bullet = Bullet::Dot;
                majors.name = "MAJORS";
                majors.nameInk = out.accent;
                majors.bodyInk = InkRole::Number;
                for (const std::string& id : custom_.majors()) {
                    const sim::SkillTrack::Entry* entry = skills_.find(id);
                    majors.body += (majors.body.empty() ? "" : ", ") +
                                   (entry != nullptr ? entry->displayName : id);
                }
                out.lines.push_back(std::move(majors));
            } else if (calling != nullptr) {
                out.accent = axisAccent(calling->dominantAxis);
                out.lines = pageTierLines(*calling, out.accent);
            }
            out.commitVerb = confirmVerbOf(promptDevice_, "CHANGE IT");
            break;
        }
        case ReviewRow::Past: {
            out.detailBadge = "YOUR PAST";
            out.detailStatus = "IF YOU LIKE";
            if (!biography_.loaded()) {
                out.lines = {lineOf("", kPaper, "THIS BUILD COULD NOT READ THE QUESTIONS.",
                                    InkRole::Dim)};
                out.commitVerb = "";
                break;
            }
            out.lines = {lineOf("", kPaper,
                                bioDone_ ? "TOLD. TELL IT AGAIN AND IT STARTS OVER."
                                         : "TWELVE QUESTIONS ABOUT WHERE YOU'VE BEEN. "
                                           "THEY COST AND THEY PAY.",
                                InkRole::Prose)};
            out.commitVerb = confirmVerbOf(promptDevice_, bioDone_ ? "TELL IT AGAIN" : "TELL IT");
            break;
        }
        case ReviewRow::Begin:
        case ReviewRow::Count: {
            out.detailBadge = name_.empty() ? std::string("NAMELESS") : name_;
            out.detailStatus = land != nullptr ? land->people : "";
            out.bars = sheetBars();
            out.lines = whoLines();
            if (missing.has_value()) {
                static constexpr std::array<std::string_view, kGuidedStageCount> kNeeds = {
                    "NAME YOURSELF FIRST", "PICK A HOMELAND FIRST", "PICK AN OMEN FIRST",
                    "PICK A CALLING FIRST", "BEGIN"};
                out.commitVerb = confirmVerbOf(
                    promptDevice_, kNeeds[static_cast<std::size_t>(*missing)]);
            } else {
                out.commitVerb = confirmVerbOf(promptDevice_, "BEGIN");
                out.commitCost = "(NO GOING BACK)";
            }
            break;
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// the cache
// ---------------------------------------------------------------------------

void CreationFlow::stateKeyInto(std::string& key) const {
    // Everything page() reads that can change, in one string. Short, and
    // compared byte for byte, so a hit can never be a collision. Written into
    // a buffer the caller keeps, so a frame that changes nothing allocates
    // nothing (every number here fits the small-string buffer).
    key.clear();
    const auto put = [&key](std::int64_t value) {
        key += std::to_string(value);
        key += ',';
    };
    put(static_cast<int>(step_));
    put(originCursor_);
    put(choiceCursor_);
    put(customizeCursor_);
    put(guidedCursor_);
    put(oskCursor_);
    put(appearanceIndex_);
    put(osk_ ? 1 : 0);
    put(editingName_ ? 1 : 0);
    put(quitArmed_ ? 1 : 0);
    put(static_cast<int>(promptDevice_));
    put(bioDone_ ? 1 : 0);
    put(customTaken_ ? 1 : 0);
    put(static_cast<int>(omen_));
    put(verdict_.has_value() ? 1 : 0);
    for (const std::int32_t answer : quizAnswers_) {
        put(answer);
    }
    key += '|';
    for (const std::int32_t answer : bioAnswers_) {
        put(answer);
    }
    key += '|';
    key += name_;
    key += '|';
    key += chosenCallingId_;
    key += '|';
    key += homelandId_;
    key += '|';
    put(custom_.specialisation().has_value() ? static_cast<int>(*custom_.specialisation()) : -1);
    for (const sim::AttributeId attribute : custom_.favoured()) {
        put(static_cast<int>(attribute));
    }
    for (const std::string& id : custom_.majors()) {
        key += id;
        key += ',';
    }
    key += '|';
    // The classic sheet's own spending (the quick starts never move it, but
    // the key must not assume that).
    for (const sim::SkillPick& pick : chargen_.picks()) {
        key += pick.id;
        put(static_cast<int>(pick.tier));
    }
    for (std::size_t i = 0; i < sim::kAttributeCount; ++i) {
        put(chargen_.attributeBonus(static_cast<sim::AttributeId>(i)));
    }
}

bool CreationFlow::redrawNeeded(const Framebuffer& target) const {
    const CreationPage& page = cachedPage();
    keyScratch_ = cacheKey_;
    const auto putFloat = [this](float value) {
        std::uint32_t bits = 0;
        std::memcpy(&bits, &value, sizeof(bits));
        for (int i = 0; i < 4; ++i) {
            keyScratch_ += static_cast<char>((bits >> (8 * i)) & 0xFFU);
        }
    };
    putFloat(page.tutor);
    putFloat(page.commitPulse);
    putFloat(page.alpha);
    putFloat(static_cast<float>(panelTextStep()));  // LAYOUT PASS (P15+): TEXT SIZE
    if (drawnValid_ && drawnTarget_ == &target && drawnWidth_ == target.width() &&
        drawnHeight_ == target.height() && drawnKey_ == keyScratch_) {
        return false;
    }
    drawnKey_ = keyScratch_;
    drawnTarget_ = &target;
    drawnWidth_ = target.width();
    drawnHeight_ = target.height();
    drawnValid_ = true;
    return true;
}

const CreationPage& CreationFlow::cachedPage() const {
    stateKeyInto(keyScratch_);
    if (!cacheValid_ || keyScratch_ != cacheKey_) {
        cache_ = page();
        cacheKey_ = keyScratch_;
        cacheValid_ = true;
    }
    cache_.tutor = tutorValue();
    cache_.commitPulse = commitPulse_.value();
    cache_.alpha = pageAnim_.value();
    return cache_;
}

}  // namespace granadad::render
