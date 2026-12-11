// THE SOUND MAP (Phase 15+, lane S): content/raws/audio/sound_map.json, the
// committed Little Robot subset under content/audio/little-robot, and the
// engine's per-event tuning and hot swap -- all headless, all on checkouts
// with or without the licensed Kenney/LOT trees.

#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include "granadad/audio/audio_engine.hpp"
#include "granadad/audio/sound_bank.hpp"
#include "granadad/audio/sound_map.hpp"
#include "granadad/content/content_dir.hpp"

using granadad::audio::AudioEngine;
using granadad::audio::BedId;
using granadad::audio::kSoundIdCount;
using granadad::audio::SoundBank;
using granadad::audio::SoundId;
using granadad::audio::SoundMap;
using granadad::audio::SoundMapFile;
using granadad::audio::SoundMapTier;

namespace {

namespace fs = std::filesystem;

[[nodiscard]] fs::path contentRoot() { return granadad::content::contentDir(); }

[[nodiscard]] bool treePresent(const SoundMap& map, const std::string& key) {
    const auto dir = map.rootDir(key);
    std::error_code ec;
    return dir.has_value() && fs::is_directory(contentRoot() / fs::path(*dir), ec);
}

[[nodiscard]] SoundMap shippedMap() {
    std::string why;
    const auto map = granadad::audio::readSoundMap(contentRoot(), &why);
    INFO(why);
    REQUIRE(map.has_value());
    return *map;
}

/// A map of ONE event, everything else unnamed.
[[nodiscard]] SoundMap oneEventMap(SoundId id, std::vector<SoundMapTier> tiers) {
    SoundMap map;
    map.roots = {{"nowhere", "audio/no-such-pack"}, {"lr", "audio/little-robot"}};
    auto& ev = map.events[granadad::audio::soundIndex(id)];
    ev.present = true;
    ev.tiers = std::move(tiers);
    return map;
}

}  // namespace

TEST_CASE("every SoundId has a name, and the name round-trips") {
    std::set<std::string> seen;
    for (std::size_t i = 0; i < kSoundIdCount; ++i) {
        const auto id = static_cast<SoundId>(i);
        const std::string_view name = granadad::audio::soundIdName(id);
        CAPTURE(i);
        REQUIRE_FALSE(name.empty());
        CHECK(seen.insert(std::string(name)).second);
        const auto back = granadad::audio::soundIdFromName(name);
        REQUIRE(back.has_value());
        CHECK(*back == id);
    }
    CHECK(granadad::audio::soundIdName(SoundId::UiTick) == "UiTick");
    CHECK(granadad::audio::soundIdName(SoundId::BoltMorale) == "BoltMorale");
    CHECK_FALSE(granadad::audio::soundIdFromName("Magicka").has_value());
}

TEST_CASE("the shipped sound map parses and names every event") {
    const SoundMap map = shippedMap();
    for (std::size_t i = 0; i < kSoundIdCount; ++i) {
        CAPTURE(granadad::audio::soundIdName(static_cast<SoundId>(i)));
        CHECK(map.events[i].present);
        const auto& t = map.events[i].tuning;
        CHECK(t.volumeLo <= t.volumeHi);
        CHECK(t.pitchLo <= t.pitchHi);
        CHECK(t.pitchLo > 0.0F);
    }
    CHECK(map.rootDir("lr").has_value());
    CHECK(map.rootDir("kenney").has_value());
    CHECK(map.rootDir("lot").has_value());
}

TEST_CASE("every file the map names exists where its tree is present, and the committed tree holds only mapped files") {
    const SoundMap map = shippedMap();
    // The committed pack is on EVERY checkout, the docker gate's included.
    REQUIRE(treePresent(map, "lr"));
    std::set<std::string> lrNamed;
    for (std::size_t i = 0; i < kSoundIdCount; ++i) {
        for (const SoundMapTier& tier : map.events[i].tiers) {
            const bool present = treePresent(map, tier.root);
            if (tier.root == "lr") {
                CHECK(present);
            }
            if (!present) {
                continue;  // a licensed tree this checkout lacks: the fallback's job
            }
            const fs::path root = contentRoot() / fs::path(*map.rootDir(tier.root));
            for (const SoundMapFile& file : tier.files) {
                CAPTURE(tier.root);
                CAPTURE(file.rel);
                CHECK(fs::is_regular_file(root / fs::path(file.rel)));
                if (tier.root == "lr") {
                    lrNamed.insert(file.rel);
                }
            }
        }
    }
    // The owner's licensing ruling: commit ONLY the files the game maps.
    const fs::path lrRoot = contentRoot() / fs::path(*map.rootDir("lr"));
    std::size_t committed = 0;
    for (const auto& entry : fs::directory_iterator(lrRoot)) {
        if (entry.path().extension() == ".ogg") {
            ++committed;
            CAPTURE(entry.path().filename().string());
            CHECK(lrNamed.count(entry.path().filename().string()) == 1U);
        }
    }
    CHECK(committed == lrNamed.size());
    // ...and the credit is beside them.
    CHECK(fs::is_regular_file(lrRoot / "CREDITS.txt"));
}

