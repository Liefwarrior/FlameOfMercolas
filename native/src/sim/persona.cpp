// THE RING OF ILLUSION -- the faces, the table and the one rule. See
// persona.hpp for the ruling this is built on.

#include "granadad/sim/persona.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

#include "granadad/sim/save_bytes.hpp"

namespace granadad::sim {

using namespace savebytes;

namespace {

constexpr std::uint8_t kPersonaVersion = 2;   // 2: the Skyrunner's face; 1 had five
constexpr std::uint32_t kPersonaHashMarker = 0x5052534EU;  // "PRSN"

constexpr std::string_view kGuiseSymbols[kGuiseCount] = {"none",   "dockhand",   "watchman",
                                                         "priest", "shopkeeper", "skyrunner"};
constexpr std::string_view kActSymbols[kGuiseActCount] = {
    "lift", "burgle", "smuggle", "fence", "extort", "roofrun", "brawl", "steel", "killing",
    "pick"};
constexpr std::string_view kPostureSymbols[] = {"none", "part", "revere"};

[[nodiscard]] std::string stringOr(const nlohmann::json& node, const char* key) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_string()) {
        return {};
    }
    return found->get<std::string>();
}

[[nodiscard]] bool boolOr(const nlohmann::json& node, const char* key, bool fallback) {
    const auto found = node.find(key);
    if (found == node.end() || !found->is_boolean()) {
        return fallback;
    }
    return found->get<bool>();
}

[[nodiscard]] std::size_t slot(Guise guise) noexcept { return static_cast<std::size_t>(guise); }

}  // namespace

// --- names ------------------------------------------------------------------

std::string_view guiseSymbol(Guise guise) noexcept {
    const std::size_t at = slot(guise);
    return at < kGuiseCount ? kGuiseSymbols[at] : std::string_view("none");
}

bool guiseFromSymbol(std::string_view symbol, Guise& out) noexcept {
    for (std::size_t i = 0; i < kGuiseCount; ++i) {
        if (kGuiseSymbols[i] == symbol) {
            out = static_cast<Guise>(i);
            return true;
        }
    }
    return false;
}

std::string_view guiseActSymbol(GuiseAct act) noexcept {
    const auto at = static_cast<std::size_t>(act);
    return at < kGuiseActCount ? kActSymbols[at] : std::string_view("?");
}

bool guiseActFromSymbol(std::string_view symbol, GuiseAct& out) noexcept {
    for (std::size_t i = 0; i < kGuiseActCount; ++i) {
        if (kActSymbols[i] == symbol) {
            out = static_cast<GuiseAct>(i);
            return true;
        }
    }
    return false;
}

std::string_view streetPostureSymbol(StreetPosture posture) noexcept {
    const auto at = static_cast<std::size_t>(posture);
    return at < std::size(kPostureSymbols) ? kPostureSymbols[at] : std::string_view("none");
}

bool streetPostureFromSymbol(std::string_view symbol, StreetPosture& out) noexcept {
    for (std::size_t i = 0; i < std::size(kPostureSymbols); ++i) {
        if (kPostureSymbols[i] == symbol) {
            out = static_cast<StreetPosture>(i);
            return true;
        }
    }
    return false;
}

// --- the table --------------------------------------------------------------

std::filesystem::path guiseRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "persona" / "guises.json";
}

std::filesystem::path guiseExtraPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "persona" / "guises_extra.json";
}

GuiseTable GuiseTable::load(const std::filesystem::path& contentDir) {
    std::ifstream file(guiseRawsPath(contentDir), std::ios::binary);
    if (!file) {
        return GuiseTable{};
    }
    std::ostringstream text;
    text << file.rdbuf();
    GuiseTable out = fromJson(text.str());
    std::ifstream extra(guiseExtraPath(contentDir), std::ios::binary);
    if (extra) {
        std::ostringstream more;
        more << extra.rdbuf();
        (void)out.addJson(more.str());
    }
    return out;
}

