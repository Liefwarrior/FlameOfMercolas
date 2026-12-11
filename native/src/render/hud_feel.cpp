#include "granadad/render/hud_feel.hpp"

#include <algorithm>

namespace granadad::render {

void stepVitals(VitalsFeel& feel, int hp, int hpMax, int wind, int windMax, bool alert,
                bool autoFade) noexcept {
    if (!feel.seeded) {
        // A session does not boot with a wound to show: the first step seeds
        // the memory and arms nothing, the earned-text law's own first call.
        feel.seeded = true;
        feel.lastHp = hp;
        feel.lastWind = wind;
        feel.anim.snapTo(true);
    }
    bool changed = false;
    if (hp < feel.lastHp) {
        // A BLOW. The bar drops at once; the span it lost stands pale for a
        // beat. A second blow inside the beat keeps the trail's top where the
        // FIRST one left it and restarts the beat, so a flurry reads as one
        // long bruise draining, not a stutter.
        feel.trailHp = std::max(feel.trailHp, feel.lastHp);
        feel.trailHold = kTrailHoldSteps;
        // A blow cancels a heal still arriving: the solid edge is the truth.
        feel.fillHp = -1;
        changed = true;
    } else if (hp > feel.lastHp) {
        // A HEAL. The new health is there at once in the bar's lifted colour;
        // the solid edge climbs up to meet it after a moment.
        if (feel.fillHp < 0) {
            feel.fillHp = feel.lastHp;
        }
        feel.fillHold = kFillHoldSteps;
        // A heal eats the trail it covers.
        if (feel.trailHp >= 0 && feel.trailHp <= hp) {
            feel.trailHp = -1;
        }
        changed = true;
    }
    if (wind != feel.lastWind) {
        changed = true;
    }
    feel.lastHp = hp;
    feel.lastWind = wind;

    // THE TRAIL DRAINS: an eighth of what is left each step, at least one
    // point -- quick at first, settling into the bar, about a second.
    if (feel.trailHp >= 0) {
        if (feel.trailHold > 0) {
            --feel.trailHold;
        } else {
            const int gap = feel.trailHp - hp;
            feel.trailHp = gap <= 1 ? -1 : feel.trailHp - std::max(1, gap / 8);
        }
    }
    if (feel.fillHp >= 0) {
        if (feel.fillHold > 0) {
            --feel.fillHold;
        } else {
            const int gap = hp - feel.fillHp;
            feel.fillHp = gap <= 1 ? -1 : feel.fillHp + std::max(1, gap / 6);
        }
    }

    const bool full = hp >= std::max(1, hpMax) && wind >= windMax;
    const bool moving = feel.trailHp >= 0 || feel.fillHp >= 0;
    if (!autoFade || alert || changed || moving || !full) {
        feel.calmSteps = 0;
    } else if (feel.calmSteps < kVitalsCalmSteps) {
        ++feel.calmSteps;
    }
    feel.anim.setTarget(feel.calmSteps < kVitalsCalmSteps);
    feel.anim.advance();
}

void stepEffect(EffectFeel& feel, std::string_view id, std::int64_t secondsLeft) noexcept {
    if (id != feel.id || secondsLeft > feel.most) {
        feel.most = std::max<std::int64_t>(1, secondsLeft);
    }
    feel.remaining = static_cast<float>(std::clamp<std::int64_t>(secondsLeft, 0, feel.most)) /
                     static_cast<float>(std::max<std::int64_t>(1, feel.most));
}

namespace {

[[nodiscard]] bool smallWord(std::string_view word) noexcept {
    return word == "THE" || word == "OF" || word == "A" || word == "AN" || word == "TO" ||
           word == "AND";
}

[[nodiscard]] char upper(char c) noexcept {
    return (c >= 'a' && c <= 'z') ? static_cast<char>(c - 'a' + 'A') : c;
}

}  // namespace

std::string effectMonogram(std::string_view name) {
    std::string out;
    std::string firstWord;
    std::size_t i = 0;
    while (i < name.size() && out.size() < 2) {
        while (i < name.size() && name[i] == ' ') {
            ++i;
        }
        const std::size_t start = i;
        while (i < name.size() && name[i] != ' ') {
            ++i;
        }
        if (i == start) {
            break;
        }
        std::string word;
        for (std::size_t k = start; k < i; ++k) {
            word.push_back(upper(name[k]));
        }
        if (firstWord.empty()) {
            firstWord = word;
        }
        if (smallWord(word)) {
            continue;
        }
        out.push_back(word.front());
    }
    if (out.size() == 1 && firstWord.size() >= 2) {
        // ONE WORD: its first two letters, the way a ledger shortens a name.
        out.push_back(firstWord[1]);
    }
    if (out.empty() && !firstWord.empty()) {
        out = firstWord.substr(0, 2);
    }
    return out;
}

std::string_view displayVerb(std::string_view verb, bool crime) noexcept {
    if (verb == "PICKPOCKET") {
        return "LIFT";
    }
    if (verb == "PICK LOCK") {
        return "PICK THE LOCK";
    }
    if (crime && verb == "TAKE QUIETLY") {
        return "LIFT";
    }
    return verb;
}

bool aimIsCrime(std::string_view verb, int kind, bool strangersBox) noexcept {
    if (kind == static_cast<int>(AimKind::Owned)) {
        return true;
    }
    if (verb == "PICKPOCKET") {
        return true;
    }
    if (strangersBox &&
        (verb == "PICK LOCK" || verb == "TAKE" || verb == "TAKE QUIETLY")) {
        return true;
    }
    return false;
}

}  // namespace granadad::render