TEST_CASE("the shipped map gives a fresh checkout real sound where the beeps were") {
    // Whatever licensed trees this checkout has, these events always speak:
    // their last tier is the committed pack.
    const SoundBank bank = SoundBank::loadMapped(contentRoot());
    REQUIRE(bank.fromMap());
    for (const SoundId id : {SoundId::UiTick, SoundId::UiConfirm, SoundId::UiError,
                             SoundId::UiOpen, SoundId::UiClose, SoundId::UiSelect,
                             SoundId::CoinGain, SoundId::PackOpen, SoundId::SearchOpen,
                             SoundId::FootstepWet, SoundId::FootstepEarth, SoundId::FootstepStone,
                             SoundId::WadeSplash, SoundId::AmbienceCave, SoundId::CaseClosed}) {
        CAPTURE(granadad::audio::soundIdName(id));
        CHECK(bank.variantCount(id) > 0U);
        CHECK(bank.tierUsed(id) >= 0);
    }
    // The menu beeps are the Little Robot tap now, on every checkout.
    CHECK(bank.tierRoot(SoundId::UiTick) == "lr");
    CHECK(bank.tierRoot(SoundId::UiConfirm) == "lr");
    CHECK(bank.tierRoot(SoundId::CoinGain) == "lr");
    CHECK(bank.tierRoot(SoundId::AmbienceCave) == "lr");
}

TEST_CASE("a tier whose tree is missing falls through to the next; no loadable tier is silence") {
    SoundMap map = oneEventMap(
        SoundId::UiTick, {SoundMapTier{"nowhere", {SoundMapFile{"Menu_Select_00.ogg", 0.0F}}},
                          SoundMapTier{"lr", {SoundMapFile{"Menu_Select_00.ogg", 0.0F}}}});
    {
        const SoundBank bank = SoundBank::loadFromMap(map, contentRoot());
        CHECK(bank.variantCount(SoundId::UiTick) == 1U);
        CHECK(bank.tierUsed(SoundId::UiTick) == 1);
        CHECK(bank.tierRoot(SoundId::UiTick) == "lr");
        CHECK(bank.mapMissingFiles() == 1U);
    }
    // Named with nothing loadable: silent on purpose, never a crash.
    map.events[granadad::audio::soundIndex(SoundId::UiTick)].tiers.pop_back();
    const SoundBank silent = SoundBank::loadFromMap(map, contentRoot());
    CHECK(silent.variantCount(SoundId::UiTick) == 0U);
    CHECK(silent.tierUsed(SoundId::UiTick) == -1);
    auto engine = AudioEngine::createNull(7, SoundBank::loadFromMap(map, contentRoot()));
    engine->playOneShot(SoundId::UiTick);
    CHECK(engine->mixer().activeVoices() == 0);
}

TEST_CASE("a malformed map is refused with a reason, and the bank falls back") {
    std::string why;
    CHECK_FALSE(granadad::audio::parseSoundMap("{", &why).has_value());
    CHECK_FALSE(why.empty());
    CHECK_FALSE(granadad::audio::parseSoundMap(
                    R"({"roots":{"lr":"audio/little-robot"},"events":{"Magicka":{}}})", &why)
                    .has_value());
    CHECK(why.find("Magicka") != std::string::npos);
    CHECK_FALSE(granadad::audio::parseSoundMap(
                    R"({"roots":{"lr":"a"},"events":{"UiTick":{"tiers":[{"root":"zz","files":["x.ogg"]}]}}})",
                    &why)
                    .has_value());
    CHECK_FALSE(granadad::audio::parseSoundMap(
                    R"({"roots":{"lr":"a"},"events":{"UiTick":{"pitch":[1.2,0.9]}}})", &why)
                    .has_value());
    CHECK_FALSE(granadad::audio::parseSoundMap(
                    R"({"roots":{"lr":"a"},"events":{"UiTick":{"with":["UiTick"]}}})", &why)
                    .has_value());
    // A content dir with no map boots the compiled manifest, never throws.
    const SoundBank bank = SoundBank::loadMapped(fs::path("granadad-no-such-dir"));
    CHECK_FALSE(bank.fromMap());
    CHECK_FALSE(bank.anyLoaded());
}