GuiseTable GuiseTable::fromJson(std::string_view json) {
    GuiseTable out;
    const nlohmann::json document = nlohmann::json::parse(json, nullptr, false);
    if (document.is_discarded() || !document.is_object()) {
        return out;
    }
    out.ringId_ = stringOr(document, "ring");
    out.menuLine_ = stringOr(document, "menuLine");
    out.breakLine_ = stringOr(document, "breakLine");
    out.pierceLine_ = stringOr(document, "pierceLine");
    out.benchLine_ = stringOr(document, "benchLine");
    const auto guises = document.find("guises");
    if (guises == document.end() || !guises->is_array()) {
        return out;
    }
    for (const nlohmann::json& node : *guises) {
        if (!node.is_object()) {
            continue;
        }
        const std::string id = stringOr(node, "id");
        GuiseRow row;
        if (!guiseFromSymbol(id, row.guise) || row.guise == Guise::None) {
            out.warnings_.push_back(id + ": not a face this build knows");
            continue;
        }
        if (out.row(row.guise) != nullptr) {
            out.warnings_.push_back(id + ": listed twice");
            continue;
        }
        row.name = stringOr(node, "name");
        row.line = stringOr(node, "line");
        if (row.name.empty()) {
            out.warnings_.push_back(id + ": no name");
            continue;
        }
        bool clean = true;
        const auto fits = node.find("fits");
        if (fits != node.end() && fits->is_array()) {
            for (const nlohmann::json& act : *fits) {
                GuiseAct parsed = GuiseAct::Lift;
                if (!act.is_string() || !guiseActFromSymbol(act.get<std::string>(), parsed)) {
                    clean = false;
                    break;
                }
                // A killing fits no face. The raws can't say otherwise.
                if (parsed == GuiseAct::Killing) {
                    clean = false;
                    break;
                }
                row.fits |= 1U << static_cast<std::uint32_t>(parsed);
            }
        }
        if (!clean) {
            out.warnings_.push_back(id + ": an act in fits this build refuses");
            continue;
        }
        row.frisked = boolOr(node, "frisked", true);
        row.watchKin = boolOr(node, "watchKin", false);
        const std::string posture = stringOr(node, "posture");
        if (!posture.empty() && !streetPostureFromSymbol(posture, row.posture)) {
            out.warnings_.push_back(id + ": no such posture");
            continue;
        }
        out.rows_.push_back(std::move(row));
    }
    return out;
}

std::size_t GuiseTable::addJson(std::string_view json) {
    GuiseTable more = fromJson(json);
    std::size_t added = 0;
    for (const std::string& warning : more.warnings_) {
        warnings_.push_back(warning);
    }
    for (GuiseRow& row : more.rows_) {
        if (this->row(row.guise) != nullptr) {
            warnings_.push_back(std::string(guiseSymbol(row.guise)) + ": listed twice");
            continue;
        }
        rows_.push_back(std::move(row));
        ++added;
    }
    return added;
}

const GuiseRow* GuiseTable::row(Guise guise) const noexcept {
    for (const GuiseRow& row : rows_) {
        if (row.guise == guise) {
            return &row;
        }
    }
    return nullptr;
}

bool GuiseTable::fits(Guise guise, GuiseAct act) const noexcept {
    if (guise == Guise::None) {
        return true;
    }
    const GuiseRow* found = row(guise);
    return found != nullptr && (found->fits & (1U << static_cast<std::uint32_t>(act))) != 0;
}

// --- the verdict ------------------------------------------------------------

ActVerdict judgeAct(Guise presented, const GuiseTable& table, GuiseAct act, bool witnessed,
                    Seer seer) noexcept {
    ActVerdict out;
    if (!witnessed) {
        return out;
    }
    out.report = ActReport::True;
    if (presented == Guise::None) {
        return out;
    }
    if (seesTrue(seer)) {
        out.breaks = GuiseBreak::Pierced;
        return out;
    }
    if (table.fits(presented, act)) {
        out.report = ActReport::Guise;
        return out;
    }
    out.breaks = GuiseBreak::OutOfCharacter;
    return out;
}

// --- the state --------------------------------------------------------------

void Persona::breakIllusion() noexcept {
    presented_ = Guise::None;
    ++breaks_;
}

std::int32_t Persona::heat(Guise guise) const noexcept {
    const std::size_t at = slot(guise);
    return at == 0 || at >= kGuiseCount ? 0 : heat_[at];
}

void Persona::addHeat(Guise guise, std::int32_t delta) noexcept {
    const std::size_t at = slot(guise);
    if (at == 0 || at >= kGuiseCount) {
        return;
    }
    heat_[at] = std::clamp(heat_[at] + delta, 0, kHeatMax);
    if (heat_[at] >= kWarrantAt) {
        warrant_[at] = true;
    } else if (heat_[at] < kWarrantLapsesAt) {
        warrant_[at] = false;
    }
}

