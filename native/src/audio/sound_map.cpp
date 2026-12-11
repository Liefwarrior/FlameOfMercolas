// See sound_map.hpp. Parsed with nlohmann in its no-throw mode: a bad map is
// a stderr line and the compiled fallback manifest, never an exception out of
// the audio boot.

#include "granadad/audio/sound_map.hpp"

#include <nlohmann/json.hpp>

#include <fstream>
#include <sstream>

namespace granadad::audio {

namespace {

// Enum order, one per id. The static_assert below and the test suite's
// round-trip keep it honest when an id is appended.
constexpr std::string_view kSoundIdNames[] = {
    "FootstepStone",
    "FootstepWood",
    "FootstepEarth",
    "FootstepCloth",
    "FootstepIce",
    "WadeSplash",
    "WaterDrip",
    "UiClick",
    "UiBack",
    "UiConfirm",
    "UiError",
    "UiOpen",
    "UiClose",
    "UiSelect",
    "UiTick",
    "UiToggle",
    "UiQuestion",
    "UiScroll",
    "BookOpen",
    "BookClose",
    "BookFlip",
    "CoinHandle",
    "DoorOpen",
    "DoorClose",
    "Creak",
    "MetalLatch",
    "MetalClick",
    "KnifeDraw",
    "KnifeSlice",
    "Chop",
    "ClothRustle",
    "PunchMedium",
    "PunchHeavy",
    "ThudMedium",
    "ThudHeavy",
    "GrazeLight",
    "Whoosh",
    "SwordDraw",
    "SwordClash",
    "SwordHit",
    "HelmetHit",
    "HarbourBell",
    "FootstepMetal",
    "FootstepGravel",
    "FootstepMud",
    "WhooshHard",
    "HitGrave",
    "Sheathe",
    "PlayerHurt",
    "PlayerDown",
    "CaseClosed",
    "AmbienceCoastal",
    "AmbienceStone",
    "AmbienceOrganic",
    "CaseNews",
    "SkillUp",
    "LegendRung",
    "CoinGain",
    "ItemTake",
    "PackOpen",
    "SearchOpen",
    "FootstepWet",
    "AmbienceCave",
    "LockPinSet",
    "LockMiss",
    "LockPickBroke",
    "LockOpened",
    "LockForced",
    "CastFizzle",
    "EmberOpen",
    "BoltMorale",
    "RatSqueak"
};

static_assert(sizeof(kSoundIdNames) / sizeof(kSoundIdNames[0]) == kSoundIdCount,
              "kSoundIdNames must name every SoundId, in enum order");

using json = nlohmann::json;

void setError(std::string* error, std::string text) {
    if (error != nullptr) {
        *error = std::move(text);
    }
}

/// A [lo, hi] pair of positive numbers, lo <= hi. Missing key = untouched.
[[nodiscard]] bool readRange(const json& obj, const char* key, float& lo, float& hi,
                             const std::string& where, std::string* error) {
    const auto it = obj.find(key);
    if (it == obj.end()) {
        return true;
    }
    if (!it->is_array() || it->size() != 2 || !(*it)[0].is_number() ||
        !(*it)[1].is_number()) {
        setError(error, where + ": \"" + key + "\" must be [lo, hi]");
        return false;
    }
    const double a = (*it)[0].get<double>();
    const double b = (*it)[1].get<double>();
    if (!(a > 0.0) || !(b >= a) || b > 4.0) {
        setError(error, where + ": \"" + key + "\" wants 0 < lo <= hi <= 4");
        return false;
    }
    lo = static_cast<float>(a);
    hi = static_cast<float>(b);
    return true;
}

[[nodiscard]] bool readFile(const json& entry, float tierGainDb, SoundMapFile& out,
                            const std::string& where, std::string* error) {
    if (entry.is_string()) {
        out.rel = entry.get<std::string>();
        out.gainDb = tierGainDb;
    } else if (entry.is_object() && entry.contains("file") && entry["file"].is_string()) {
        out.rel = entry["file"].get<std::string>();
        out.gainDb = tierGainDb;
        if (entry.contains("gainDb")) {
            if (!entry["gainDb"].is_number()) {
                setError(error, where + ": gainDb must be a number");
                return false;
            }
            out.gainDb = static_cast<float>(entry["gainDb"].get<double>());
        }
    } else {
        setError(error, where + ": a file is a path string or {\"file\": ..., \"gainDb\": ...}");
        return false;
    }
    if (out.rel.empty() || out.gainDb < -60.0F || out.gainDb > 24.0F) {
        setError(error, where + ": empty path or gainDb outside -60..24");
        return false;
    }
    return true;
}

}  // namespace

std::string_view soundIdName(SoundId id) noexcept {
    const std::size_t i = soundIndex(id);
    return i < kSoundIdCount ? kSoundIdNames[i] : std::string_view{};
}

std::optional<SoundId> soundIdFromName(std::string_view name) noexcept {
    for (std::size_t i = 0; i < kSoundIdCount; ++i) {
        if (kSoundIdNames[i] == name) {
            return static_cast<SoundId>(i);
        }
    }
    return std::nullopt;
}

std::optional<std::string> SoundMap::rootDir(std::string_view key) const {
    for (const auto& [k, dir] : roots) {
        if (k == key) {
            return dir;
        }
    }
    return std::nullopt;
}

std::optional<SoundMap> parseSoundMap(std::string_view text, std::string* error) {
    const json doc = json::parse(text.begin(), text.end(), nullptr, /*allow_exceptions=*/false,
                                 /*ignore_comments=*/true);
    if (doc.is_discarded() || !doc.is_object()) {
        setError(error, "not a JSON object");
        return std::nullopt;
    }
    SoundMap map;
    const auto roots = doc.find("roots");
    if (roots == doc.end() || !roots->is_object() || roots->empty()) {
        setError(error, "\"roots\" must be an object of key -> directory");
        return std::nullopt;
    }
    for (auto it = roots->begin(); it != roots->end(); ++it) {
        if (!it.value().is_string() || it.value().get<std::string>().empty()) {
            setError(error, "root \"" + it.key() + "\" must be a directory string");
            return std::nullopt;
        }
        map.roots.emplace_back(it.key(), it.value().get<std::string>());
    }
    const auto events = doc.find("events");
    if (events == doc.end() || !events->is_object()) {
        setError(error, "\"events\" must be an object of SoundId name -> event");
        return std::nullopt;
    }
    for (auto it = events->begin(); it != events->end(); ++it) {
        const std::string& name = it.key();
        const std::optional<SoundId> id = soundIdFromName(name);
        if (!id.has_value()) {
            setError(error, "unknown event \"" + name + "\" (not a SoundId)");
            return std::nullopt;
        }
        const json& ev = it.value();
        if (!ev.is_object()) {
            setError(error, name + ": an event is an object");
            return std::nullopt;
        }
        SoundMapEvent& out = map.events[soundIndex(*id)];
        if (out.present) {
            setError(error, name + ": named twice");
            return std::nullopt;
        }
        out.present = true;
        if (ev.contains("gain")) {
            if (!ev["gain"].is_number() || ev["gain"].get<double>() < 0.0 ||
                ev["gain"].get<double>() > 4.0) {
                setError(error, name + ": gain must be a number in 0..4");
                return std::nullopt;
            }
            out.tuning.gain = static_cast<float>(ev["gain"].get<double>());
        }
        if (!readRange(ev, "volume", out.tuning.volumeLo, out.tuning.volumeHi, name, error) ||
            !readRange(ev, "pitch", out.tuning.pitchLo, out.tuning.pitchHi, name, error)) {
            return std::nullopt;
        }
        if (ev.contains("with")) {
            if (!ev["with"].is_array()) {
                setError(error, name + ": \"with\" is a list of event names");
                return std::nullopt;
            }
            for (const json& w : ev["with"]) {
                const std::optional<SoundId> other =
                    w.is_string() ? soundIdFromName(w.get<std::string>()) : std::nullopt;
                if (!other.has_value() || *other == *id) {
                    setError(error, name + ": \"with\" names an unknown event or itself");
                    return std::nullopt;
                }
                out.tuning.with.push_back(*other);
            }
        }
        if (ev.contains("tiers")) {
            if (!ev["tiers"].is_array()) {
                setError(error, name + ": \"tiers\" is a list");
                return std::nullopt;
            }
            for (const json& t : ev["tiers"]) {
                if (!t.is_object() || !t.contains("root") || !t["root"].is_string() ||
                    !t.contains("files") || !t["files"].is_array()) {
                    setError(error, name + ": a tier is {\"root\": ..., \"files\": [...]}");
                    return std::nullopt;
                }
                SoundMapTier tier;
                tier.root = t["root"].get<std::string>();
                if (!map.rootDir(tier.root).has_value()) {
                    setError(error, name + ": unknown root \"" + tier.root + "\"");
                    return std::nullopt;
                }
                float tierGainDb = 0.0F;
                if (t.contains("gainDb")) {
                    if (!t["gainDb"].is_number()) {
                        setError(error, name + ": tier gainDb must be a number");
                        return std::nullopt;
                    }
                    tierGainDb = static_cast<float>(t["gainDb"].get<double>());
                }
                for (const json& f : t["files"]) {
                    SoundMapFile file;
                    if (!readFile(f, tierGainDb, file, name, error)) {
                        return std::nullopt;
                    }
                    tier.files.push_back(std::move(file));
                }
                out.tiers.push_back(std::move(tier));
            }
        }
    }
    return map;
}

std::optional<SoundMap> readSoundMap(const std::filesystem::path& contentDir,
                                     std::string* error) {
    const std::filesystem::path path = contentDir / std::filesystem::path(kSoundMapRel);
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        setError(error, "no sound map at " + path.string());
        return std::nullopt;
    }
    std::ostringstream text;
    text << in.rdbuf();
    std::string why;
    std::optional<SoundMap> map = parseSoundMap(text.str(), &why);
    if (!map.has_value()) {
        setError(error, path.string() + ": " + why);
    }
    return map;
}

}  // namespace granadad::audio