TEST_CASE("the per-event gain reaches the mix, and 'with' fires the companion") {
    const auto mapped = granadad::audio::parseSoundMap(R"({
        "roots": {"lr": "audio/little-robot"},
        "events": {
          "UiTick":    {"gain": 0.0, "tiers": [{"root": "lr", "files": ["Menu_Select_00.ogg"]}]},
          "UiConfirm": {"pitch": [0.9, 0.96], "volume": [0.8, 1.0], "with": ["CoinGain"],
                        "tiers": [{"root": "lr", "files": ["Menu_Select_00.ogg"]}]},
          "CoinGain":  {"tiers": [{"root": "lr", "files": ["Pickup_Gold_00.ogg", "Pickup_Gold_01.ogg"]}]}
        }})");
    REQUIRE(mapped.has_value());
    auto engine = AudioEngine::createNull(11, SoundBank::loadFromMap(*mapped, contentRoot()));
    std::vector<float> buf(2U * 2048U);
    // gain 0: the voice exists but says nothing.
    engine->playOneShot(SoundId::UiTick);
    engine->render(buf.data(), 2048);
    float peak = 0.0F;
    for (const float v : buf) {
        peak = std::max(peak, std::abs(v));
    }
    CHECK(peak < 1.0e-6F);
    // with: the confirm brings the coin along.
    CHECK(engine->lastVariant(SoundId::CoinGain) == -1);
    engine->playOneShot(SoundId::UiConfirm);
    CHECK(engine->lastVariant(SoundId::UiConfirm) == 0);
    CHECK(engine->lastVariant(SoundId::CoinGain) >= 0);
    engine->render(buf.data(), 2048);
    peak = 0.0F;
    for (const float v : buf) {
        peak = std::max(peak, std::abs(v));
    }
    CHECK(peak > 0.01F);
}

TEST_CASE("the outfall: a wet step is water, and the underground bed runs the cave loop") {
    CHECK(granadad::audio::bedHasLoop(BedId::Underground));
    CHECK(granadad::audio::bedLoopSound(BedId::Underground) == SoundId::AmbienceCave);
    auto engine = AudioEngine::createNull(13, SoundBank::synthetic());
    CHECK(engine->footstep(8 /* granite */, false, 0, /*wetGround=*/true));
    CHECK(engine->lastVariant(SoundId::FootstepWet) >= 0);
    CHECK(engine->lastVariant(SoundId::FootstepStone) == -1);
    engine->update(0.25F);
    engine->update(0.25F);  // past the walk cadence gate
    CHECK(engine->footstep(8, false, 0));
    CHECK(engine->lastVariant(SoundId::FootstepStone) >= 0);
    engine->startBed(BedId::Underground, 0.1F);
    CHECK(engine->currentBed() == BedId::Underground);
    CHECK(engine->mixer().activeVoices() >= 1);  // the loop voice
}

TEST_CASE("the hot swap: a new bank comes in on update, off the frame thread") {
    auto engine = AudioEngine::createNull(17, SoundBank::empty());
    CHECK(engine->bank().variantCount(SoundId::UiTick) == 0U);
    engine->startBed(BedId::Harbour, 0.1F);
    // The direct seam first.
    engine->replaceBank(SoundBank::synthetic());
    CHECK(engine->soundMapReloads() == 1U);
    CHECK(engine->bank().variantCount(SoundId::UiTick) == 2U);
    CHECK(engine->currentBed() == BedId::Harbour);  // the bed survives the swap
    // Then the watcher: a forced reload decodes the shipped map on its own
    // thread, and update() -- a try-lock -- adopts it.
    engine->watchSoundMap(contentRoot());
    engine->requestSoundMapReload();
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
    while (engine->soundMapReloads() < 2U && std::chrono::steady_clock::now() < deadline) {
        engine->update(0.016F);
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    CHECK(engine->soundMapReloads() == 2U);
    CHECK(engine->bank().fromMap());
    CHECK(engine->bank().tierRoot(SoundId::UiTick) == "lr");
}