bool Persona::wanted(Guise guise) const noexcept {
    const std::size_t at = slot(guise);
    return at != 0 && at < kGuiseCount && warrant_[at];
}

std::int32_t Persona::clearHeat(Guise guise) noexcept {
    const std::size_t at = slot(guise);
    if (at == 0 || at >= kGuiseCount) {
        return 0;
    }
    const std::int32_t was = heat_[at];
    heat_[at] = 0;
    warrant_[at] = false;
    return was;
}

void Persona::cool(std::int64_t tick) noexcept {
    // The ledger's rule (CrimeLedger::cool) with one difference: while no
    // face has any heat the anchor just follows the clock, so a face that
    // first gets heard of on day three cools from day three and not from the
    // morning the game began.
    const bool any = std::any_of(heat_.begin(), heat_.end(), [](std::int32_t h) { return h > 0; });
    if (!any || tick <= cooledAtTick_) {
        cooledAtTick_ = tick;
        return;
    }
    const std::int64_t points = (tick - cooledAtTick_) / kHeatCoolSeconds;
    if (points <= 0) {
        return;
    }
    cooledAtTick_ += points * kHeatCoolSeconds;
    const auto down = static_cast<std::int32_t>(std::min<std::int64_t>(points, kHeatMax));
    for (std::size_t i = 1; i < kGuiseCount; ++i) {
        addHeat(static_cast<Guise>(i), -down);
    }
}

bool Persona::active() const noexcept {
    if (presented_ != Guise::None || breaks_ != 0) {
        return true;
    }
    for (std::size_t i = 0; i < kGuiseCount; ++i) {
        if (heat_[i] != 0 || warrant_[i]) {
            return true;
        }
    }
    return false;
}

void Persona::hashInto(HashSink& sink) const {
    if (!active()) {
        return;
    }
    sink.put_int(kPersonaHashMarker);
    sink.put_byte(static_cast<std::uint32_t>(presented_));
    sink.put_int(static_cast<std::uint32_t>(breaks_));
    sink.put_long(static_cast<std::uint64_t>(cooledAtTick_));
    for (std::size_t i = 0; i < kGuiseCount; ++i) {
        sink.put_int(static_cast<std::uint32_t>(heat_[i]));
        sink.put_byte(warrant_[i] ? 1U : 0U);
    }
}

void Persona::encodeSave(std::vector<std::uint8_t>& out) const {
    putHead(out, 'P', 'R', kPersonaVersion);
    putU8(out, static_cast<std::uint32_t>(presented_));
    putI32(out, breaks_);
    putI64(out, cooledAtTick_);
    for (std::size_t i = 0; i < kGuiseCount; ++i) {
        putI32(out, heat_[i]);
    }
    for (std::size_t i = 0; i < kGuiseCount; ++i) {
        putBool(out, warrant_[i]);
    }
}

bool Persona::decodeSave(std::span<const std::uint8_t> in) {
    // a save from before the Skyrunner's face has five of each; the sixth starts clean
    std::size_t faces = kGuiseCount;
    Reader r(in);
    if (!r.head('P', 'R', kPersonaVersion)) {
        r = Reader(in);
        if (!r.head('P', 'R', 1)) {
            return false;
        }
        faces = kGuiseCountV1;
    }
    const std::uint8_t presented = r.u8();
    const std::int32_t breaks = r.i32();
    const std::int64_t cooledAt = r.i64();
    std::array<std::int32_t, kGuiseCount> heat{};
    for (std::size_t i = 0; i < faces; ++i) {
        heat[i] = r.i32();
    }
    std::array<bool, kGuiseCount> warrant{};
    for (std::size_t i = 0; i < faces; ++i) {
        warrant[i] = r.boolean();
    }
    if (!r.done() || presented >= faces || breaks < 0 || cooledAt < 0 || heat[0] != 0 ||
        warrant[0]) {
        return false;
    }
    for (const std::int32_t h : heat) {
        if (h < 0 || h > kHeatMax) {
            return false;
        }
    }
    presented_ = static_cast<Guise>(presented);
    breaks_ = breaks;
    cooledAtTick_ = cooledAt;
    heat_ = heat;
    warrant_ = warrant;
    return true;
}

}  // namespace granadad::sim
