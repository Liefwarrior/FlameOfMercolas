#include "granadad/sim/passage.hpp"

#include <fstream>
#include <sstream>

#include <nlohmann/json.hpp>

namespace granadad::sim {

namespace {

[[nodiscard]] std::string stringOr(const nlohmann::json& node, const char* key) {
    const auto it = node.find(key);
    if (it == node.end() || !it->is_string()) {
        return {};
    }
    return it->get<std::string>();
}

/// An integer field, or `fallback` when it's missing; `ok` drops to false when
/// it's there and isn't a whole number.
[[nodiscard]] std::int32_t intOr(const nlohmann::json& node, const char* key,
                                 std::int32_t fallback, bool& ok) {
    const auto it = node.find(key);
    if (it == node.end()) {
        return fallback;
    }
    if (!it->is_number_integer()) {
        ok = false;
        return fallback;
    }
    const std::int64_t v = it->get<std::int64_t>();
    if (v < INT32_MIN || v > INT32_MAX) {
        ok = false;
        return fallback;
    }
    return static_cast<std::int32_t>(v);
}

[[nodiscard]] std::int32_t absI(std::int32_t v) noexcept { return v < 0 ? -v : v; }

[[nodiscard]] std::int32_t chebyshev(std::int32_t ax, std::int32_t ay, std::int32_t bx,
                                     std::int32_t by) noexcept {
    const std::int32_t dx = absI(ax - bx);
    const std::int32_t dy = absI(ay - by);
    return dx > dy ? dx : dy;
}

}  // namespace

std::string_view passageModeSymbol(PassageMode mode) noexcept {
    switch (mode) {
        case PassageMode::Boat:
            return "boat";
        case PassageMode::Cart:
            return "cart";
    }
    return "boat";
}

bool passageModeFromSymbol(std::string_view symbol, PassageMode& out) noexcept {
    if (symbol == "boat") {
        out = PassageMode::Boat;
        return true;
    }
    if (symbol == "cart") {
        out = PassageMode::Cart;
        return true;
    }
    return false;
}

std::filesystem::path passageRawsPath(const std::filesystem::path& contentDir) {
    return contentDir / "raws" / "passage" / "stages.json";
}

PassageRaws PassageRaws::load(const std::filesystem::path& contentDir) {
    std::ifstream file(passageRawsPath(contentDir), std::ios::binary);
    if (!file) {
        return PassageRaws{};
    }
    std::ostringstream text;
    text << file.rdbuf();
    return fromJson(text.str());
}

PassageRaws PassageRaws::fromJson(std::string_view json) {
    PassageRaws out;
    const nlohmann::json document = nlohmann::json::parse(json, nullptr, false);
    if (document.is_discarded() || !document.is_object()) {
        out.warnings_.push_back("stages.json: not a JSON object");
        return out;
    }
    // THE RULES, one per mode. A rule with a zero or negative divisor would be
    // a fare that divides by nothing, so it's refused and the default stands.
    if (const auto rules = document.find("rules"); rules != document.end() && rules->is_object()) {
        for (std::size_t m = 0; m < kPassageModeCount; ++m) {
            const PassageMode mode = static_cast<PassageMode>(m);
            const auto node = rules->find(std::string(passageModeSymbol(mode)));
            if (node == rules->end() || !node->is_object()) {
                continue;
            }
            bool ok = true;
            PassageRule rule;
            rule.fareBase = intOr(*node, "fareBase", rule.fareBase, ok);
            rule.farePerTiles = intOr(*node, "farePerTiles", rule.farePerTiles, ok);
            rule.hoursBase = intOr(*node, "hoursBase", rule.hoursBase, ok);
            rule.hoursPerTiles = intOr(*node, "hoursPerTiles", rule.hoursPerTiles, ok);
            if (!ok || rule.fareBase < 0 || rule.farePerTiles <= 0 || rule.hoursBase < 1 ||
                rule.hoursPerTiles <= 0) {
                out.warnings_.push_back(std::string(passageModeSymbol(mode)) +
                                        ": a rule that can't be priced");
                continue;
            }
            out.rules_[m] = rule;
        }
    }
    const auto stages = document.find("stages");
    if (stages == document.end() || !stages->is_array()) {
        out.warnings_.push_back("stages.json: no stages");
        return out;
    }
    for (const nlohmann::json& node : *stages) {
        if (!node.is_object()) {
            continue;
        }
        PassageStage stage;
        stage.id = stringOr(node, "id");
        stage.place = stringOr(node, "place");
        stage.hand = stringOr(node, "hand");
        const std::string mode = stringOr(node, "mode");
        bool ok = true;
        stage.x = intOr(node, "x", -1, ok);
        stage.y = intOr(node, "y", -1, ok);
        stage.band = intOr(node, "band", -1, ok);
        if (stage.id.empty() || stage.place.empty()) {
            out.warnings_.push_back("a stage with no id or no place");
            continue;
        }
        if (!passageModeFromSymbol(mode, stage.mode)) {
            out.warnings_.push_back(stage.id + ": no such mode '" + mode + "'");
            continue;
        }
        if (!ok || stage.x < 0 || stage.y < 0 || stage.band < 0) {
            out.warnings_.push_back(stage.id + ": no stand to board from");
            continue;
        }
        bool twice = false;
        for (const PassageStage& held : out.stages_) {
            twice = twice || held.id == stage.id || held.place == stage.place;
        }
        if (twice) {
            out.warnings_.push_back(stage.id + ": listed twice");
            continue;
        }
        out.stages_.push_back(std::move(stage));
    }
    return out;
}

const PassageRule& PassageRaws::rule(PassageMode mode) const noexcept {
    const std::size_t m = static_cast<std::size_t>(mode);
    return rules_[m < kPassageModeCount ? m : 0];
}

void PassageRaws::setRule(PassageMode mode, PassageRule rule) noexcept {
    const std::size_t m = static_cast<std::size_t>(mode);
    if (m < kPassageModeCount) {
        rules_[m] = rule;
    }
}

int PassageRaws::stageAtPlace(std::string_view place) const noexcept {
    for (std::size_t i = 0; i < stages_.size(); ++i) {
        if (stages_[i].place == place) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int passageStageInHail(const PassageRaws& raws, std::int32_t x, std::int32_t y,
                       std::int32_t band) noexcept {
    int best = -1;
    std::int32_t bestD = 0;
    const std::vector<PassageStage>& stages = raws.stages();
    for (std::size_t i = 0; i < stages.size(); ++i) {
        const PassageStage& stage = stages[i];
        if (absI(stage.band - band) > kPassageHailBands) {
            continue;
        }
        const std::int32_t d = chebyshev(stage.x, stage.y, x, y);
        if (d > kPassageHailTiles) {
            continue;
        }
        if (best < 0 || d < bestD) {
            best = static_cast<int>(i);
            bestD = d;
        }
    }
    return best;
}

int passageNearestStage(const PassageRaws& raws, PassageMode mode, std::int32_t x,
                        std::int32_t y) noexcept {
    int best = -1;
    std::int32_t bestD = 0;
    const std::vector<PassageStage>& stages = raws.stages();
    for (std::size_t i = 0; i < stages.size(); ++i) {
        if (stages[i].mode != mode) {
            continue;
        }
        const std::int32_t d = chebyshev(stages[i].x, stages[i].y, x, y);
        if (best < 0 || d < bestD) {
            best = static_cast<int>(i);
            bestD = d;
        }
    }
    return best;
}

PassageQuote passageQuote(const PassageRaws& raws, int from, int to) noexcept {
    PassageQuote quote;
    const std::vector<PassageStage>& stages = raws.stages();
    const int count = static_cast<int>(stages.size());
    if (from < 0 || to < 0 || from >= count || to >= count || from == to) {
        return quote;
    }
    const PassageStage& a = stages[static_cast<std::size_t>(from)];
    const PassageStage& b = stages[static_cast<std::size_t>(to)];
    if (a.mode != b.mode) {
        return quote;
    }
    const PassageRule& rule = raws.rule(a.mode);
    quote.exists = true;
    quote.mode = a.mode;
    quote.tiles = chebyshev(a.x, a.y, b.x, b.y);
    quote.fare = rule.fareBase + quote.tiles / rule.farePerTiles;
    quote.hours = rule.hoursBase + quote.tiles / rule.hoursPerTiles;
    return quote;
}

PassageRefusal passageRefusal(const PassageRaws& raws, const PassageAsk& ask) noexcept {
    if (ask.underground) {
        return PassageRefusal::Underground;
    }
    if (ask.inCombat) {
        return PassageRefusal::InCombat;
    }
    if (ask.watchKin) {
        return PassageRefusal::Guise;
    }
    const int count = static_cast<int>(raws.stages().size());
    if (ask.to < 0 || ask.to >= count) {
        return PassageRefusal::NotAStage;
    }
    if (ask.from < 0 || ask.from >= count) {
        return PassageRefusal::NoStageHere;
    }
    if (ask.from == ask.to) {
        return PassageRefusal::AlreadyHere;
    }
    const PassageQuote quote = passageQuote(raws, ask.from, ask.to);
    if (!quote.exists) {
        return PassageRefusal::WrongMode;
    }
    if (!ask.destinationKnown) {
        return PassageRefusal::Unknown;
    }
    if (ask.coin < quote.fare) {
        return PassageRefusal::Broke;
    }
    return PassageRefusal::None;
}

std::string passageRefusalLine(PassageRefusal refusal, PassageMode mode,
                               std::string_view nearestStage) {
    const bool boat = mode == PassageMode::Boat;
    switch (refusal) {
        case PassageRefusal::None:
            return {};
        case PassageRefusal::Underground:
            return "NOTHING RUNS UNDER THE WARD.";
        case PassageRefusal::InCombat:
            return "NOT WITH A FIGHT ON.";
        case PassageRefusal::Guise:
            return boat ? "NO WATERMAN ROWS THE WATCH." : "NO CARTER HAULS THE WATCH.";
        case PassageRefusal::NotAStage:
            return boat ? "NO BOAT PUTS IN THERE." : "NO CART STOPS THERE.";
        case PassageRefusal::NoStageHere: {
            std::string line = boat ? "BOATS LEAVE FROM " : "CARTS LEAVE FROM ";
            std::string where(nearestStage);
            for (char& c : where) {
                if (c >= 'a' && c <= 'z') {
                    c = static_cast<char>(c - 'a' + 'A');
                }
            }
            line += where.empty() ? std::string("A STAGE") : where;
            line += '.';
            return line;
        }
        case PassageRefusal::AlreadyHere:
            return "YOU'RE STANDING AT IT.";
        case PassageRefusal::WrongMode:
            return boat ? "A WATERMAN'S STAIR. NO CART GOES THERE."
                        : "A CARTER'S STOP. NO BOAT GOES THERE.";
        case PassageRefusal::Unknown:
            return "YOU DON'T KNOW IT TO ASK FOR IT.";
        case PassageRefusal::Broke:
            return boat ? "THE WATERMAN WANTS COIN YOU HAVEN'T GOT."
                        : "THE CARTER WANTS COIN YOU HAVEN'T GOT.";
    }
    return {};
}

std::string passageFareText(std::int32_t fare) { return std::to_string(fare) + " C"; }

std::string passageHoursText(std::int32_t hours) {
    return std::to_string(hours) + (hours == 1 ? " HOUR" : " HOURS");
}

}  // namespace granadad::sim
