// Granadad: The Darkstreets — client entry point.
//
// Everything that draws lives in granadad-render, which knows nothing about
// SDL. This file is the window, the keyboard, the mouse and the fixed-timestep
// loop that turns wall-clock into a whole number of MOVEMENT STEPS — and
// nothing else. That split is what lets `--screenshot` work with no window at
// all, and it is why the docker gate can render a frame of the Docks on every
// build.
//
// 3D BUILD (2026-09-10). THE WINDOW IS RAYLIB'S NOW. granadad-render3d-rl
// owns the window, the GL context, the 3D pass and the composite; SDL stays
// for exactly two things it is still best at -- the audio device and the
// gamepad -- and is initialised with SDL_INIT_GAMEPAD alone, never VIDEO.
// The keyboard and the mouse come out of raylib in a neutral vocabulary (HID
// usage ids == SDL scancodes) and are pushed onto SDL's own event queue by
// VideoBridge below, so the five thousand lines of input routing under it
// -- the scancode table, route_menu_key, pressed()/released(), the pad
// parity, the virtual pad harness -- keep reading the SDL_Event they always
// read. See VideoBridge's header for what that buys and what it costs.
//
// Floats are legal in this file and its neighbours under src/client. They are
// not legal anywhere under src/sim.

#include <SDL3/SDL.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include "granadad/audio/backend_sdl.hpp"
#include "granadad/content/content_dir.hpp"
#include "granadad/content/world_reader.hpp"
#include "granadad/sim/compound.hpp"
#include "granadad/render/capture.hpp"
#include "granadad/render/case_watch.hpp"
#include "granadad/render/casebook_page.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/character_build.hpp"
#include "granadad/render/creation.hpp"
#include "granadad/render/demo.hpp"
#include "granadad/render/dialogue_view.hpp"
#include "granadad/render/framebuffer.hpp"
#include "granadad/render/keys_page.hpp"
#include "granadad/render/lighting.hpp"
#include "granadad/render/map_view.hpp"
#include "granadad/render/menu_view.hpp"
#include "granadad/render/panel.hpp"  // LAYOUT PASS (P15+): TEXT SIZE
#include "granadad/render/perf_log.hpp"  // PHASE 15+ (LANE P)
#include "granadad/render/playthrough.hpp"
#include "granadad/render/session.hpp"
#include "granadad/render/step_pump.hpp"
#include "granadad/render/scene_types.hpp"
#include "granadad/render/vertical.hpp"
#include "granadad/render/voxel_classify.hpp"
#include "granadad/render3d/backend.hpp"
#include "granadad/render3d/scene.hpp"
#include "granadad/render3d/actor_instances.hpp"
#include "granadad/render3d/ground_items.hpp"
#include "granadad/render3d/light_model.hpp"
#include "granadad/render3d/scene_rig.hpp"
#include "granadad/render3d/viewmodel.hpp"
#include "granadad/render3d/world_scene.hpp"
#include "granadad/sim/angle.hpp"
#include "granadad/sim/build_info.hpp"
#include "granadad/sim/chargen_raws.hpp"  // PHASE 15+ (Lane F): calling_word_for
#include "granadad/sim/docks.hpp"
#include "granadad/sim/dungeon.hpp"  // PHASE 15+ (A2): the perf fight drive
#include "granadad/sim/stealth.hpp"  // PHASE 15+ (A2): bearingTo
#include "granadad/sim/engine.hpp"
#include "granadad/sim/fixed.hpp"
#include "granadad/sim/player.hpp"
#include "granadad/sim/tavern.hpp"
#include "granadad/sim/tile_query.hpp"
#include "granadad/sim/ward_actors.hpp"

// PHASE 15+: THE FAST GPU, NOT THE BATTERY ONE -- lane H's exports and
// lane P's were the same two symbols; they live in gpu_preference.cpp now,
// linked into every windowed exe.

namespace {

namespace render = granadad::render;
namespace render3d = granadad::render3d;
namespace sim = granadad::sim;

/// 3D BUILD. Whether a shift key is held, kept by VideoBridge off the edges
/// raylib reports. It replaces SDL_GetModState(), which only ever knew the
/// answer while SDL owned the keyboard.
bool g_video_shift_held = false;

// COMBAT. The hard-swing hold threshold (sim, deterministic movement steps) and
// the tap/hold boundary the client's HoldToggle already uses are ONE number by
// design -- the whole game reads a single tap/hold line. The sim header cannot
// include render, so the two are tied here, at the one seam that includes both.
static_assert(sim::kHardSwingHoldSteps == render::HoldToggle::kTapSteps,
              "the hard-swing hold clock and the client tap/hold boundary must "
              "be the same number of steps");

void print_build_banner() {
    const sim::BuildInfo info = sim::build_info();
    std::printf("Granadad: The Darkstreets %.*s (%.*s) [%.*s, %.*s]\n",
                static_cast<int>(info.version.size()), info.version.data(),
                static_cast<int>(info.revision.size()), info.revision.data(),
                static_cast<int>(info.target.size()), info.target.data(),
                static_cast<int>(info.compiler.size()), info.compiler.data());
}

/// S7. The ward's own economy, printed. Two years of the compounds by default.
///
/// NO WINDOW, and it needs none: the compounds are simulation and the report is
/// text. It is the same call the build gate makes, so what a player reads here
/// and what the gate enforces cannot drift apart.
int run_ward(std::int64_t days) {
    const sim::WardSoakResult soak =
        sim::runWardSoak(days, granadad::content::contentDir(), 0x4752414E41444144ull);
    std::fputs(soak.report.c_str(), stdout);
    if (!soak.passed) {
        std::printf("\n  OUT OF BALANCE: %s\n", soak.problem.c_str());
        return 1;
    }
    std::printf("\n  the ward fed itself for %lld days.\n", static_cast<long long>(soak.days));
    return 0;
}

/// #80. THE DISTRICT'S ROLL, BROKEN OUT, AND WHO SLEEPS ON A ROOF.
///
/// NO WINDOW. The two things this round is judged on are population facts, not
/// pixels: how many bodies are homed on a deck (and of which trades), and
/// whether the mouse count actually moves when something eats one. A frame can
/// show you a figure on a roof; it cannot tell you that thirteen of them live
/// there and that the Skyrunners are among them.
///
/// `hours` is how long to run before printing, so the same command answers both
/// questions -- 0 for the bake, and long enough for a cat to get hungry for the
/// food chain.
int run_people(std::int32_t startHour, std::int64_t hours) {
    granadad::content::World world =
        granadad::content::loadWorldFile(granadad::content::bakedMap(sim::docks::kWorldName));
    const sim::TileQuery tiles(world);
    sim::PhasedEngine engine(0x4752414E41444144ull, world);
    auto owned = std::make_unique<sim::WardPopulation>(
        tiles, sim::hourOfDay(startHour), 0x4752414E41444144ull,
        granadad::content::contentDir());
    const sim::WardPopulation* people = owned.get();
    engine.register_system(std::move(owned));
    engine.boot();
    for (std::int64_t t = 0; t < hours * 3600; ++t) {
        engine.tick();
    }

    const sim::WardCensus roll = people->census();
    std::printf("the ward at %02d:00 after %lld hour(s)\n\n", people->secondOfDay() / 3600,
                static_cast<long long>(hours));
    std::printf("  roll %d  alive %d  people %d  beasts %d  starved %d\n", roll.total, roll.alive,
                roll.people, roll.beasts, roll.starved);
    std::printf("  at a post %d   at home %d   hungry %d\n\n", roll.atPost, roll.atHome,
                roll.hungry);

    std::printf("  %-12s %6s %6s\n", "trade", "roll", "roofed");
    for (std::size_t i = 0; i < sim::kWardTypeCount; ++i) {
        const sim::WardType type = static_cast<sim::WardType>(i);
        const std::string_view name = sim::wardTypeName(type);
        std::printf("  %-12.*s %6d %6d%s\n", static_cast<int>(name.size()), name.data(),
                    roll.byType[i], roll.roofHomedByType[i],
                    sim::wardTypeClimbs(type) ? "   (climbs)" : "");
    }
    std::printf("\n  ON THE ROOFS: %d beds on a deck, %d bodies standing on one right now.\n",
                roll.roofHomed, roll.onRoofNow);
    std::printf("  roof beds the bake refused as one-way: %d\n", people->roofHomesRefused());
    // AND WHERE THEY ARE, so a capture can be aimed at a hut rather than at a
    // guess. One line per deck cell, first occupant only.
    std::int32_t printed = 0;
    std::int32_t lastX = -1;
    std::int32_t lastY = -1;
    for (const sim::WardActor& actor : people->actors()) {
        if (!actor.homeOnTheRoof || printed >= 16) {
            continue;
        }
        if (actor.homeX == lastX && actor.homeY == lastY) {
            continue;
        }
        lastX = actor.homeX;
        lastY = actor.homeY;
        const std::string_view name = sim::wardTypeName(actor.type);
        std::printf("    bed (%3d,%3d,z%d)  %-10.*s  now at (%3d,%3d,z%d)\n", actor.homeX,
                    actor.homeY, actor.homeBand, static_cast<int>(name.size()), name.data(),
                    actor.x, actor.y, actor.band);
        ++printed;
    }
    std::printf("\n  THE FOOD CHAIN: %d of %d mice on the board, %lld caught, %lld chases "
                "abandoned as futile.\n",
                roll.preyUp, roll.prey, static_cast<long long>(people->catches()),
                static_cast<long long>(people->futileChases()));
    std::printf("\n  %s\n", people->reportLine().c_str());
    return 0;
}

// Exercises the deterministic primitives without touching SDL, so it can be run
// on a machine with no display. `granadad.exe --selftest` is the cheapest
// possible "did the cross-compile actually produce a working binary" check.
int run_selftest() {
    struct Case {
        const char* name;
        bool ok;
    };
    // Typed bounds, never the literals: `-2147483648` parses as unary minus on
    // a value too big for an int, so it is a long (or long long) and picks the
    // 64-bit wrap_* overload -- or, on a platform where long is 32 bits, is an
    // ambiguous call. See the same note in src/sim/fixed.cpp.
    constexpr std::int32_t kI32Min = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kI32Max = std::numeric_limits<std::int32_t>::max();

    const Case cases[] = {
        {"wrap_add overflow", sim::wrap_add(kI32Max, 1) == kI32Min},
        {"wrap_sub underflow", sim::wrap_sub(kI32Min, 1) == kI32Max},
        {"wrap_abs INT_MIN", sim::wrap_abs(kI32Min) == kI32Min},
        {"q16 identity", sim::q16_mul(sim::Q16_ONE, sim::Q16_ONE) == sim::Q16_ONE},
        {"floor_div negative", sim::floor_div(-1, 32) == -1},
        {"floor_mod negative", sim::floor_mod(-1, 32) == 31},
        {"north is -Y", sim::forward_y_q16(sim::kFacingNorth) == -sim::kTrigOne},
        {"east is +X", sim::forward_x_q16(sim::kFacingEast) == sim::kTrigOne},
        {"Q8 floors", sim::q8_tile(-1) == -1},
    };

    int failures = 0;
    for (const Case& c : cases) {
        if (!c.ok) {
            std::printf("  FAIL %s\n", c.name);
            ++failures;
        }
    }
    std::printf("selftest: %d case(s), %d failure(s)\n",
                static_cast<int>(sizeof(cases) / sizeof(cases[0])), failures);
    return failures == 0 ? 0 : 1;
}

// A SECOND, DELIBERATELY SEPARATE "no window" check -- `run_selftest()` above
// stays SDL-free on purpose (its own header says so: it has to run on a
// machine with no display), so a gamepad probe does not belong inside it.
// This one DOES touch SDL, because what it proves is what SDL's own gamepad
// subsystem sees, not sim-core's arithmetic -- but it still opens no window
// and no renderer, the same way `--ward`/`--people` open none: gamepad
// enumeration on Windows (XInput/DirectInput/HID) needs no surface at all.
//
// WHY THIS EXISTS. Before it, the only place this build ever reported a
// gamepad was `run_client()`'s own "connected" line -- reachable only by
// actually opening the real windowed game, which is exactly the kind of
// check `--selftest` exists to avoid needing. This gives a scriptable,
// CI-friendly answer to "does this binary, on this machine, right now, see
// any gamepad SDL can enumerate" -- 0 included, so a verifier can tell
// "checked, found none" apart from "never checked" without a human pressing
// a physical button. It is NOT a substitute for the real windowed client's
// own hot-plug handling (see the SDL_EVENT_GAMEPAD_ADDED/REMOVED cases in
// run_client()) and it does not claim Steam Input hardware-level proof --
// only that SDL's own enumeration ran and reports what it reports.
int run_gamepad_selftest() {
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        std::printf("gamepad-selftest: SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    std::printf("gamepad-selftest: gamepads detected=%d\n", count);
    if (ids != nullptr) {
        for (int i = 0; i < count; ++i) {
            const char* name = SDL_GetGamepadNameForID(ids[i]);
            std::printf("gamepad-selftest: [%d] %s\n", i, name != nullptr ? name : "(unnamed)");
        }
        SDL_free(ids);
    }
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    SDL_Quit();
    // ALWAYS ZERO. Finding no gamepad is not a failure of this binary -- it is
    // a true fact about the machine it ran on, exactly as legitimate an
    // answer as finding one. The only failure mode here is SDL itself
    // refusing to initialise, handled above.
    return 0;
}

// THE AUDIO WIRING PASS'S OWN SCRIPTABLE PROOF, run_gamepad_selftest's exact
// shape and for the exact reason it exists: before this, the only place the
// SDL audio backend ever opened was inside the real windowed game, which a
// headless verifier cannot run and nobody can HEAR from a script anyway. This
// opens the same engine run_client() opens (createSdlAudioEngine: real sound
// bank, real device attempt, silence-degrade contract), drives the same calls
// the session hooks make, and prints what happened -- so "the backend opens
// and the hooks have something real on the other end" is a stdout fact, not a
// claim about ears.
//
// ALWAYS ZERO for "no device": a machine without a sound card is a true fact
// about the machine, exactly as the gamepad probe's own note says of finding
// no pad. The only failure here is the engine failing to construct at all.
int run_audio_selftest() {
    const std::unique_ptr<granadad::audio::AudioEngine> audio =
        granadad::audio::createSdlAudioEngine();
    if (audio == nullptr) {
        std::printf("audio-selftest: engine allocation FAILED\n");
        return 1;
    }
    std::printf("audio-selftest: device %s\n",
                audio->deviceOpen() ? "open (48kHz float stereo)"
                                    : "absent -- engine in silent no-op mode");
    // The same calls the wired session makes, in miniature: a bed, a clock, a
    // footstep on the material-0 surface, one UI one-shot, and a second of
    // update()s for the crossfade and cadence clocks to move through.
    audio->setTimeOfDay(12 * 3600);
    audio->startBed(granadad::audio::BedId::Harbour);
    const bool stepped = audio->footstep(0, false, 0);
    audio->playOneShot(granadad::audio::SoundId::UiConfirm);
    for (int i = 0; i < 60; ++i) {
        audio->update(1.0F / 60.0F);
    }
    std::printf("audio-selftest: bed=%d footstep_sounded=%d\n",
                static_cast<int>(audio->currentBed()), stepped ? 1 : 0);
    // THE LOT PASS: the music director, driven the way run_client() drives
    // it -- the zone set, update() per frame -- until its exploration loop
    // actually starts, so "the real exe on this machine decoded the owner's
    // loop and put a stereo voice on Bus::Music" is a stdout fact. Bounded:
    // a checkout without content/art/lot/audio has no track to start and
    // says so, which is a fact about the checkout, not a failure.
    std::printf("audio-selftest: %s\n", audio->music().describe().c_str());
    std::printf("audio-selftest: bank LOT files=%zu (missing %zu), Kenney missing=%zu\n",
                audio->bank().lotFiles(), audio->bank().lotMissingFiles(),
                audio->bank().missingFiles());
    // PHASE 15+ (LANE S): the sound map the bank was built from.
    std::printf("audio-selftest: sound map %s, %zu files (%zu not on disk), UiTick from %s\n",
                audio->bank().fromMap() ? "loaded" : "ABSENT (compiled fallback)",
                audio->bank().mapFiles(), audio->bank().mapMissingFiles(),
                audio->bank().tierRoot(granadad::audio::SoundId::UiTick).empty()
                    ? "nothing"
                    : std::string(audio->bank().tierRoot(granadad::audio::SoundId::UiTick)).c_str());
    audio->music().setZone(granadad::audio::MusicZone::Docks);
    const auto t0 = std::chrono::steady_clock::now();
    int waitedMs = 0;
    while (audio->music().playing() == granadad::audio::TrackId::None &&
           waitedMs < 15000) {
        audio->update(1.0F / 60.0F);
        std::this_thread::sleep_for(std::chrono::milliseconds(16));
        waitedMs = static_cast<int>(
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - t0)
                .count());
    }
    const granadad::audio::TrackId playing = audio->music().playing();
    if (playing != granadad::audio::TrackId::None) {
        std::printf("audio-selftest: music exploration loop started: %s after %d ms "
                    "(voice %u on Bus::Music, tracks held=%d)\n",
                    std::string(granadad::audio::trackName(playing)).c_str(),
                    waitedMs, static_cast<unsigned>(audio->music().voice()),
                    audio->music().loadedTracks());
    } else {
        std::printf("audio-selftest: music: no track started in %d ms "
                    "(LOT audio absent, or the loader found no file)\n",
                    waitedMs);
    }
    return 0;
}

// ---------------------------------------------------------------------------
// command line
// ---------------------------------------------------------------------------

struct Options {
    render::SmokeRunConfig smoke;
    bool wantsSmoke = false;
    int windowScale = 2;
    /// PHASE 5. True by default: the 3D pass is lit per pixel (point lights, a
    /// sun and a moon from the clock, shadows, fog, the sky and water shaders,
    /// bloom). `--flat-light` draws the vertex-colour light this build had
    /// before the lighting phase, for a machine whose GPU cannot take the new
    /// passes and to photograph the difference.
    bool perPixelLight = true;
    /// PHASE 6, VERIFICATION ONLY: `--hands=fists|club|dagger|sword` puts that
    /// hand model in the hands of the capture (-1 = what the sim holds).
    /// PHASE 9: and cutlass|hatchet|mace|maul|boarding_axe.
    int handsKind = -1;
    /// PHASE 6, VERIFICATION ONLY: `--sheet=clips` or `--sheet=looks` stands a
    /// row of figures in front of the eye instead of the ward's people: one
    /// per animation clip, or one per kind of body each with its own look.
    /// PHASE 9: `--sheet=gear` ADDS the player's own figure in the Kit's
    /// worn gear, 2.5 tiles ahead and facing the eye, to the crowd.
    /// 0 = off, 1 = clips, 2 = looks, 3 = gear. Render-only.
    int sheet = 0;
    /// VERIFICATION ONLY: `--bench-frames=N` redraws the shutter's composed
    /// frame N more times after the PNG is written, vsync off, and prints the
    /// wall time per frame. The same scene every time -- nothing steps -- so
    /// the number is what that scene costs THIS machine's GPU, which is the
    /// one thing the Linux gate can never say (OBLIVION-PLAN 10.1 item 2).
    /// 0 = off. Reads nothing back into the session.
    int benchFrames = 0;
    /// PHASE 15+ LANE M: `--bench-redraw` asked every bench frame to redraw
    /// the session's own overlay (Session::drawFrame). Lane F made that the
    /// bench's only mode, so the flag is accepted and changes nothing.
    bool benchRedraw = false;
    // PHASE 15+ LANE H (begin): `--bench-hud` asked for the same redraw (the
    // HUD, the signs, the washes, as the live loop draws them); it's always
    // on now, so the flag is accepted and changes nothing -- HUD on vs
    // --nohud is still the HUD's whole per-frame price. `--hud-fade=off` pins
    // the vitals up. `--radial[=SLOT]` holds the quick wheel open at the
    // shutter, leaned toward SLOT (1-10).
    bool benchHud = false;
    // PHASE 15+ LANE H (end)
    // ---- PHASE 15+ (LANE P): THE PERF HOLD --------------------------------
    /// `--perf-log=FILE`: after the scripted line (and its shutter, if any),
    /// keep the session running LIVE through the backend -- the world steps
    /// at 60 Hz, the HUD and the 3D are drawn every frame, vsync off -- and
    /// write every frame's milliseconds, split by system, to FILE. Empty =
    /// off. `--perf-seconds=N` is the timed length (default 15), after one
    /// untimed second that pays the loads.
    std::filesystem::path perfLog;
    int perfSeconds = 15;
    // ---- PHASE 15+ (A2): what the hold DOES. `--perf-page=journal` opens the
    // Tab notes before the clock starts (a page over the live world).
    // `--perf-drive=walk` walks and turns the whole hold (the camera never
    // still); `--perf-drive=fight` faces the nearest foe under the ward,
    // guards on his tell and swings when he's open, and counts the blows
    // both ways into the log. Empty = the idle hold, as before.
    std::string perfPage;
    std::string perfDrive;
    // ---- end PHASE 15+ (LANE P) -------------------------------------------
    /// THE LOT PASS: --music-off. The MusicDirector loads and plays nothing;
    /// every other sound stays. Audio-side only, never in the settings file
    /// (a launch flag, like --nohud).
    bool musicOff = false;
    // ---- PHASE 15+ (LANE S): --fps-hold=N ---------------------------------
    /// The windowed game, timed: after two untimed seconds, N seconds of real
    /// frames (vsync as the player has it, audio live), then the min / avg
    /// fps is printed and the game quits. 0 = off.
    int fpsHold = 0;
    // ---- end PHASE 15+ (LANE S) -------------------------------------------
    /// Mouse look sensitivity, BAM per mouse count. Only used when NAMED: the
    /// settings file is the source of truth, and a command line that always
    /// overrode it would silently undo the options page on every launch.
    int sensitivity = 14;
    bool sensitivityGiven = false;
    /// --fov=, the same shape: the settings file's fov is the source of
    /// truth (the VIEW ANGLE slider saves it), and the command line only
    /// overrides it for one launch when it was actually given. It used to
    /// clobber the file's value with the default 90 on every launch.
    bool fovGiven = false;
    bool invertY = false;
    /// WEATHER. True when --weather=STATE named one. The client's default is
    /// LIVE weather (smoke.session.liveWeather, set in parse); a named state
    /// pins it. --demo and --case-watch keep the clear sky their committed
    /// frames were shot under unless a state was named.
    bool weatherGiven = false;
    /// Where the bindings live. Overridable so a capture, a case or a second
    /// player on the same machine can have their own.
    std::filesystem::path controlsFile;
    /// #80: capture the origin-select/customize flow with no window, the
    /// same shape --pause and --character already have. Off by default;
    /// creationStep is "origin" or "customize".
    bool wantsCreation = false;
    std::string creationStep = "origin";
    /// PHASE 15+ LANE C, VERIFICATION ONLY: `--creation-hold=SECONDS` opens
    /// the real window on the --creation= step, holds it that long after a
    /// one-second warm-up (vsync off) and prints the frame rate -- min and
    /// average -- and the CPU draw time. 0 = off.
    int creationHoldSeconds = 0;
    /// `--creation-hold-churn`: the hold recomposes, redraws and re-uploads
    /// the page EVERY frame -- the worst case, a held arrow key.
    bool creationHoldChurn = false;
    /// THE PARITY PASS, VERIFICATION ONLY. A comma-separated pad script -- see
    /// PadScript below. Empty means no virtual pad is attached at all and the
    /// windowed loop is byte-for-byte the shipped one.
    std::string padScript;
    /// The same, for the CHARACTER SCREEN -- the window a windowed launch opens
    /// first. Separate because they are separate windows with separate SDL
    /// lifetimes; see PadDriver.
    std::string padCreation;
    /// Where a pad script's `shot:NAME` beats land.
    std::filesystem::path padShotDir;
    /// --pad-saves=DIR, VERIFICATION ONLY. A pad drive saves and loads through
    /// the real menu, into DIR and nowhere else -- so a scripted run can prove
    /// new game, save, browse, load in one go. Off, a pad run never touches a
    /// save, as before.
    bool padSaves = false;
    /// THE DEMO. Plays the curated route in render/demo.hpp, unattended, at a
    /// fixed cadence, and closes itself when the route ends. `demoSection`
    /// empty starts at the top; naming one skips straight to it, which is how
    /// the route was iterated on without watching the whole thing each time.
    bool demo = false;
    std::string demoSection;
    /// Where `--demo-capture=DIR` writes the route's own frames. Empty takes
    /// no pictures and is the ordinary way to watch it.
    std::filesystem::path demoShotDir;
    /// CASE WATCH. Plays THE QUIET TENANT windowed at the demo's cadence --
    /// the recorded --case drive, replayed one step per rendered frame. See
    /// render/case_watch.hpp. Plain --case is untouched: this flag skips the
    /// creation window and the smoke path both, and runs the client loop with
    /// a CaseWatchDirector where --demo would put its DemoDirector.
    bool caseWatch = false;
    /// Where `--case-watch-capture=DIR` writes one PNG per landed beat.
    std::filesystem::path caseWatchShotDir;
    /// VERIFICATION ONLY. Where `--framedump=DIR` writes every presented frame
    /// of a --demo/--case-watch run, numbered f<NNNNN>.png by the frame loop's
    /// own counter. Empty dumps nothing and is the ordinary run. This exists
    /// because a transition seam -- a cut, a fade, a plate easing in -- is a
    /// claim about CONSECUTIVE frames, and the 40 ms cadence of a pad script's
    /// shot: beats can step right over a one-frame defect.
    std::filesystem::path frameDumpDir;
    /// PHASE 14. Where the save slots live -- `saves/` beside the exe unless
    /// `--save-dir=` moves it (the controls file's own rule).
    std::filesystem::path saveDir;
    /// PHASE 14. `--no-title` starts on the character screen the way every
    /// build before this one did. The title is a plain interactive start's
    /// only -- see titleAllowed().
    bool noTitle = false;
    /// PHASE 15 (Lane C): `--playthrough[=DIR]` plays creation -> ending with a
    /// mid-run reload, writing one PNG per beat when DIR is non-empty.
    bool playthrough = false;
    std::filesystem::path playthroughDir;
};

// ---------------------------------------------------------------------------
// the virtual pad
// ---------------------------------------------------------------------------
//
// WHY THIS EXISTS, AND WHAT IT IS NOT.
//
// scripts/drive-windowed.ps1 proves the keyboard and the mouse by pressing real
// keys through Win32 SendInput -- real scancodes, real relative motion, the same
// path a physical device goes down. There is no SendInput for a gamepad. A
// verifier with no controller plugged in therefore had NO way to photograph the
// pad driving anything, which is precisely how "the D-pad is bound to nothing"
// survived into a shipping build with a nav band on screen advertising it.
//
// SDL's own virtual joystick closes that. SDL_AttachVirtualJoystick creates a
// device SDL itself reports through SDL_EVENT_GAMEPAD_ADDED, opens as a real
// SDL_Gamepad, delivers as real SDL_EVENT_GAMEPAD_BUTTON_DOWN events, and
// answers SDL_GetGamepadAxis for. So the frame loop below is not stubbed, not
// branched and does not know this is happening: `pad`, `route_menu_key`,
// `key_of_pad_button`, the stick latch and the trigger edges are the SHIPPED
// code paths, exercised whole.
//
// WHAT IT DOES NOT PROVE: that a particular physical controller enumerates, or
// that Steam Input routes to it. Those need a hand on a real pad. This proves
// everything between SDL's gamepad layer and the screen, which is where all of
// this pass's defects were.

struct PadBeat {
    enum class Kind : std::uint8_t { Button, Stick, Wait, Shot } kind = Kind::Wait;
    SDL_GamepadButton button = SDL_GAMEPAD_BUTTON_INVALID;
    /// Stick beats: which axis, and which way past the deadzone.
    SDL_GamepadAxis axis = SDL_GAMEPAD_AXIS_LEFTX;
    Sint16 value = 0;
    /// Where the axis goes back to on the release beat. A stick rests at 0; a
    /// TRIGGER rests at the raw axis MINIMUM -- see kTriggerRest.
    Sint16 rest = 0;
    int millis = 0;
    std::string name;
};

/// THE RAW REST VALUE OF A VIRTUAL TRIGGER, AND WHY IT IS NOT ZERO. SDL maps a
/// joystick axis bound to a trigger from the axis's full signed range onto
/// the trigger's 0..32767, so a raw 0 reads back as a HALF-PULLED trigger
/// (about 16383 -- well past the shipped 12% deadzone). The virtual pad's
/// axes attach at raw 0, and its trigger beats used to release to 0: both
/// triggers therefore read PRESSED from the moment the pad attached, and a
/// trigger beat's "release" never crossed back under the threshold at all.
/// Under the old scheme (RT cast on its down edge, LT blocked while down)
/// nobody looked; under nine and the sticks RT is SWING -- a HELD button
/// whose release resolves the swing -- and the first LOWER HANDS capture
/// came back with the charge row still up two seconds after the pull. The
/// game's own trigger edge was right; the harness's idea of "at rest" was a
/// half-pull. Raw minimum is a trigger fully released.
constexpr Sint16 kTriggerRest = -32768;

/// Parses "back,wait:400,down,down,shot:pad-map,a" into beats. Unknown words are
/// reported and refuse the run rather than being skipped -- a capture that
/// quietly dropped the press it was taken to prove is worse than no capture.
[[nodiscard]] bool parse_pad_script(const std::string& text, std::vector<PadBeat>& out) {
    struct Named {
        const char* word;
        SDL_GamepadButton button;
    };
    static constexpr Named kButtons[] = {
        {"a", SDL_GAMEPAD_BUTTON_SOUTH},          {"b", SDL_GAMEPAD_BUTTON_EAST},
        {"x", SDL_GAMEPAD_BUTTON_WEST},           {"y", SDL_GAMEPAD_BUTTON_NORTH},
        {"back", SDL_GAMEPAD_BUTTON_BACK},        {"start", SDL_GAMEPAD_BUTTON_START},
        {"lb", SDL_GAMEPAD_BUTTON_LEFT_SHOULDER}, {"rb", SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
        {"up", SDL_GAMEPAD_BUTTON_DPAD_UP},       {"down", SDL_GAMEPAD_BUTTON_DPAD_DOWN},
        {"left", SDL_GAMEPAD_BUTTON_DPAD_LEFT},   {"right", SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
    };
    struct NamedStick {
        const char* word;
        SDL_GamepadAxis axis;
        Sint16 value;
        Sint16 rest;
    };
    // PAST kNavStickOn (18000) BY A MARGIN, so the latch in the frame loop is
    // being crossed and not grazed.
    static constexpr NamedStick kSticks[] = {
        {"lsup", SDL_GAMEPAD_AXIS_LEFTY, -28000, 0},
        {"lsdown", SDL_GAMEPAD_AXIS_LEFTY, 28000, 0},
        {"lsleft", SDL_GAMEPAD_AXIS_LEFTX, -28000, 0},
        {"lsright", SDL_GAMEPAD_AXIS_LEFTX, 28000, 0},
        // The right stick's vertical, the ward map's zoom (nine and the
        // sticks) -- the same latch the left stick's nav uses.
        {"rsup", SDL_GAMEPAD_AXIS_RIGHTY, -28000, 0},
        {"rsdown", SDL_GAMEPAD_AXIS_RIGHTY, 28000, 0},
        // THE TRIGGERS ARE AXES, NOT BUTTONS, and that is SDL's rule rather
        // than this harness's: S13's own note in the frame loop is that
        // SDL reports LT/RT through SDL_GAMEPAD_AXIS_*_TRIGGER and never as a
        // button, which is why the game synthesizes their press edges by
        // polling. So they are driven here the way the game reads them --
        // well past the shipped triggerDeadzonePercent, and back to rest on
        // the release beat, which is the release edge.
        // A trigger's rest is the raw minimum, not 0 -- see kTriggerRest.
        {"lt", SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 28000, kTriggerRest},
        {"rt", SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 28000, kTriggerRest},
    };

    std::size_t at = 0;
    while (at <= text.size()) {
        const std::size_t comma = text.find(',', at);
        const std::string word =
            text.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        at = comma == std::string::npos ? text.size() + 1 : comma + 1;
        if (word.empty()) {
            continue;
        }
        PadBeat beat;
        if (word.rfind("wait:", 0) == 0) {
            beat.kind = PadBeat::Kind::Wait;
            beat.millis = std::atoi(word.c_str() + 5);
            out.push_back(beat);
            continue;
        }
        if (word.rfind("shot:", 0) == 0) {
            beat.kind = PadBeat::Kind::Shot;
            beat.name = word.substr(5);
            out.push_back(beat);
            continue;
        }
        bool found = false;
        for (const Named& row : kButtons) {
            if (word == row.word) {
                beat.kind = PadBeat::Kind::Button;
                beat.button = row.button;
                out.push_back(beat);
                found = true;
                break;
            }
        }
        if (found) {
            continue;
        }
        for (const NamedStick& row : kSticks) {
            if (word == row.word) {
                beat.kind = PadBeat::Kind::Stick;
                beat.axis = row.axis;
                beat.value = row.value;
                beat.rest = row.rest;
                out.push_back(beat);
                found = true;
                break;
            }
        }
        if (!found) {
            std::printf("granadad: --padscript: unknown beat '%s'\n", word.c_str());
            (void)std::fflush(stdout);
            return false;
        }
    }
    return true;
}

/// The virtual device and the playhead over a script. ONE OF THESE PER WINDOW,
/// because a windowed launch opens two -- the character screen and then the
/// world -- and each runs its own SDL_Init/SDL_Quit pair, which a virtual
/// joystick cannot survive. Sharing the struct is what keeps the two capture
/// paths from being two different harnesses that could disagree.
struct PadDriver {
    std::vector<PadBeat> beats;
    SDL_Joystick* device = nullptr;
    SDL_JoystickID id = 0;
    std::filesystem::path shotDir;
    std::size_t at = 0;
    Uint64 until = 0;
    bool held = false;

    [[nodiscard]] bool live() const { return device != nullptr && !beats.empty(); }

    /// Attaches and returns true when `script` is non-empty and parsed.
    bool attach(const std::string& script, std::filesystem::path shots) {
        shotDir = std::move(shots);
        if (script.empty() || !parse_pad_script(script, beats)) {
            beats.clear();
            return false;
        }
        SDL_VirtualJoystickDesc desc{};
        desc.version = static_cast<Uint32>(sizeof(desc));
        desc.type = static_cast<Uint16>(SDL_JOYSTICK_TYPE_GAMEPAD);
        desc.naxes = static_cast<Uint16>(SDL_GAMEPAD_AXIS_COUNT);
        desc.nbuttons = static_cast<Uint16>(SDL_GAMEPAD_BUTTON_COUNT);
        // WITHOUT THE MASKS SDL BUILDS A MAPPING WITH NOTHING ON IT. They are
        // what tells the auto-generated gamepad mapping which of the declared
        // axes and buttons actually exist, and an empty mask is a pad that
        // enumerates, opens, and reports every button unpressed forever --
        // which would look exactly like the bug being tested for.
        desc.button_mask = (1U << SDL_GAMEPAD_BUTTON_COUNT) - 1U;
        desc.axis_mask = (1U << SDL_GAMEPAD_AXIS_COUNT) - 1U;
        desc.name = "Granadad Verification Pad";
        id = SDL_AttachVirtualJoystick(&desc);
        if (id == 0) {
            std::printf("granadad: --padscript: SDL_AttachVirtualJoystick failed: %s\n",
                        SDL_GetError());
            beats.clear();
            return false;
        }
        device = SDL_OpenJoystick(id);
        // THE TRIGGERS ATTACH RELEASED, not half-pulled -- see kTriggerRest.
        if (device != nullptr) {
            (void)SDL_SetJoystickVirtualAxis(device, static_cast<int>(SDL_GAMEPAD_AXIS_LEFT_TRIGGER),
                                             kTriggerRest);
            (void)SDL_SetJoystickVirtualAxis(
                device, static_cast<int>(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), kTriggerRest);
        }
        std::printf("granadad: --padscript: virtual pad attached, %d beats\n",
                    static_cast<int>(beats.size()));
        // FLUSHED, EVERY LINE. A harness whose progress is invisible until it
        // exits is a harness you cannot debug when it does not exit -- and
        // mingw's stdout to a pipe is fully buffered, so a run stopped on a
        // timeout handed back an EMPTY log however far it had actually got.
        (void)std::fflush(stdout);
        return device != nullptr;
    }

    /// A BUTTON EDGE, PUSHED ONTO SDL'S OWN EVENT QUEUE -- and this is the one
    /// place the harness is not the device.
    ///
    /// MEASURED, NOT ASSUMED: SDL 3.4.12's virtual joystick delivers AXES and
    /// does NOT deliver BUTTONS. With a 400 ms hold and a per-frame poll,
    /// SDL_SetJoystickVirtualButton returned true every time while
    /// SDL_GetGamepadButton stayed 0 and no SDL_EVENT_JOYSTICK_BUTTON_DOWN was
    /// ever queued -- while SDL_SetJoystickVirtualAxis on the same device, in
    /// the same frame, moved SDL_GetGamepadAxis to 28000 and arrived as a real
    /// SDL_EVENT_GAMEPAD_AXIS_MOTION. The generated mapping was correct and
    /// complete (`a:b0 ... dpdown:b12 ... lefty:a1`), so this is SDL's own
    /// device layer, not the mapping and not this file.
    ///
    /// WHAT THE PUSH THEREFORE PROVES, EXACTLY: everything from SDL's event
    /// queue onward -- key_of_pad_button, route_menu_key, every branch under
    /// it, the pages themselves. That is where every defect this pass fixed
    /// was. WHAT IT DOES NOT PROVE: SDL's own translation from a physical HID
    /// report into that event, which is SDL's job, is not code in this repo,
    /// and IS exercised end-to-end by the stick beats above -- the same device,
    /// the same open gamepad, the same frame loop.
    void pushButton(SDL_GamepadButton button, bool down) const {
        SDL_Event out{};
        out.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        out.gbutton.timestamp = SDL_GetTicksNS();
        out.gbutton.which = id;
        out.gbutton.button = static_cast<Uint8>(button);
        out.gbutton.down = down;
        (void)SDL_PushEvent(&out);
    }

    void detach() {
        if (device != nullptr) {
            SDL_CloseJoystick(device);
            device = nullptr;
        }
        if (id != 0) {
            (void)SDL_DetachVirtualJoystick(id);
            id = 0;
        }
    }

    /// One beat's worth of progress. CALLED AFTER THE PRESENT, so a `shot:`
    /// beat photographs the frame that has just been drawn -- every press
    /// before it accounted for, none after it -- and the next press is set on
    /// the device before the next poll reads it. A button is HELD for one
    /// advance and released on the next, which is what makes SDL emit a genuine
    /// DOWN and then a genuine UP.
    ///
    /// Returns false when the script has run out: the caller closes its window,
    /// so the harness terminates itself rather than needing a kill.
    bool advance(const render::Framebuffer& frame) {
        if (!live()) {
            return true;
        }
        const Uint64 now = SDL_GetTicks();
        if (now < until) {
            return true;
        }
        if (held) {
            // RELEASE. Both kinds return to rest through the same beat, so a
            // stick beat crosses the latch's lower threshold and re-arms it
            // exactly as a thumb coming off the stick does.
            const PadBeat& beat = beats[at];
            if (beat.kind == PadBeat::Kind::Button) {
                pushButton(beat.button, false);
            } else if (beat.kind == PadBeat::Kind::Stick) {
                (void)SDL_SetJoystickVirtualAxis(device, static_cast<int>(beat.axis), beat.rest);
            }
            held = false;
            ++at;
            until = now + 90;
            return true;
        }
        if (at >= beats.size()) {
            std::printf("granadad: --padscript: script complete\n");
            (void)std::fflush(stdout);
            return false;
        }
        const PadBeat& beat = beats[at];
        switch (beat.kind) {
            case PadBeat::Kind::Button:
                pushButton(beat.button, true);
                held = true;
                until = now + 90;
                break;
            case PadBeat::Kind::Stick:
                (void)SDL_SetJoystickVirtualAxis(device, static_cast<int>(beat.axis), beat.value);
                held = true;
                until = now + 90;
                break;
            case PadBeat::Kind::Wait:
                until = now + static_cast<Uint64>(std::max(beat.millis, 0));
                ++at;
                break;
            case PadBeat::Kind::Shot: {
                std::filesystem::path out =
                    shotDir.empty() ? std::filesystem::path(".") : shotDir;
                std::error_code ec;
                std::filesystem::create_directories(out, ec);
                out /= beat.name + ".png";
                // THE FRAMEBUFFER ITSELF, NOT THE WINDOW. The deliverable is
                // judged at the render size (640x360 by default), and upscaling
                // it first would hide exactly the thing the size is judged for.
                const bool ok = render::writePng(frame, out.string());
                std::printf("granadad: --padscript: %s %s\n", ok ? "wrote" : "FAILED to write",
                            out.string().c_str());
                (void)std::fflush(stdout);
                ++at;
                until = now + 40;
                break;
            }
        }
        return true;
    }
};

[[nodiscard]] bool starts_with(const char* text, const char* prefix, const char** rest) {
    const std::size_t length = std::strlen(prefix);
    if (std::strncmp(text, prefix, length) != 0) {
        return false;
    }
    *rest = text + length;
    return true;
}

void print_usage() {
    std::printf(
        "usage: granadad [options]\n"
        "  --smoke=N            run N movement steps, then capture and exit\n"
        "  --screenshot=PATH    write the captured frame as a PNG. Composited\n"
        "                       through the 3D backend: the shipped build opens\n"
        "                       a window for the shutter and closes it; the\n"
        "                       Linux build opens none (Mesa llvmpipe, no display\n"
        "                       server, no GPU)\n"
        "  --3d                 accepted and ignored: the Docks are always 3D\n"
        "                       geometry through the raylib backend, the terminal\n"
        "                       HUD composited over it\n"
        "  --width=N            internal render width  (default 640)\n"
        "  --height=N           internal render height (default 360)\n"
        "  --scale=N            window / capture upscale, nearest neighbor (default 2)\n"
        "  --time=HH            hour of the day, 0-23. The windowed game opens\n"
        "                       at 8, which is when the ward goes to work; a\n"
        "                       capture with no --time defaults to 20. A\n"
        "                       scripted line sets its own hour when this is not\n"
        "                       given -- --skyrun wants 22, when Finch is in\n"
        "                       the snug -- and never overrides one that is\n"
        "  --sheet=clips|looks|gear\n"
        "                       capture a row of figures in front of the eye: one per\n"
        "                       animation clip, or one per kind of body; gear adds\n"
        "                       your own figure, in what you wear, to the crowd\n"
        "  --sheet=cast|cast-far VERIFICATION ONLY: Brann, the smuggler, the Thin\n"
        "                       Fellow and Merle in a row, at 4 tiles or 10\n"
        "  --hands=KIND         capture with fists, club, dagger, sword, cutlass,\n"
        "                       hatchet, mace, maul or boarding_axe (or boardingaxe)\n"
        "                       in the hands\n"
        "  --creation-hold=S    VERIFICATION ONLY: hold the real window on the\n"
        "                       --creation= step for S seconds (vsync off) and print\n"
        "                       the min/avg frame rate. --creation-hold-churn\n"
        "                       redraws the page every frame (the worst case).\n"
        "  --bench-frames=N     VERIFICATION ONLY: after the --screenshot, draw the\n"
        "                       same frame N more times (vsync off) and print the\n"
        "                       milliseconds per frame and the frame rate\n"
        "  --bench-hud          accepted; every bench frame redraws the overlay\n"
        "                       (HUD, signs, washes) as the live loop does, and\n"
        "                       its share is printed -- pair with and without\n"
        "                       --nohud for the HUD's own price\n"
        "  --hud-fade=off       keep the health and wind bars up when calm\n"
        "  --radial[=SLOT]      VERIFICATION ONLY: hold the quick wheel open at\n"
        "                       the shutter, leaned toward SLOT (1-10)\n"
        "  --perf-log=FILE      VERIFICATION ONLY: after the line (and the\n"
        "                       shutter), hold the world LIVE through the window\n"
        "                       -- stepping at 60 Hz, HUD and 3D every frame,\n"
        "                       vsync off -- and write every frame's ms, split\n"
        "                       by system, to FILE; prints min / 1%% low / avg fps\n"
        "  --perf-seconds=N     the timed length of that hold (default 15), after\n"
        "                       one untimed second for the loads\n"
        "  --perf-page=journal  VERIFICATION ONLY: the hold runs with the Tab\n"
        "                       notes open over the world\n"
        "  --perf-drive=MODE    VERIFICATION ONLY: walk (walk and turn the whole\n"
        "                       hold) or fight (face the nearest foe, guard his\n"
        "                       tell, swing when he's open; blows counted)\n"
        "  --flat-light         the 3D world lit as it was before the lighting\n"
        "                       phase (vertex colour): no per-pixel lamps, shadows,\n"
        "                       sky shader or bloom\n"
        "  --weather=STATE      clear, overcast, fog or wind, pinned at full.\n"
        "                       Without it the sky is the LIVE weather for the\n"
        "                       seed, the day and the hour (fog off the water\n"
        "                       at dawn, dusk and night, a lid of cloud, a\n"
        "                       blow), easing in and out over the hours. The\n"
        "                       summary line prints weather=STATE N.NN either\n"
        "                       way. Render-only: the sim never reads it.\n"
        "                       --demo and --case-watch stay clear unless one\n"
        "                       is named.\n"
        "  --fov=DEG            horizontal field of view (default 90)\n"
        "  --spawn=X,Y,Z        spawn tile (default the authored Tarwalk spawn)\n"
        "  --yaw=DEG            spawn facing, 0 = north (default 0)\n"
        "  --pitch=DEG          spawn look pitch, positive up, clamped like the\n"
        "                       mouse (default 0): shoot down at a doorstep or\n"
        "                       up at a roof line without touching the mouse\n"
        "  --sensitivity=N      mouse look, BAM per count (default 14). The\n"
        "                       SETTINGS page (PAUSE) has a slider for this and\n"
        "                       it is what survives between runs -- this only\n"
        "                       overrides it for one launch\n"
        "  --invert-y           invert the look axis for one launch\n"
        "  --controls=PATH      bindings file (default granadad-controls.cfg\n"
        "                       beside the executable)\n"
        "  --clock=N            simulated seconds per real second (default 1)\n"
        "  --hold               do not walk during --smoke; let the world move\n"
        "  --talk               open a conversation before the shutter goes\n"
        "  --topic=N[,N...]     pick these topics once it is open (1-based, as\n"
        "                       the numbers printed beside them on screen)\n"
        "  --offer=N            name this number across a counter\n"
        "  --cursor=N           put the topic cursor on row N without picking\n"
        "                       it, so a frame can be taken OF a long label\n"
        "  --keys-row=N         open the CONTROLS page (implies --pause=controls)\n"
        "                       with its cursor on row N, so the converted\n"
        "                       master/detail layout can be photographed with\n"
        "                       a row other than its first one showing\n"
        "  --again              close the conversation and open it again\n"
        "  --save-dir=PATH      where the save slots live (default saves/ beside\n"
        "                       the exe: autosave.granasav, slot1..slot3,\n"
        "                       autosave-older.granasav)\n"
        "  --no-title           a windowed start skips the title and opens on the\n"
        "                       character screen\n"
        "  --title              capture the title page (one save on disk, so\n"
        "                       CONTINUE is live)\n"
        "  --save-list          capture pause -> SAVE, slot 1 full\n"
        "  --load-list          capture pause -> LOAD, slot 1 and the autosave full\n"
        "  --save-refused       capture pause -> SAVE refused over the hearing page\n"
        "  --save-roundtrip     save after the scripted line, load into a fresh\n"
        "                       session and shoot THAT one; the summary says if\n"
        "                       the hashes matched. Captures save into a temp\n"
        "                       folder (or --save-dir) with a fixed date stamp\n"
        "  --autosave-toast     trigger an autosave and shoot the AUTOSAVED toast\n"
        // PHASE 15 (Lane A): ending captures.
        "  --epilogue           capture the ending epilogue card\n"
        "  --credits[=N]        capture the ending credits card (N: which card,\n"
        "                       0-based)\n"
        // PHASE 15 (Lane R): Ring of Illusion guise capture.
        "  --guise=NAME         capture the Ring of Illusion (menu, dockhand, watchman, priest, shopkeeper)\n"
        "  --dungeon=BEAT       capture the Outfall Dungeon (entry, parlour, merle)\n"
        "  --hands-up           VERIFICATION ONLY: raise the hands before the\n"
        "                       shutter (the guard-up idle, no fight needed)\n"
        "  --playthrough[=DIR]  play creation -> reload -> dungeon -> ending (PNG per beat in DIR)\n"
        "  --pause[=WHERE]      open the pause menu before the shutter goes.\n"
        "                       WHERE is menu (freshly opened), controls\n"
        "                       (CONTROLS chosen, so the keys page is what\n"
        "                       gets photographed), settings (SETTINGS\n"
        "                       chosen, so the rebinding screen is what gets\n"
        "                       photographed) or armed (the cursor on QUIT\n"
        "                       with the first of its two presses in)\n"
        "  --character          open the tiled Menu, Character tile focused,\n"
        "                       before the shutter goes\n"
        "  --map                open the tiled Menu, Map tile focused,\n"
        "                       before the shutter goes\n"
        "  --map-overlay        open the WARD MAP (the full-screen district\n"
        "                       plan the M key opens) before the shutter\n"
        "                       goes, so it is photographable headless\n"
        "  --map-place=NAME     put the ward map's cursor on an authored\n"
        "                       place name (\"The Weighhouse\"). THE MAP\n"
        "                       PASS; implies --map-overlay\n"
        "  --map-tab=VIEW       overview, people, index or legend\n"
        "  --map-zoom=N         rungs in from the whole ward, 0..3\n"
        "  --map-walk=X,Y,B;..  walk these tiles on the body's own legs first\n"
        "  --map-view=local     open the map on the local view (or ward)\n"
        "  --map-local-zoom=N   local map rung, 0 (widest) up\n"
        "  --map-pan=DX,DY      pan presses on the local map\n"
        "  --passage=NAME       ask the ward map for PASSAGE to a stage\n"
        "  --passage-go         ...and pay the fare\n"
        "  --travel=NAME        press the ward map's TRAVEL verb on an\n"
        "                       authored place: the clock advances by the\n"
        "                       walk's real cost and the body arrives -- or\n"
        "                       the refusal is printed, in its exact words,\n"
        "                       in the summary's | travel segment\n"
        "  --case-lead=ID       THE CASEBOOK PASS: open the casebook page with\n"
        "                       its cursor on this casebook.json lead id\n"
        "                       (weighhouse-ledger)\n"
        "  --case-tab=VIEW      leads, case or cases (the CASES shelf)\n"
        "  --follow=ID          THE PULL PACK: open the casebook page, put the\n"
        "                       cursor on the lead by its casebook.json id and\n"
        "                       press FOLLOW (F), leaving the book up. Runs\n"
        "                       after the trail flags, so --trail=mission can\n"
        "                       have opened the lead first\n"
        "  --follow-end=street  ...then put the book down, so the shutter is the\n"
        "                       compass ribbon carrying the lead\n"
        "  --follow-walk=N      ...and walk N steps forward first, so the paces\n"
        "                       on the ribbon are a picture of movement\n"
        "  --case-route         press the casebook's commit verb, which routes\n"
        "                       the highlighted lead onto the ward map. The\n"
        "                       only headless path to a picture of the route\n"
        "  --face=NAME          VERIFICATION ONLY: turn the body toward an\n"
        "                       authored place (\"The Gilded Gull\") and leave\n"
        "                       it standing there with no page open, so the\n"
        "                       CROSSHAIR PROMPT can be photographed naming a\n"
        "                       door. Pair it with --spawn to choose where\n"
        "                       you are looking from\n"
        "  --threshold=WHERE    VERIFICATION ONLY: walk the body across one\n"
        "                       authored place boundary so the THRESHOLD\n"
        "                       PLATE is on the frame at the shutter. WHERE\n"
        "                       is saltgate (out of the Quayward's east gate\n"
        "                       onto Saltgate Rise, under the district gate\n"
        "                       frame), gull (in at the Gilded Gull's door),\n"
        "                       piers (north over the quay lip) or gallows\n"
        "                       (east off Gallows Row onto the Rise)\n"
        "  --threshold-end=HOW  where the camera is left: in (default, facing\n"
        "                       the way you walked) or back (turned round to\n"
        "                       look at the gate you came through)\n"
        "  --sprint=N           VERIFICATION ONLY: hold forward+sprint for N\n"
        "                       real steps before the shutter -- the fatigue\n"
        "                       bar's mid/empty states and the winded refusal\n"
        "  --punch              VERIFICATION ONLY: walk up to the nearest\n"
        "                       person, put them on the crosshair and tap\n"
        "                       the punch key until one lands, before the\n"
        "                       shutter goes\n"
        "  --charge=N           VERIFICATION ONLY: walk up to the nearest\n"
        "                       person as --punch does, press the attack\n"
        "                       key DOWN and hold it N steps without letting\n"
        "                       go, so the hard swing's wind-up (under the\n"
        "                       hold threshold) or the held hard tier (at or\n"
        "                       past it) is on the frame. Pair with\n"
        "                       --settle-steps=0 for an exact count\n"
        "  --block[=N]          VERIFICATION ONLY: pick that same fight, raise\n"
        "                       the guard, hold it until N blows are softened\n"
        "                       (default 1; 5 earns shieldwall's first level\n"
        "                       and the SHIELDWALL RISES TO 1 toast mid-fight)\n"
        "  --cast               VERIFICATION ONLY: press the cast key once\n"
        "                       (pair with --flame to have a spell to cast)\n"
        "  --held=ID[,ID]       VERIFICATION ONLY: equip each crafting by id\n"
        "                       and cast until its link opens, waiting out\n"
        "                       cooldowns -- photographs live holds with\n"
        "                       their clocks. Pair with --flame\n"
        "  --grimoire           VERIFICATION ONLY: open the Grimoire page (a\n"
        "                       page of NOTES, one bumper past the ward map)\n"
        "                       before the shutter goes; pair with --flame so\n"
        "                       the list has craftings on it\n"
        "  --wait               VERIFICATION ONLY: open the Wait page through\n"
        "                       the pause menu's own WAIT row before the\n"
        "                       shutter goes\n"
        "  --petition           VERIFICATION ONLY: find clergy standing on\n"
        "                       compound ground, read the roll for it and\n"
        "                       petition the vacant charge -- the leasehold\n"
        "                       line, end to end\n"
        "  --radiant[=END]      VERIFICATION ONLY: find the radiant board's\n"
        "                       own giver out in the ward, talk, and take the\n"
        "                       errand off them. END `offer` stops with the\n"
        "                       giver's row on the open list; `taken` (the\n"
        "                       default) presses it and checks the journal;\n"
        "                       `shelf` opens the casebook's CASES shelf on\n"
        "                       the errand's row (who, where, what it pays);\n"
        "                       `settled` takes a word errand, walks to the\n"
        "                       one it is for and passes it, and is paid;\n"
        "                       `ask` asks a stranger WHO NEEDS A HAND?\n"
        "  --tone=REGISTER      VERIFICATION ONLY: with --street or --talk,\n"
        "                       press the conversation's TONE row until it\n"
        "                       reads polite, normal or blunt\n"
        "  --shop[=END]         VERIFICATION ONLY: find Brann at his chandlery\n"
        "                       counter, SEE THE WARES and buy a lantern, then\n"
        "                       sell it back across Fenner's pawn. END is\n"
        "                       wares, bought (pair with --character to see\n"
        "                       it in the Kit), pawn or sold (the default)\n"
        "  --spell[=MODE]       VERIFICATION ONLY: Phase 11 simple-spell showcase.\n"
        "                       MODE is light, light-before, heal, bolt, calm, frenzy or all\n"
        "  --journal-index      VERIFICATION ONLY: Phase 13. Ask Maell and Venn\n"
        "                       about the Bloodletter (Venn turns down black\n"
        "                       ichor), then J and I: the journal index\n"
        "  --journal-entry=KEY  ...then walk the list to KEY (a topic id or a\n"
        "                       name, master-venn) and open it\n"
        "  --journal-search=TEXT ...then / and type TEXT, the line left open\n"
        "  --journal-talk=KEY   ...open KEY and press its way back: their page\n"
        "                       in reach, the ward map on where you met them\n"
        "                       out of it\n"
        "  --journal-away=KEY   ...walk out onto the street first, then the\n"
        "                       same: the ward map and its LAST MET banner\n"
        "  --journal-book       ...stop on the casebook page, its foot showing\n"
        "                       the INDEX key (the way in)\n"
        "  --quickbar           VERIFICATION ONLY: bind the first crafting to\n"
        "                       slot 3 through the Grimoire page, close it and\n"
        "                       press the number, so the bottom-centre strip\n"
        "                       and the CAST row are photographed agreeing\n"
        "  --padscript=BEATS    VERIFICATION ONLY: attach an SDL VIRTUAL\n"
        "                       GAMEPAD and play a comma-separated script of\n"
        "                       beats through it, so the pad's own code path\n"
        "                       can be photographed on a machine with no\n"
        "                       controller plugged in. Beats: a b x y back\n"
        "                       start lb rb up down left right (buttons),\n"
        "                       lsup lsdown lsleft lsright (a left-stick push\n"
        "                       past the deadzone and back), rsup rsdown (the\n"
        "                       right stick, the ward map's zoom), lt rt (the\n"
        "                       triggers, which SDL reports as axes and not\n"
        "                       as buttons), wait:MS, shot:NAME. An unknown\n"
        "                       beat REFUSES THE WHOLE SCRIPT rather than\n"
        "                       being skipped -- a capture that quietly\n"
        "                       dropped the press it was taken to prove is\n"
        "                       worse than no capture. Windowed runs only\n"
        "  --pad-saves=DIR      VERIFICATION ONLY: let a --padscript run save\n"
        "                       and load through the real menu, into DIR\n"
        "                       only. A pad run without it never saves\n"
        "  --padcreation=BEATS  the same, for the CHARACTER SCREEN -- the\n"
        "                       window a windowed launch opens first, and so\n"
        "                       the one a --padscript has to get past\n"
        "  --padshots=DIR       where a --padscript shot:NAME beat writes\n"
        "  --demo[=SECTION]     PLAY THE SCRIPTED DEMO: a curated route\n"
        "                       through the ward that runs itself, paced for\n"
        "                       a human eye, and ends on a card rather than\n"
        "                       dumping you mid-street. Deterministic: a fixed\n"
        "                       number of simulation steps per rendered frame,\n"
        "                       so demo frame N is the same picture on every\n"
        "                       machine. Drives the character screen too.\n"
        "                       SECTION skips into the route -- quay,\n"
        "                       saltgate, case, map, night, end\n"
        "  --demo-capture=DIR   the same route, writing a PNG of each of its\n"
        "                       named shots into DIR, so a trailer or a\n"
        "                       screenshot set falls out of the same run\n"
        "  --framedump=DIR      VERIFICATION ONLY: write EVERY presented frame\n"
        "                       into DIR as f<NNNNN>.png -- consecutive frames,\n"
        "                       so a transition (a cut, a fade, a plate easing\n"
        "                       in, a page opening) can be read frame by frame\n"
        "                       instead of argued about. Works in the ordinary\n"
        "                       windowed session as well as under --demo and\n"
        "                       --case-watch; keep the run short. The shot is\n"
        "                       the framebuffer after the overlays, exactly\n"
        "                       what the window presented\n"
        "  --creation[=STEP]    capture the character-creation flow with no\n"
        "                       window and no world. STEP is origin (default),\n"
        "                       name, osk, homeland, omen, calling (the roster),\n"
        "                       calling-own, custom, custom-mid (the builder\n"
        "                       mid-validation), custom-take, quiz, verdict,\n"
        "                       background, review, review-own, review-missing,\n"
        "                       devin or hesk (fixed sheets)\n"
        "  --settle             run to the AT-REST frame before the shutter\n"
        "                       (the default for a screenshot): ~4s of\n"
        "                       zero-input steps, past the page's open ease\n"
        "                       AND the tutor bands' page-open raise easing\n"
        "                       back down -- the frame the word budgets bind\n"
        "  --no-settle          capture the overlay's opening bump instead\n"
        "                       of its settled at-rest frame -- only useful\n"
        "                       for proving the transition itself does not\n"
        "                       flash on its first drawn frame\n"
        "  --settle-steps=N     run exactly N zero-input steps before the\n"
        "                       shutter instead of the at-rest default: 0\n"
        "                       photographs the raised state, a small N a\n"
        "                       mid-transition frame of the panel eases\n"
        "  --refocus=TILE       VERIFICATION ONLY: after --character/--map has\n"
        "                       been given --settle-steps to genuinely finish\n"
        "                       opening, switch the tiled Menu's focus to TILE\n"
        "                       (character, map, letters or journal) and run\n"
        "                       --refocus-steps more zero-input steps before\n"
        "                       the shutter -- a real step() gap between the\n"
        "                       two toggle*() calls that --character --map\n"
        "                       together could never give, so the Menu's own\n"
        "                       focus-swap crossfade can be photographed\n"
        "                       genuinely mid-transition\n"
        "  --refocus-steps=N    how many steps to run after --refocus switches\n"
        "                       focus, before the shutter (default 0, the very\n"
        "                       first frame of the swap). Ignored without\n"
        "                       --refocus\n"
        "  --tile-page=N        VERIFICATION ONLY: N presses of the 0/MORE key\n"
        "                       after the menu-opening flags, so a tile's\n"
        "                       second page (the character sheet's faction\n"
        "                       ladders live there) can be photographed\n"
        "  --street[=WHO]       stand next to somebody out in the WARD and talk\n"
        "                       to them. WHO is hand, watch, priest, disciple,\n"
        "                       keeper, fisher, sailor, carter, wastrel, urchin,\n"
        "                       thief, drover, cat or dog (default hand). The\n"
        "                       body is PLACED beside them -- the same landing\n"
        "                       --spawn makes -- and everything after that is\n"
        "                       the game: the real key, the real director and\n"
        "                       the owner's own tables\n"
        "  --streettopic=N      pick topic N of that conversation, 1-based, as\n"
        "                       the numbers printed beside them on screen\n"
        "  --flame[=WHERE]      run the Priest of the Flame line and capture it.\n"
        "                       WHERE is talk (the finished conversation), bench\n"
        "                       (the workshop standing open) or away (closed, so\n"
        "                       the HUD's own rung and objective are visible)\n"
        "  --roofs[=WHERE]      climb onto the Gilded Gull's roof and look down.\n"
        "                       WHERE is roof (on the lead), leap (across the\n"
        "                       alley) or street (the drop back down)\n"
        "  --skyrun[=WHERE]     play the Skyrunner line -- sign on, two purses, a\n"
        "                       box, the roof, the alley, the fence, a lean and a\n"
        "                       bale past the Watch. WHERE is talk or away\n"
        "  --watch-halt[=WHERE] draw steel in the Gull in Watchman Cull's sight\n"
        "                       and stand there: the halt, the arrest at reach,\n"
        "                       the street. WHERE is halt or street\n"
        "  --voice[=WHERE]      the street speaking without the talk key, stopped\n"
        "                       the step the row holds it. WHERE is pass (a body\n"
        "                       passing you on the Tarwalk), overheard (two bodies\n"
        "                       talking to each other), farewell (the goodbye on\n"
        "                       LEAVE), moved (the worded reaction to a reply),\n"
        "                       react (a witness to a tap in the Gull) or watch\n"
        "                       (Cull's readback as he closes after the halt)\n"
        "  --street-assault[=WHERE]\n"
        "                       stand in the crowd on the Tarwalk at 16:00.\n"
        "                       WHERE empty: raise steel, the street scatters\n"
        "                       (pair with --settle-steps=N, 0/180/360). blow: a\n"
        "                       fist lands on a docker. down: taps until he is on\n"
        "                       the floor. up: and six seconds on, back on his\n"
        "                       feet, bloodied, running. kill: steel, hard swings,\n"
        "                       a corpse and WANTED FOR BLOOD. hearing: the\n"
        "                       killing, then Cull at ten, the rope hearing page\n"
        "                       reading the street's own witness count. watch-halt:\n"
        "                       a fist within a watchman's sight, HALT on his own\n"
        "                       row. watch-sheathe: steel within his sight, SHEATHE\n"
        "                       IT. watch-offence: the same held past its grace\n"
        "  --court[=WHERE]      lift in Cull's sight until WANTED, be taken to the\n"
        "                       Mission's bench. WHERE is wanted, cull (his line, his\n"
        "                       hand on you), taken (the plate), page, paper, armed,\n"
        "                       plea, deny, hand (the Skyrunners' oath first), serve,\n"
        "                       bloodtag, ropepage, rope or newman (--flame first to\n"
        "                       have what you gave at the door weighed)\n"
        "  --pack[=WHERE]       play the pack: take the free bandages and loaves\n"
        "                       off the quay, lift the Gull's ale, bread, knife\n"
        "                       and coat (THEIRS) at four, open the Character\n"
        "                       tile on its PACK view, wear the coat and the\n"
        "                       knife, eat a loaf, fill the load. WHERE is take,\n"
        "                       theirs, list, use, ate, load or empty for the\n"
        "                       whole line\n"
        "  --gear[=WHERE]       play the gear: take a cap, a gambeson and a\n"
        "                       cutlass off their stands and wear them from the\n"
        "                       pack, read the maul's DR/DMG line, take up a\n"
        "                       buckler, then the maul that takes it off, swing\n"
        "                       at Ox from past a one-hander's reach and take\n"
        "                       his blow on the iron. WHERE is take, wear,\n"
        "                       compare, shield, twohand, reach, dr, or a\n"
        "                       loadout -- light, guard, heavy (worn, back on\n"
        "                       the spawn at 09:00) or gull (guard, in the\n"
        "                       Gull's taproom at 20:00)\n"
        "  --kit[=WHERE]        play the Kit: name and take the coil on the\n"
        "                       Tarwalk, lift the house's lantern, knife and\n"
        "                       coat (THEIRS) at four, open the Character tile\n"
        "                       on the carried rows, wear the coat and the\n"
        "                       knife, slot the knife, take Ox's blow on the\n"
        "                       coat, put him down and search him, load up to\n"
        "                       the budget, put the coil down and look at it.\n"
        "                       WHERE is take, theirs, sheet, equip, pack, slot,\n"
        "                       dr, search, load, drop or empty for the whole line\n"
        "  --rung=TRACK         raise a Legend rung on TRACK through the real\n"
        "                       verbs and stop on the plate, fully up. TRACK\n"
        "                       is wire (a guest's box cracked at two), roofs\n"
        "                       (the lead and the alley leapt), flame (the\n"
        "                       Mission's two leads read), trade (the ward's\n"
        "                       bounty paid) or law (the Watch stood drinks).\n"
        "                       Pair with --settle-steps=0 for the plate at\n"
        "                       its first held frame\n"
        "  --nemesis[=WHERE]    lose a fist fight to a named laborer three\n"
        "                       times and watch him rise: a rung, a guild\n"
        "                       with members in it, a permanent cut of the\n"
        "                       ward's prices and his name on the compound\n"
        "                       roll as a Den Duke. WHERE is talk, away or\n"
        "                       death (stop on the boards of the rematch, the\n"
        "                       death ceremony still playing over the revive)\n"
        "  --contract[=WHERE]   play the ward's own bounty -- take it off the\n"
        "                       Watch, get the Flame's mark, hunt the taproom\n"
        "                       and get paid. WHERE is talk, away or held\n"
        "                       (stop after the mark, the job still in hand)\n"
        "  --burgle[=WHERE]     rob the Gilded Gull at four in the morning --\n"
        "                       crouch, cross a dark taproom unseen, lift a\n"
        "                       purse, up the stair, wire into a guest's box\n"
        "                       and empty it. WHERE is box, lock (the wire in\n"
        "                       the next box), taproom or street\n"
        "  --case[=WHERE]       play THE QUIET TENANT end to end -- the\n"
        "                       courier's sheet, the Gull by day, the wait to\n"
        "                       the small hours, the box, the brawl, TAKE HIM\n"
        "                       UP and the Mission's back room. WHERE is\n"
        "                       sheet, gull, night, down, or empty for the\n"
        "                       whole errand delivered\n"
        "  --case-watch[=WHERE] WATCH the same errand: the identical --case\n"
        "                       drive, recorded and replayed in a window at\n"
        "                       the demo's own cadence -- one simulation step\n"
        "                       per rendered frame on the demo's frame\n"
        "                       deadline -- with captions, so a human can sit\n"
        "                       through what --case proves. Same route, same\n"
        "                       beats, same end state, about three minutes;\n"
        "                       the wait to two is a cut, the demo's own\n"
        "                       clock rule. ESC leaves. WHERE as --case\n"
        "  --case-watch-capture=DIR\n"
        "                       the same watch run, writing one PNG per\n"
        "                       landed beat into DIR\n"
        "  --world=NAME         baked world to load (default docks_surface)\n"
        "  --ward[=DAYS]        run the ward's compounds -- courtyard farms,\n"
        "                       ground rents, bonds and the priest's hearings\n"
        "                       -- for DAYS (default 730) and print what the\n"
        "                       land gave, what the mouths took and who went\n"
        "                       hungry. No window\n"
        "  --trail[=WHERE]      WALK THE BLOODLETTER TRAIL. The investigation\n"
        "                       the district is about: the body at the Mission,\n"
        "                       the erased line in the Weighhouse ledger, the\n"
        "                       grate corroded shut from OUTSIDE, and what is\n"
        "                       behind the doors of a warehouse that has been\n"
        "                       condemned for nine years. WHERE is notes (the\n"
        "                       casebook open), start (the opening page of a\n"
        "                       new game), mission, weighhouse, hold, letters\n"
        "                       (Maell's own letters, opened after his second\n"
        "                       lead is read), opened (THE CASEBOOK PASS: stop\n"
        "                       on the step the Weighhouse ledger opens three\n"
        "                       leads, so the lead-opened notice is on the\n"
        "                       frame), or keys (the in-game controls page)\n"
        "  --nohud              draw the world and NOTHING over it -- no HUD,\n"
        "                       no conversation surface, no build stamp. It is\n"
        "                       a ruler: capture a scene twice, once with it\n"
        "                       and once without, and every pixel that differs\n"
        "                       is interface. That is how the numbers in\n"
        "                       docs/HUD-REAL-ESTATE.md were measured\n"
        "  --people[=H[,N]]     print the district's roll: every trade, how\n"
        "                       many of each sleep on a ROOF DECK, who is up\n"
        "                       there right now, and how the food chain is\n"
        "                       doing (mice on the board, mice caught). H is\n"
        "                       the hour to bake at and N how many hours to\n"
        "                       run first -- a cat takes about five to get\n"
        "                       hungry enough to hunt. No window\n"
        "  --selftest           deterministic primitives only, no window\n"
        "  --gamepad-selftest   ask SDL what gamepads it sees, no window --\n"
        "                       prints the count (0 included) and every name,\n"
        "                       so a controller's presence can be proved from\n"
        "                       a script without a human pressing a button\n"
        "  --music-off          no music: the director loads and plays no\n"
        "                       track; footsteps, beds and combat stay\n"
        "  --fps-hold=N         VERIFICATION ONLY: the windowed game (or its\n"
        "                       --demo), after 2 untimed seconds, timed for N\n"
        "                       seconds; prints min / avg fps and quits\n"
        "  --audio-selftest     open the real SDL audio engine, no window --\n"
        "                       prints whether a device opened (no device is\n"
        "                       a fact, not a failure: the game runs silent)\n"
        "                       and drives the same bed/footstep/UI calls the\n"
        "                       game makes, so the sound path can be proved\n"
        "                       from a script without ears\n"
        "  --version            print the build banner and exit\n"
        "\n"
        "IN THE GAME: NINE VERBS AND THE STICKS. WASD moves and the mouse\n"
        "looks. MOUSE1 SWINGS (hands down, one press brings them up and\n"
        "hits whoever is in front of you; hold it to swing hard), MOUSE2\n"
        "GUARDS, C CASTS, E USES whatever is in reach, CTRL SNEAKS (hold\n"
        "or tap), SPACE JUMPS, SHIFT RUNS, J opens your NOTES (sheet,\n"
        "chart, letters, casebook, and past them the ward map and the\n"
        "grimoire on [ and ]), ESC PAUSES. M is the ward map's own key.\n"
        "On a pad: RT swings, LT guards, RB casts, A uses, B sneaks, Y\n"
        "jumps, the stick runs, D-pad up is NOTES, START pauses, SELECT\n"
        "waits, D-pad left/right step the quick bar. LB/RB page, LT/RT\n"
        "tab, B backs out of every page.\n"
        "\n"
        "WALK INTO A LEDGE TO CLIMB IT. There is no climb key to learn.\n"
        "The keys are IN the game (PAUSE, CONTROLS) and every one of them\n"
        "is rebindable; this page is a convenience and not the reference.\n");
}

[[nodiscard]] Options parse(int argc, char** argv, bool& stop, int& exitCode) {
    Options options;
    options.smoke.session.timeOfDay = 20 * 3600;
    // WEATHER: ON IN THE CLIENT, off in SessionConfig -- openingPage's own
    // pattern. The windowed game and every capture draw the live sky for
    // the seed, the day and the hour; --weather=STATE pins one instead.
    options.smoke.session.liveWeather = true;
    stop = false;
    exitCode = 0;

    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        const char* value = nullptr;
        if (std::strcmp(arg, "--ward") == 0) {
            stop = true;
            exitCode = run_ward(730);
            return options;
        }
        if (starts_with(arg, "--ward=", &value)) {
            stop = true;
            exitCode = run_ward(std::atoi(value));
            return options;
        }
        if (std::strcmp(arg, "--people") == 0) {
            stop = true;
            exitCode = run_people(8, 0);
            return options;
        }
        if (starts_with(arg, "--people=", &value)) {
            // HOUR,HOURS -- the clock to bake at, and how long to run before
            // printing. `--people=6,13` is the district at six in the morning
            // soaked until the evening, which is what it takes to see the food
            // chain move.
            int hour = 8;
            int hours = 0;
            if (std::sscanf(value, "%d,%d", &hour, &hours) < 1) {
                std::printf("granadad: --people wants HOUR[,HOURS]\n");
                stop = true;
                exitCode = 2;
                return options;
            }
            stop = true;
            exitCode = run_people(hour, hours);
            return options;
        }
        if (std::strcmp(arg, "--selftest") == 0) {
            stop = true;
            exitCode = run_selftest();
            return options;
        }
        if (std::strcmp(arg, "--gamepad-selftest") == 0) {
            stop = true;
            exitCode = run_gamepad_selftest();
            return options;
        }
        if (std::strcmp(arg, "--audio-selftest") == 0) {
            stop = true;
            exitCode = run_audio_selftest();
            return options;
        }
        if (std::strcmp(arg, "--version") == 0) {
            stop = true;
            return options;
        }
        if (std::strcmp(arg, "--help") == 0 || std::strcmp(arg, "-h") == 0) {
            print_usage();
            stop = true;
            return options;
        }
        if (starts_with(arg, "--smoke=", &value)) {
            options.smoke.steps = std::atoi(value);
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--screenshot=", &value)) {
            options.smoke.screenshot = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--width=", &value)) {
            options.smoke.session.width = std::max(64, std::atoi(value));
        } else if (starts_with(arg, "--height=", &value)) {
            options.smoke.session.height = std::max(64, std::atoi(value));
        } else if (starts_with(arg, "--scale=", &value)) {
            options.windowScale = std::clamp(std::atoi(value), 1, 8);
            options.smoke.captureScale = options.windowScale;
        } else if (starts_with(arg, "--time=", &value)) {
            options.smoke.session.timeOfDay = (std::atoi(value) % 24) * 3600;
            // Named, so a scripted line does not set its own clock over the
            // top of it. See render::scriptedStartHour.
            options.smoke.session.timeOfDayGiven = true;
        } else if (starts_with(arg, "--weather=", &value)) {
            // WEATHER: a named state pins the sky at full for the whole run,
            // deterministically -- a fog asked for is the same fog twice.
            render::WeatherKind kind = render::WeatherKind::Clear;
            if (!render::parseWeatherKind(value, kind)) {
                std::printf("granadad: --weather wants clear, overcast, fog or wind\n");
                stop = true;
                exitCode = 2;
                return options;
            }
            options.smoke.session.liveWeather = false;
            options.smoke.session.weather = kind;
            options.weatherGiven = true;
        } else if (starts_with(arg, "--fov=", &value)) {
            options.smoke.session.fovDegrees = std::clamp(std::atoi(value), 40, 130);
            options.fovGiven = true;
        } else if (starts_with(arg, "--yaw=", &value)) {
            options.smoke.session.spawnYaw = sim::angle_from_degrees(std::atoi(value));
            options.smoke.session.spawnYawGiven = true;
        } else if (starts_with(arg, "--pitch=", &value)) {
            options.smoke.session.spawnPitch = sim::angle_from_degrees(std::atoi(value));
            options.smoke.session.spawnPitchGiven = true;
        } else if (starts_with(arg, "--sensitivity=", &value)) {
            options.sensitivity =
                std::clamp(std::atoi(value), render::kMinSensitivity, render::kMaxSensitivity);
            options.sensitivityGiven = true;
        } else if (std::strcmp(arg, "--invert-y") == 0) {
            options.invertY = true;
        } else if (std::strcmp(arg, "--3d") == 0) {
            // Accepted and ignored: the 3D world is the only world there is
            // (phase 7 retired the software one, with its `--2d`), and a
            // command line written before that still parses.
        } else if (std::strcmp(arg, "--flat-light") == 0) {
            options.perPixelLight = false;
        } else if (starts_with(arg, "--sheet=", &value)) {
            options.sheet = std::strcmp(value, "clips") == 0   ? 1
                            : std::strcmp(value, "looks") == 0 ? 2
                            : std::strcmp(value, "gear") == 0  ? 3
                            // R3-BODIES: the story's men in a row, near and at 10 m.
                            : std::strcmp(value, "cast") == 0     ? 4
                            : std::strcmp(value, "cast-far") == 0 ? 5
                            : std::strcmp(value, "cast-gull") == 0 ? 6  // CLIMAX (V5)
                            : std::strcmp(value, "cast-gull-house") == 0 ? 7
                            : std::strcmp(value, "cast-gull-room") == 0  ? 8
                                                                  : 0;
            // PHASE 9: looking at your own figure is not aiming at anybody;
            // the crosshair offers no verb under --sheet=gear, and the
            // street's voice band is held -- set after the parse, for a
            // headless capture only (render::applyCaptureStaging).
        } else if (std::strcmp(arg, "--bench-redraw") == 0) {
            options.benchRedraw = true;  // PHASE 15+ LANE M
        } else if (starts_with(arg, "--bench-frames=", &value)) {
            options.benchFrames = std::max(0, std::atoi(value));
        // PHASE 15+ LANE H (begin)
        } else if (std::strcmp(arg, "--bench-hud") == 0) {
            options.benchHud = true;
        } else if (std::strcmp(arg, "--hud-fade=off") == 0) {
            options.smoke.session.hudAutoFade = false;
        } else if (std::strcmp(arg, "--radial") == 0) {
            options.smoke.radialSlot = -1;
        } else if (starts_with(arg, "--radial=", &value)) {
            options.smoke.radialSlot = std::clamp(std::atoi(value), 1, 10);
        // PHASE 15+ LANE H (end)
        // PHASE 15+ (LANE P): the timed live hold.
        } else if (starts_with(arg, "--perf-log=", &value)) {
            options.perfLog = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--perf-seconds=", &value)) {
            options.perfSeconds = std::clamp(std::atoi(value), 1, 600);
        // PHASE 15+ (A2): the hold's page and drive.
        } else if (starts_with(arg, "--perf-page=", &value)) {
            options.perfPage = value;
        } else if (starts_with(arg, "--perf-drive=", &value)) {
            options.perfDrive = value;
        } else if (starts_with(arg, "--hands=", &value)) {
            // The hand models' own names (viewmodelKindName), so a kind
            // appended to the table is a name here the same day.
            // PHASE 9 ROUND 3: "boardingaxe" is the same hand as
            // "boarding_axe" -- the critics typed it both ways.
            options.handsKind = render3d::viewmodelKindFromName(
                std::strcmp(value, "boardingaxe") == 0 ? "boarding_axe" : value);
        } else if (starts_with(arg, "--controls=", &value)) {
            options.controlsFile = value;
        } else if (starts_with(arg, "--clock=", &value)) {
            options.smoke.session.clockScale = std::clamp(std::atoi(value), 1, 3600);
        } else if (std::strcmp(arg, "--hold") == 0) {
            options.smoke.walk = false;
        } else if (std::strcmp(arg, "--music-off") == 0) {
            options.musicOff = true;
        } else if (starts_with(arg, "--fps-hold=", &value)) {  // PHASE 15+ (LANE S)
            options.fpsHold = std::clamp(std::atoi(value), 1, 600);
        } else if (std::strcmp(arg, "--nohud") == 0) {
            options.smoke.session.hud = false;
            options.smoke.stamp = false;
        } else if (std::strcmp(arg, "--talk") == 0) {
            options.smoke.talk = true;
        } else if (std::strcmp(arg, "--again") == 0) {
            options.smoke.talk = true;
            options.smoke.again = true;
        } else if (starts_with(arg, "--save-dir=", &value)) {
            // PHASE 14. The save folder, moved. Also where a capture's own
            // saves go when it names one (it uses a temp folder otherwise).
            options.saveDir = value;
            options.smoke.saveDir = value;
        } else if (std::strcmp(arg, "--no-title") == 0) {
            options.noTitle = true;
        } else if (std::strcmp(arg, "--title") == 0) {
            // PHASE 14 captures. See SmokeRunConfig::savePage.
            options.smoke.savePage = "title";
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--save-list") == 0) {
            options.smoke.savePage = "save-list";
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--load-list") == 0) {
            options.smoke.savePage = "load-list";
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--save-refused") == 0) {
            // The hearing page is what refuses it: the capture asks for the
            // page unless the line already named one.
            options.smoke.savePage = "refused";
            options.smoke.court = true;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--save-roundtrip") == 0) {
            options.smoke.saveRoundtrip = true;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--autosave-toast") == 0) {
            options.smoke.savePage = "autosave-toast";
            options.wantsSmoke = true;
        // PHASE 15 (Lane A): ending captures.
        } else if (std::strcmp(arg, "--epilogue") == 0) {
            options.smoke.savePage = "epilogue";
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--credits") == 0) {
            options.smoke.savePage = "credits";
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--credits=", &value)) {  // PHASE 15+ (LANE S)
            options.smoke.savePage = "credits";
            options.smoke.creditsPage = std::clamp(std::atoi(value), 0, 32);
            options.wantsSmoke = true;
        // ==== PHASE 15+ LANE F: the front door's frames. See
        // SmokeRunConfig::front. ====
        } else if (starts_with(arg, "--front=", &value)) {
            options.smoke.front = value;
            options.wantsSmoke = true;
        // ==== end PHASE 15+ LANE F ====
        // PHASE 15 (Lane R): Ring of Illusion guise capture.
        } else if (starts_with(arg, "--guise=", &value)) {
            options.smoke.guiseCapture = value;
            options.wantsSmoke = true;
        // --- R3-BODIES: the guard-up idle, for a frame ---------------------
        } else if (std::strcmp(arg, "--hands-up") == 0) {
            options.smoke.raiseHands = true;
            options.wantsSmoke = true;
        // --- end R3-BODIES ---------------------------------------------------
        // PHASE 15 (Lane D): Outfall Dungeon capture.
        } else if (starts_with(arg, "--dungeon=", &value)) {
            // R3-STAGE: "grate" is the quay's end of it, up top.
            if (std::strcmp(value, "grate") != 0) {
                options.smoke.session.world = "outfall_dungeon";
            }
            options.smoke.dungeonCapture = value;
            options.wantsSmoke = true;
        // PHASE 15 (Lane C): Full end-to-end playthrough with optional beat PNG dir.
        } else if (std::strcmp(arg, "--playthrough") == 0) {
            options.playthrough = true;
        } else if (starts_with(arg, "--playthrough=", &value)) {
            options.playthrough = true;
            options.playthroughDir = value;
        } else if (std::strcmp(arg, "--pause") == 0) {
            options.smoke.pause = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--pause=", &value)) {
            options.smoke.pause = true;
            options.smoke.pauseEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--character") == 0) {
            options.smoke.character = true;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--map") == 0) {
            options.smoke.map = true;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--map-overlay") == 0) {
            // CORE ACTION #13. See SmokeRunConfig::mapOverlay's own header.
            options.smoke.mapOverlay = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--map-place=", &value)) {
            // THE MAP PASS. See SmokeRunConfig::mapPlace's own header for why
            // the page's cursor needs a capture path of its own.
            options.smoke.mapPlace = value;
            options.smoke.mapOverlay = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--map-tab=", &value)) {
            options.smoke.mapTab = value;
            options.smoke.mapOverlay = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--case-lead=", &value)) {
            // THE CASEBOOK PASS. See SmokeRunConfig::caseLead's own header: the
            // book is a composed page with a cursor now, and a capture needs a
            // way to put that cursor somewhere on purpose.
            options.smoke.caseLead = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--case-tab=", &value)) {
            // THE PULL PACK: `cases` is the third view, the shelf.
            options.smoke.caseTab = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--case-route") == 0) {
            options.smoke.caseRoute = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--map-zoom=", &value)) {
            options.smoke.mapZoom = std::atoi(value);
            options.smoke.mapOverlay = true;
            options.wantsSmoke = true;
        // ===== PHASE 15+ LANE M: the map screen and paid passage =====
        } else if (starts_with(arg, "--map-walk=", &value)) {
            options.smoke.mapWalk = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--map-view=", &value)) {
            options.smoke.mapView = value;
            options.smoke.mapOverlay = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--map-local-zoom=", &value)) {
            options.smoke.mapLocalZoom = std::atoi(value);
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--map-pan=", &value)) {
            options.smoke.mapPanX = std::atoi(value);
            const char* comma = std::strchr(value, ',');
            options.smoke.mapPanY = comma != nullptr ? std::atoi(comma + 1) : 0;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--passage=", &value)) {
            options.smoke.passageTo = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--passage-go") == 0) {
            options.smoke.passageGo = true;
            options.wantsSmoke = true;
        // ===== END PHASE 15+ LANE M =====
        } else if (starts_with(arg, "--travel=", &value)) {
            // FAST TRAVEL (TRAVEL lane). See SmokeRunConfig::travelTo: the
            // ward map's TRAVEL verb pressed on an authored place, the
            // summary's own `| travel` segment carrying the whole claim.
            options.smoke.travelTo = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--face=", &value)) {
            // THE CROSSHAIR PASS. See SmokeRunConfig::face's own header: the
            // aim prompt names a door only when a door is under the reticle,
            // and "under the reticle" is a yaw with no key that sets it.
            options.smoke.face = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--threshold=", &value)) {
            // DISTRICT PHASE D. VERIFICATION ONLY. See
            // SmokeRunConfig::threshold's own header -- the plate is up for
            // two seconds after a crossing and for no other reason, so
            // without this there is no headless path to a picture of it.
            options.smoke.threshold = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--threshold-end=", &value)) {
            // Only read when --threshold is also given.
            options.smoke.thresholdEnd = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--sprint=", &value)) {
            // VERIFICATION ONLY. See SmokeRunConfig::sprintSteps's own header.
            options.smoke.sprintSteps = std::max(0, std::atoi(value));
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--punch") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::punch's own header.
            options.smoke.punch = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--charge=", &value)) {
            // VERIFICATION ONLY. See SmokeRunConfig::chargeSteps' own header.
            options.smoke.chargeSteps = std::max(0, std::atoi(value));
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--block") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::block's own header.
            options.smoke.block = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--block=", &value)) {
            // THE PULL PACK. See SmokeRunConfig::blockBlows' own header.
            options.smoke.block = true;
            options.smoke.blockBlows = std::max(1, std::atoi(value));
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--follow=", &value)) {
            // THE PULL PACK. See SmokeRunConfig::follow's own header.
            options.smoke.follow = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--follow-end=", &value)) {
            options.smoke.followEnd = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--follow-walk=", &value)) {
            options.smoke.followWalk = std::max(0, std::atoi(value));
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--cast") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::cast's own header.
            options.smoke.cast = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--held=", &value)) {
            // VERIFICATION ONLY. See SmokeRunConfig::heldSpells's own header.
            options.smoke.heldSpells = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--grimoire") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::grimoire's own header.
            options.smoke.grimoire = true;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--wait") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::wait's own header.
            options.smoke.wait = true;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--petition") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::petition's own header.
            options.smoke.petition = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--tone=", &value)) {
            // VERIFICATION ONLY. See SmokeRunConfig::tone.
            options.smoke.tone = value;
        } else if (std::strcmp(arg, "--shop") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::shop.
            options.smoke.shop = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--shop=", &value)) {
            options.smoke.shop = true;
            options.smoke.shopEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--dialogue-page") == 0) {
            options.smoke.dialoguePage = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--dialogue-page=", &value)) {
            const std::string_view mode(value);
            if (mode != "keywords" && mode != "person-a" && mode != "person-b" &&
                mode != "deflection" && mode != "scrolled" && mode != "drive-kb" &&
                mode != "drive-pad") {
                std::printf(
                    "granadad: --dialogue-page: unknown mode '%s' "
                    "(expected keywords, person-a, person-b, deflection, scrolled, drive-kb, or "
                    "drive-pad)\n",
                    value);
                print_usage();
                stop = true;
                exitCode = 2;
                return options;
            }
            options.smoke.dialoguePage = true;
            options.smoke.dialoguePageMode = std::string(mode);
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--journal-index") == 0 ||
                   std::strcmp(arg, "--journal-book") == 0) {
            // PHASE 13. VERIFICATION ONLY. See SmokeRunConfig::journal.
            options.smoke.journal = true;
            options.smoke.journalMode = std::strcmp(arg, "--journal-book") == 0 ? "book" : "index";
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--journal-entry=", &value) ||
                   starts_with(arg, "--journal-search=", &value) ||
                   starts_with(arg, "--journal-talk=", &value) ||
                   starts_with(arg, "--journal-away=", &value)) {
            const std::string_view flag(arg);
            const char* mode = flag.rfind("--journal-entry=", 0) == 0    ? "entry"
                               : flag.rfind("--journal-search=", 0) == 0 ? "search"
                               : flag.rfind("--journal-talk=", 0) == 0   ? "talk"
                                                                          : "away";
            bool clean = value != nullptr && value[0] != '\0';
            for (const char* c = value; clean && *c != '\0'; ++c) {
                const bool letter = (*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z');
                const bool digit = *c >= '0' && *c <= '9';
                clean = letter || digit || *c == '-' || *c == ' ' || *c == '\'' || *c == '@';
            }
            if (!clean) {
                std::printf("granadad: %s wants letters, digits, '-' or spaces\n", arg);
                print_usage();
                stop = true;
                exitCode = 2;
                return options;
            }
            options.smoke.journal = true;
            options.smoke.journalMode = mode;
            options.smoke.journalArg = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--spell") == 0) {
            options.smoke.spell = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--spell=", &value)) {
            const std::string_view mode(value);
            if (mode != "light" && mode != "light-before" && mode != "heal" && mode != "bolt" &&
                mode != "calm" && mode != "frenzy" && mode != "all") {
                std::printf(
                    "granadad: --spell: unknown mode '%s' "
                    "(expected light, light-before, heal, bolt, calm, frenzy, or all)\n",
                    value);
                print_usage();
                stop = true;
                exitCode = 2;
                return options;
            }
            options.smoke.spell = true;
            options.smoke.spellMode = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--radiant") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::radiant's own header.
            options.smoke.radiant = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--radiant=", &value)) {
            // `--radiant=offer` stops with the giver's row on the open list,
            // the same NAME=END spelling --flame/--contract/--roofs use.
            options.smoke.radiant = true;
            options.smoke.radiantEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--quickbar") == 0) {
            // VERIFICATION ONLY. See SmokeRunConfig::quickbar's own header.
            options.smoke.quickbar = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--padscript=", &value)) {
            // THE PARITY PASS, VERIFICATION ONLY -- see PadScript's header. It
            // does nothing at all outside the windowed loop.
            options.padScript = value;
        } else if (starts_with(arg, "--padcreation=", &value)) {
            options.padCreation = value;
        } else if (starts_with(arg, "--padshots=", &value)) {
            options.padShotDir = value;
        } else if (starts_with(arg, "--pad-saves=", &value)) {
            // VERIFICATION ONLY. The folder is required: a pad drive must
            // never write into the player's own saves beside the exe.
            if (*value == '\0') {
                std::printf("granadad: --pad-saves= needs a folder\n");
                stop = true;
                exitCode = 2;
                return options;
            }
            options.padSaves = true;
            options.saveDir = value;
            options.smoke.saveDir = value;
        } else if (std::strcmp(arg, "--demo") == 0) {
            options.demo = true;
        } else if (starts_with(arg, "--demo=", &value)) {
            options.demo = true;
            options.demoSection = value;
        } else if (starts_with(arg, "--framedump=", &value)) {
            options.frameDumpDir = value;
        } else if (starts_with(arg, "--demo-capture=", &value)) {
            options.demo = true;
            options.demoShotDir = value;
        } else if (std::strcmp(arg, "--creation") == 0) {
            options.wantsCreation = true;
        } else if (starts_with(arg, "--creation=", &value)) {
            options.wantsCreation = true;
            options.creationStep = value;
        } else if (starts_with(arg, "--creation-hold=", &value)) {
            // PHASE 15+ LANE C.
            options.creationHoldSeconds = std::max(0, std::atoi(value));
        } else if (std::strcmp(arg, "--creation-hold-churn") == 0) {
            options.creationHoldChurn = true;  // PHASE 15+ LANE C
        } else if (std::strcmp(arg, "--settle") == 0) {
            options.smoke.settle = true;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--no-settle") == 0) {
            // SmokeRunConfig::settle now defaults to true -- see its own
            // header. This is the escape hatch for the one caller that
            // deliberately wants the opening bump captured instead.
            options.smoke.settle = false;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--settle-steps=", &value)) {
            // VERIFICATION ONLY. See SmokeRunConfig::settleSteps's own
            // header -- a mid-transition frame for the panel-geometry and
            // menu-focus eases, neither of which `--settle`/`--no-settle`
            // alone can photograph.
            options.smoke.settleSteps = std::max(0, std::atoi(value));
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--refocus=", &value)) {
            // PLANNING SPRINT (item #1). VERIFICATION ONLY. See
            // SmokeRunConfig::refocus's own header -- the CLI mechanism a
            // real step() gap between two toggle*() calls needed, so the
            // Menu's focus-swap crossfade can be photographed mid-transition
            // and not just proven correct in an isolated test.
            options.smoke.refocus = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--refocus-steps=", &value)) {
            // VERIFICATION ONLY. See SmokeRunConfig::refocusSteps's own
            // header. Only read when --refocus is also given.
            options.smoke.refocusSteps = std::max(0, std::atoi(value));
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--tile-page=", &value)) {
            // SHEETS BUILD. VERIFICATION ONLY. See SmokeRunConfig::tilePage's
            // own header -- N presses of the 0/MORE key after the menu opens,
            // so a tile's second page can be photographed.
            options.smoke.tilePage = std::max(0, std::atoi(value));
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--street") == 0) {
            options.smoke.street = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--street=", &value)) {
            options.smoke.street = true;
            options.smoke.streetWho = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--streettopic=", &value)) {
            options.smoke.streetTopic = std::max(0, std::atoi(value));
        } else if (std::strcmp(arg, "--flame") == 0) {
            options.smoke.flame = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--flame=", &value)) {
            options.smoke.flame = true;
            options.smoke.flameEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--contract") == 0) {
            options.smoke.contract = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--contract=", &value)) {
            options.smoke.contract = true;
            options.smoke.contractEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--roofs") == 0) {
            options.smoke.roofs = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--roofs=", &value)) {
            options.smoke.roofs = true;
            options.smoke.roofsEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--voice") == 0) {
            // VOICE LANE. See SmokeRunConfig::voice.
            options.smoke.voice = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--voice=", &value)) {
            options.smoke.voice = true;
            options.smoke.voiceEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--watch-halt") == 0) {
            // BARKS LANE (feel/build). See SmokeRunConfig::watchHalt.
            options.smoke.watchHalt = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--watch-halt=", &value)) {
            options.smoke.watchHalt = true;
            options.smoke.watchHaltEnd = value;
        } else if (std::strcmp(arg, "--street-assault") == 0) {
            // STREET SENSES (9a completion). See SmokeRunConfig::streetAssault.
            options.smoke.streetAssault = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--street-assault=", &value)) {
            options.smoke.streetAssault = true;
            options.smoke.streetAssaultWhere = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--court") == 0) {
            // JUSTICE BUILD (HEARING PAGE LANE). See SmokeRunConfig::court.
            options.smoke.court = true;
        } else if (starts_with(arg, "--court=", &value)) {
            options.smoke.court = true;
            options.smoke.courtEnd = value;
        } else if (std::strcmp(arg, "--kit") == 0) {
            // KIT BUILD. See SmokeRunConfig::kit.
            options.smoke.kit = true;
        } else if (starts_with(arg, "--kit=", &value)) {
            options.smoke.kit = true;
            options.smoke.kitEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--pack") == 0) {
            // OBLIVION-PLAN phase 8. See SmokeRunConfig::pack.
            options.smoke.pack = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--pack=", &value)) {
            options.smoke.pack = true;
            options.smoke.packEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--gear") == 0) {
            // OBLIVION-PLAN phase 9. See SmokeRunConfig::gear.
            options.smoke.gear = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--gear=", &value)) {
            // PHASE 9 ROUND 5: an ending the line does not have is refused
            // with the ones it does -- it used to run the whole line and
            // exit 0 under a name it never read.
            if (!render::isGearEnding(value)) {
                std::printf("granadad: --gear=%s is not an ending; the endings are %s\n", value,
                            render::gearEndingNames().c_str());
                stop = true;
                exitCode = 2;
                return options;
            }
            options.smoke.gear = true;
            options.smoke.gearEnd = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--rung=", &value)) {
            // THE RUNG PLATE. See SmokeRunConfig::rung.
            options.smoke.rung = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--nemesis") == 0) {
            options.smoke.nemesis = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--nemesis=", &value)) {
            options.smoke.nemesis = true;
            options.smoke.nemesisEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--trail") == 0) {
            options.smoke.trail = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--trail=", &value)) {
            options.smoke.trail = true;
            options.smoke.trailEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--burgle") == 0) {
            options.smoke.burgle = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--burgle=", &value)) {
            options.smoke.burgle = true;
            options.smoke.burgleEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--case") == 0) {
            // COURIER CASE (lane: case). THE QUIET TENANT end to end -- see
            // SmokeRunConfig::caseRun.
            options.smoke.caseRun = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--case=", &value)) {
            options.smoke.caseRun = true;
            options.smoke.caseEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--eviction") == 0) {
            // EVICTION CASE (lane: eviction). The owner's third case,
            // participate path end to end -- see SmokeRunConfig::evictionRun.
            options.smoke.evictionRun = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--eviction=", &value)) {
            // --eviction=refused is the disrupt path; the rest are shutters.
            options.smoke.evictionRun = true;
            options.smoke.evictionEnd = value;
            options.wantsSmoke = true;
        } else if (std::strcmp(arg, "--case-watch") == 0) {
            // CASE WATCH. caseRun is set WITHOUT wantsSmoke: the drive is
            // recorded inside the client (recordCaseDrive reads the same
            // smoke config the harness would), and main() routes to the
            // windowed loop, never to runSmoke.
            options.caseWatch = true;
            options.smoke.caseRun = true;
        } else if (starts_with(arg, "--case-watch=", &value)) {
            options.caseWatch = true;
            options.smoke.caseRun = true;
            options.smoke.caseEnd = value;
        } else if (starts_with(arg, "--case-watch-capture=", &value)) {
            options.caseWatch = true;
            options.smoke.caseRun = true;
            options.caseWatchShotDir = value;
        } else if (std::strcmp(arg, "--skyrun") == 0) {
            options.smoke.skyrun = true;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--skyrun=", &value)) {
            options.smoke.skyrun = true;
            options.smoke.skyrunEnd = value;
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--cursor=", &value)) {
            options.smoke.cursorRow = std::max(0, std::atoi(value));
            options.smoke.talk = true;
        } else if (starts_with(arg, "--keys-row=", &value)) {
            // PANES PASS. Implies --pause=controls, because the row it names
            // is a row of that page -- and does NOT imply --talk, which is
            // what --cursor does and what makes --cursor useless here: a
            // conversation refuses to let the keys page open over it.
            options.smoke.keysRow = std::max(0, std::atoi(value));
            options.smoke.pause = true;
            options.smoke.pauseEnd = "controls";
            options.wantsSmoke = true;
        } else if (starts_with(arg, "--offer=", &value)) {
            options.smoke.offer = std::atoi(value);
            options.smoke.talk = true;
        } else if (starts_with(arg, "--topic=", &value)) {
            options.smoke.talk = true;
            const char* cursor = value;
            while (*cursor != 0) {
                // ONE-BASED, because the HUD numbers the list from one and the
                // S3 review caught the mismatch: `--topic=6` picked list item
                // seven, which would have quietly mislabelled every capture a
                // later sprint took. The internal index is still zero-based;
                // the conversion happens exactly here.
                options.smoke.topics.push_back(std::atoi(cursor) - 1);
                while (*cursor != 0 && *cursor != ',') {
                    ++cursor;
                }
                if (*cursor == ',') {
                    ++cursor;
                }
            }
        } else if (starts_with(arg, "--world=", &value)) {
            options.smoke.session.world = value;
        } else if (starts_with(arg, "--spawn=", &value)) {
            int x = 0;
            int y = 0;
            int z = 0;
            if (std::sscanf(value, "%d,%d,%d", &x, &y, &z) == 3) {
                options.smoke.session.spawnX = x;
                options.smoke.session.spawnY = y;
                options.smoke.session.spawnBand = z;
            } else {
                std::printf("granadad: --spawn wants X,Y,Z\n");
                stop = true;
                exitCode = 2;
                return options;
            }
        } else {
            std::printf("granadad: unknown option %s\n", arg);
            print_usage();
            stop = true;
            exitCode = 2;
            return options;
        }
    }
    // PHASE 9 ROUND 3: every gear frame is a composed one (clearStage), and
    // --sheet=gear holds the voice band and the crosshair's verb -- for a
    // headless capture ONLY, never the windowed game the same config builds
    // (a bare --sheet=gear, or --gear=X --case-watch). See applyCaptureStaging.
    render::applyCaptureStaging(options.smoke, options.sheet == 3,
                                options.wantsSmoke && !options.caseWatch);
    return options;
}

// ---------------------------------------------------------------------------
// the lists
// ---------------------------------------------------------------------------

/// Routes a key to whatever LIST is open -- a conversation's topics, the
/// casebook, the keys page, the options page, the workbench, the counter, the
/// wire in a lock -- and says whether it was taken.
///
/// BY ACTION, NOT BY KEY, and that is the point. It asks the binding table what
/// the key means and then uses the answer: a player who rebinds forward to Z
/// walks a topic list with Z, because "up the list" and "forward" are the same
/// intention wearing different clothes. Routing menus by hard-coded W and S --
/// which is what shipped before -- means rebinding movement quietly leaves half
/// the interface on the old keys.
///
/// Returns false for anything it does not want, and the caller then treats the
/// press as an ordinary game verb -- every one of which puts the page away
/// first (Session::dismissOverlays). A player who presses a game key with their
/// notes up gets the game.
// R3-PLAY (begin): `repeat` -- a HELD key's auto-repeat walks a list and
// commits nothing. The E that opened the epilogue (Merle's lift) kept
// repeating into it and turned the first card with no key pressed.
[[nodiscard]] bool route_menu_key(render::Session& session, render::Key key, bool repeat = false) {
// R3-PLAY (end)
    if (key == render::Key::None) {
        return false;
    }
    // A REBINDING EATS THE NEXT KEY, and it is handled by the caller so that
    // even a key bound to something in this function is captured raw.
    if (session.awaitingKey()) {
        return false;
    }

    // THE PARITY PASS. B IS BACK, on every page -- PadEast arrives here
    // ALREADY REMAPPED to Escape while a page owns the input, by
    // render::pageBackRemap at the gamepad event edge (the one place a
    // PadEast can enter). It used to be remapped LOCALLY, right here, and
    // that was the B seam the ship note's drive found: this function would
    // judge the ESCAPE and fall through (so the close could happen), but the
    // caller then called pressed() with the REAL PadEast -- whose binding is
    // Action::Crouch -- so one press closed the casebook AND toggled crouch,
    // and the street after closing the book carried a CROUCHED banner nobody
    // asked for. Remapping at the edge means the router and the fall-through
    // press read the SAME key: Escape backs out (every branch below either
    // answers it -- the workbench's endForge -- or deliberately falls through
    // to Action::Pause, which "backs out of whatever is open"), and crouch
    // never hears the press. With no page open the remap does not fire and B
    // is crouch in the world exactly as it has always been; while the
    // options page is listening for a key to bind, the remap also stands
    // down, so PadEast itself can still be bound.
    const render::Action action = session.controls().actionFor(key);
    // UI-EA-SPEC sec. 4 violation #3: THE PAGE-TOGGLE KEY ALWAYS TOGGLES.
    // PadUp opens the tiled Menu (Action::Menu's pad default) and was then
    // eaten as list movement inside it -- so the key that opened the page
    // could never close it, breaking "the key that opened a page closes it"
    // for the one surface a pad opens most. While the Menu surface is up,
    // a PadUp that IS the Menu binding falls straight through to pressed(),
    // whose Action::Menu case is the toggle that closes it. In-page
    // cursor-up rides the left stick (the stickNav block synthesizes raw
    // arrow keys now) and the other three D-pad directions stay list
    // movement everywhere; on pages PadUp did NOT open -- the map, the
    // pause family -- it stays cursor-up too, because there it is not the
    // toggle of anything on screen.
    if (key == render::Key::PadUp && action == render::Action::Menu &&
        (session.casebookOpen() || session.casebookPageOpen())) {
        return false;
    }
    // The five list movements, in the vocabulary of intent. Arrows always work
    // as well, bound or not, because a list is the one place arrow keys are
    // unambiguous.
    //
    // AND SO DOES THE D-PAD, for exactly the same reason and by exactly the
    // same mechanism -- the raw key, ahead of any binding. THE PARITY PASS
    // FOUND THIS DEAD: of the four D-pad directions only PadUp carried an
    // action at all (Menu, since the ward map took PadBack), so PadDown,
    // PadLeft and PadRight resolved to Action::Count here, took no branch, fell
    // through to pressed() and did NOTHING -- while the nav band along the foot
    // of the map said ARROWS NEXT PLACE and the casebook's said UP DOWN NEXT
    // LEAD. Every one of those bands was advertising a verb the pad could not
    // perform. A page is the one place the D-pad is as unambiguous as an arrow
    // key, so it is read the same way and outranks its own binding there --
    // which is what takes PadUp off Menu for as long as a NON-Menu list is up
    // (the violation-#3 rule above carves out the Menu surface itself).
    // THE WHEEL WALKS A LIST -- and ONLY the wheel: QuickNext/QuickPrev carry
    // the pad's D-pad right/left as their second half now (nine and the
    // sticks), and on a page those two are sideways list movement, raw,
    // three lines down. Without the device gate a D-pad right would read as
    // "down" here first and win.
    const bool wheelPrev = action == render::Action::QuickPrev && !render::keyIsPad(key);
    const bool wheelNext = action == render::Action::QuickNext && !render::keyIsPad(key);
    const bool up = key == render::Key::Up || key == render::Key::PadUp ||
                    action == render::Action::Forward || wheelPrev;
    const bool downward = key == render::Key::Down || key == render::Key::PadDown ||
                          action == render::Action::Back || wheelNext;
    const bool leftward = key == render::Key::Left || key == render::Key::PadLeft ||
                          action == render::Action::StrafeLeft;
    const bool rightward = key == render::Key::Right || key == render::Key::PadRight ||
                           action == render::Action::StrafeRight;
    const bool confirm =
        !repeat && (key == render::Key::Enter || action == render::Action::Interact);  // R3-PLAY
    // NINE AND THE STICKS: the two sideways steps of the page grammar, RAW,
    // ahead of any binding -- LB/RB and `[` `]` turn the PAGE (the six pages
    // of NOTES), LT/RT and TAB step the SUB-TABS inside one page. Read here
    // for the same reason the arrows and the D-pad are: a page owns the
    // input while it is up, so the bumpers can be free to CAST in the world
    // and the triggers to SWING and GUARD, and still be Oblivion's tab keys
    // the moment a page comes up. render::pageStep/tabStep are the one rule
    // every nav band prints (promptPageKeys/promptTabKeys).
    const int page = render::pageStep(key);
    const int tab = render::tabStep(key);
    // WHAT A PAGE LETS THROUGH TO pressed() WHEN ITS OWN BRANCH DECLINES A
    // KEY. Every branch below ends in this instead of a bare `return false`:
    // the documented fall-throughs (render::pageFallThrough -- Pause, Menu,
    // Map, Wait, Screenshot, and SWING across a counter) still reach the
    // world; every other verb is SWALLOWED while a page owns the input. The
    // leak this closes: the D-pad's left and right are QuickPrev/QuickNext,
    // and a sideways press on the pause menu used to reach the quick bar.
    const auto declined = [&]() { return !render::pageFallThrough(action, session.talking()); };
    // The printed number beside a row. Ten of them, and the tenth turns the page
    // -- see kTopicPageSize.
    const int slotBase = static_cast<int>(render::Action::QuickSlot1);
    const int slot = static_cast<int>(action) - slotBase;
    const bool numbered = slot >= 0 && slot < 9;
    const bool pageKey = action == render::Action::QuickSlot0;

    if (session.pauseOpen()) {
        // THE PAUSE MENU. Three rows, its own cursor, no sliders and no paging
        // -- the smallest of the four surfaces this router knows, and still
        // its own branch rather than folded into moveTopicCursor/chooseTopic,
        // because ESC and every navigation key here also has to disarm QUIT
        // (see Session::movePauseCursor) and none of the other surfaces do.
        // ==== PHASE 15+ LANE F: the save browser's DELETE (BACKSPACE / X),
        // asked in the row and answered by the same key again. ====
        if (session.saveListOpen() &&
            (key == render::Key::Backspace || key == render::Key::PadWest)) {
            session.deleteSelectedSave();
            return true;
        }
        // ==== end PHASE 15+ LANE F ====
        if (up) {
            session.movePauseCursor(-1);
            return true;
        }
        if (downward) {
            session.movePauseCursor(1);
            return true;
        }
        if (confirm) {
            // Contract (b): the commit beat -- RESUME, a door row, the
            // quit-arm and the quit-confirm all answer with it.
            session.armCommitPulse();
            session.choosePause();
            return true;
        }
        if (numbered) {
            // THE NUMBER PRINTED BESIDE EACH ROW ACTUALLY PICKS IT. Every
            // topic list this surface draws prints "1 ", "2 ", "3 " ahead of
            // the label (dialogue_view.cpp's topicRowsFor), so a page that
            // left the digits live but unread would show a number nothing
            // answers to -- which is worse than not printing one.
            session.chooseVisibleTopic(slot);
            return true;
        }
        if (pageKey) {
            // SWALLOWED, NOT ROUTED. Three rows never paginate (kTopicPageSize
            // is nine), so "0 MORE" never prints here -- but the digit that
            // opens it elsewhere must not fall through to the quick bar behind
            // the menu, which is what it used to do before this branch existed.
            return true;
        }
        // NINE AND THE STICKS: A SUB-TAB STEP ON A PAGE WITH NO TABS IS
        // SWALLOWED, the digit-0 rule above. The triggers are SWING and GUARD
        // in the world; a pull that reached pressed() from here would put
        // the menu down and throw a punch at whoever is in front of you --
        // the exact class of surprise sec. 4 exists to kill. Same on the
        // wait page, the grimoire and the tiled Menu below.
        // AND THE PAGE STEP, for the same reason: RB is CAST in the world, and
        // a bumper that reached pressed() from a page that has no pages would
        // put the page down and cast the readied crafting at whoever is in
        // front of you. Every page that is not in the NOTES ring swallows it.
        // PHASE 15 (F3): THE CREDITS TURN, on the page keys and the arrows
        // alike -- the rows below them stay CONTINUE and NEW GAME.
        if (session.creditsOpen() && (page != 0 || leftward || rightward)) {
            session.pageCredits(page != 0 ? page : (leftward ? -1 : 1));
            return true;
        }
        if (tab != 0 || page != 0) {
            return true;
        }
        // PHASE 14: THE TITLE LETS NOTHING THROUGH but ESC (which only takes
        // back a half-pressed QUIT there) and the screenshot. The Menu, Map
        // and Wait keys would put the title down over a world that isn't a
        // game yet.
        if ((session.titleOpen() || session.epilogueOpen() || session.creditsOpen()) &&
            action != render::Action::Pause && action != render::Action::Screenshot) {
            return true;
        }
        // ESCAPE FALLS THROUGH ON PURPOSE, same as the options page below: the
        // key that opened this closes it, and closeConversation() already
        // knows to disarm QUIT on the first press rather than leaving the page
        // entirely.
        return declined();
    }

    // JUSTICE BUILD (HEARING PAGE LANE). THE BENCH. Below the pause branch on
    // purpose: PAUSE is the one page allowed over the court, and while it is
    // up its own rows read the keys. Otherwise the page takes EVERY key
    // (Session::routeCourtKey is the whole grammar -- arrows and the D-pad,
    // the printed digits, ENTER/A, ESC/B for the paper and an armed plea) and
    // declines only Pause/Escape-with-nothing-to-back-out-of, which falls
    // through to pressed()'s Action::Pause and opens the pause menu over it.
    // No world verb can reach the body from the bench; this is the build's
    // declared un-backable modal (JUSTICE-SPEC 6.3).
    if (session.inCustody()) {
        return session.routeCourtKey(key);
    }

    // ---- PHASE 15+ (LANE J): THE NOTES -------------------------------------
    // Tab opens them from the world (owner ruling R6: five tabs on Tab). While
    // they're up their own router answers first; Pass hands the map its own
    // keys and the journal index its page, further down.
    if (session.notesUp()) {
        const render::Session::NotesKey notes = session.routeNotesKey(key);
        if (notes == render::Session::NotesKey::Taken) {
            return true;
        }
        if (notes == render::Session::NotesKey::Declined) {
            return declined();
        }
    } else if (key == render::Key::Tab && !session.menuOpen() && !session.pauseOpen() &&
               !session.optionsOpen() && !session.keysOpen() && !session.talking() &&
               !session.picking() && !session.waitOpen()) {
        session.toggleNotesRemembered();
        return true;
    }
    // ---- end PHASE 15+ (LANE J) ---------------------------------------------

    if (session.optionsOpen()) {
        // UI-EA-SPEC sec. 4 violation #2: KEYS AND OPTIONS ARE SIBLING TABS,
        // stepped on TAB and the bumpers like every other tabbed pair --
        // they were only ever reachable from each other by the F-keys, which
        // no foot could honestly print for a pad. Two siblings, so either
        // direction lands the other one. The pause-return note travels with
        // the swap: toggleKeys/toggleOptions re-derive it from pauseReturn_
        // (see Session::pageOpenedFromPause_'s own header).
        // ==== PHASE 15+ LANE F: the options page has four tabs of its own
        // now (CONTROLS, VIDEO, SOUND, GAME) -- TAB and the bumpers step
        // them; the keys reference stays on the pause menu's CONTROLS. ====
        if (tab != 0 || page != 0) {
            session.armCommitPulse();  // rule 2: a tab step answers instantly
            session.stepOptionTab(tab != 0 ? tab : page);
            return true;
        }
        // ==== end PHASE 15+ LANE F ====
        if (up) {
            session.moveOptionCursor(-1);
            return true;
        }
        if (downward) {
            session.moveOptionCursor(1);
            return true;
        }
        if (leftward) {
            session.adjustOption(-1);
            return true;
        }
        if (rightward) {
            session.adjustOption(1);
            return true;
        }
        if (confirm) {
            // Contract (b): the commit beat -- a slider nudge or the REBIND
            // arm, both of them ENTER doing something.
            session.armCommitPulse();
            session.chooseOption();
            return true;
        }
        if (numbered) {
            // PHASE 15+ (Lane F): the digit is the row's place on its tab.
            const std::span<const int> rows = render::Session::optionTabRows(session.optionTab());
            if (static_cast<std::size_t>(slot) < rows.size()) {
                session.pointOptionRow(rows[static_cast<std::size_t>(slot)]);
            }
            return true;
        }
        if (pageKey) {
            return true;
        }
        // ESCAPE AND F2 FALL THROUGH on purpose, so the key that opened the
        // page always closes it and Menu always backs out of it.
        return declined();
    }

    // ===== PHASE 15+ (LANE T): the container page -- begin =====
    if (session.containerOpen()) {
        if (session.containerQuantityOpen()) {
            if (leftward || downward) {
                session.containerQuantityStep(-1);
            } else if (rightward || up) {
                session.containerQuantityStep(1);
            } else if (confirm) {
                session.containerQuantityAnswer(true);
            } else if (key == render::Key::Escape) {
                session.containerQuantityAnswer(false);
            }
            return true;
        }
        if (render::isAltCommitKey(key)) {
            session.containerTakeAll();
        } else if (up) {
            session.containerMoveCursor(-1);
        } else if (downward) {
            session.containerMoveCursor(1);
        } else if (leftward) {
            session.containerSetColumn(0);
        } else if (rightward) {
            session.containerSetColumn(1);
        } else if (key == render::Key::Tab || tab != 0 || key == render::Key::PadNorth) {
            session.containerSwapColumn();
        } else if (page != 0) {
            session.containerCycleFilter(page > 0 ? 1 : -1);
        } else if (confirm) {
            session.armCommitPulse();
            session.containerTake();
        } else if (key == render::Key::Escape) {
            session.closeContainer();
        } else {
            return declined();
        }
        return true;
    }
    // ===== PHASE 15+ (LANE T): the container page -- end =====

    if (session.grimoireOpen()) {
        // SPELLS BUILD. The Grimoire page: up/down walk the craftings,
        // left/right walk the cursor row's SLOT binding (the options page's
        // own slider shape, and the reason a pad can bind at all), the
        // printed number or ENTER readies one, 0 pages a long list. ESC
        // falls through, so the key that closes every page closes this one.
        //
        // NINE AND THE STICKS: A PAGE OF NOTES. The QuickWheel tap that used
        // to open this is cut; the bumpers page here from the ward map and
        // on round to the sheet -- Session::menuPageNext/Prev own the ring.
        if (page != 0) {
            session.armCommitPulse();
            if (page > 0) {
                session.menuPageNext();
            } else {
                session.menuPagePrev();
            }
            return true;
        }
        if (tab != 0) {
            return true;  // no sub-tabs here -- swallowed, see the pause branch
        }
        if (up) {
            session.moveGrimoireCursor(-1);
            return true;
        }
        if (downward) {
            session.moveGrimoireCursor(1);
            return true;
        }
        if (leftward) {
            session.adjustGrimoireSlot(-1);
            return true;
        }
        if (rightward) {
            session.adjustGrimoireSlot(1);
            return true;
        }
        if (numbered) {
            session.armCommitPulse();  // contract (b): readying a crafting
            session.chooseGrimoireRow(slot);
            return true;
        }
        if (pageKey) {
            session.nextGrimoirePage();
            return true;
        }
        if (confirm) {
            session.armCommitPulse();
            session.chooseGrimoireRow(session.grimoireCursor() -
                                      session.grimoirePage() * render::kTopicPageSize);
            return true;
        }
        return declined();
    }

    if (session.waitOpen()) {
        // TIME-AND-TENURE BUILD. The Wait page: up/down walk the hours, the
        // printed number or ENTER passes them (or is refused out loud), 0
        // pages the list. ESC falls through, so the key that closes every
        // page closes this one.
        // ROUND 5 (the player): LEFT/RIGHT and the page keys turn the list
        // too -- 21:00 and on sat behind the "+12" with only 0 to reach them.
        if (leftward || rightward || page != 0) {
            session.nextWaitPage();
            return true;
        }
        if (tab != 0) {
            return true;  // no sub-tabs, not a page of NOTES -- swallowed, see the pause branch
        }
        if (up) {
            session.moveWaitCursor(-1);
            return true;
        }
        if (downward) {
            session.moveWaitCursor(1);
            return true;
        }
        if (numbered) {
            session.armCommitPulse();  // contract (b): passing hours commits
            session.chooseWaitRow(slot);
            return true;
        }
        if (pageKey) {
            session.nextWaitPage();
            return true;
        }
        if (confirm) {
            session.armCommitPulse();
            session.chooseWaitRow(session.waitCursor() -
                                  session.waitPage() * render::kTopicPageSize);
            return true;
        }
        return declined();
    }

    if (session.districtMapOpen()) {
        // ===== PHASE 15+ LANE M: the passage confirm, the view swap, the
        // local map. =====
        if (session.passageConfirmOpen()) {
            // The modal owns every key: ENTER / A pays, ESC / B steps back.
            if (confirm) {
                session.armCommitPulse();
                session.confirmPassage();
            } else if (key == render::Key::Escape) {
                session.cancelPassage();
            }
            return true;
        }
        if (key == render::Key::L || key == render::Key::PadNorth) {
            session.toggleMapView();
            return true;
        }
        if (session.mapView() == render::MapScreenView::Local) {
            if (up || downward || leftward || rightward) {
                session.panLocalMap(leftward ? -1 : rightward ? 1 : 0,
                                    up ? -1 : downward ? 1 : 0);
                return true;
            }
            if (key == render::Key::Equals) {
                session.adjustLocalMapZoom(1);
                return true;
            }
            if (key == render::Key::Minus) {
                session.adjustLocalMapZoom(-1);
                return true;
            }
            if (key == render::Key::C || confirm) {
                session.centreLocalMap();
                return true;
            }
            if (page != 0) {
                session.armCommitPulse();
                if (page > 0) {
                    session.menuPageNext();
                } else {
                    session.menuPagePrev();
                }
                return true;
            }
            if (tab != 0 || numbered || render::isAltCommitKey(key)) {
                return true;  // the ward page's verbs sleep under the local map
            }
            return declined();
        }
        // ===== END PHASE 15+ LANE M =====
        // THE MAP PASS. THE WARD MAP IS DRIVEN NOW. It was a static picture
        // (v1: no pan, no zoom, digits swallowed) and the owner's complaint
        // about it -- "Makes it hard to figure out where the place you're
        // looking for is" -- is answered by a cursor, four views over the
        // selection and a zoom ladder, so every one of those has to reach it.
        //
        // The arrows walk PLACES rather than tiles (map_view.hpp's
        // mapPlaceToward), which is why plain arrow keys are enough and there
        // is no separate "cursor speed": four presses cross the ward.
        if (up) {
            session.moveDistrictMapCursor(render::MapStep::North);
            return true;
        }
        if (downward) {
            session.moveDistrictMapCursor(render::MapStep::South);
            return true;
        }
        if (leftward) {
            session.moveDistrictMapCursor(render::MapStep::West);
            return true;
        }
        if (rightward) {
            session.moveDistrictMapCursor(render::MapStep::East);
            return true;
        }
        // NINE AND THE STICKS: OBLIVION'S OWN MAP GRAMMAR. The four views
        // step on the SUB-TAB keys -- TAB on a keyboard (as it always did:
        // the key that means "the next tab" on every tabbed surface means it
        // here too, and does NOT open the casebook underneath), LT/RT on a
        // pad. The PAGE keys -- `[` `]`, LB/RB -- leave the map for its
        // neighbours in NOTES (the casebook behind it, the grimoire ahead),
        // because on a pad the ward map IS a page of NOTES and spends no
        // button of its own. The triggers used to zoom here; the zoom rides
        // `=` `-` and the right stick now (the stickNav block below routes
        // the stick as those two raw keys), so nothing on this page wears
        // another mode's clothes.
        if (tab != 0) {
            session.armCommitPulse();  // rule 2: a tab step answers instantly
            session.cycleDistrictMapTab(tab);
            return true;
        }
        if (page != 0) {
            session.armCommitPulse();
            if (page > 0) {
                session.menuPageNext();
            } else {
                session.menuPagePrev();
            }
            return true;
        }
        if (key == render::Key::Equals) {
            session.adjustDistrictMapZoom(1);
            return true;
        }
        if (key == render::Key::Minus) {
            session.adjustDistrictMapZoom(-1);
            return true;
        }
        // FAST TRAVEL (TRAVEL lane). The page's second commit, on the one
        // second-commit key the grammar keeps: T on a keyboard (a raw
        // map-page key exactly as Tab/=/- are -- it outranks T's world
        // binding, WAIT, while the map is up, the way every raw page key
        // outranks the world), X on a pad -- the face button the nine leave
        // free everywhere. NOT Interact: A is FACE IT, the existing commit.
        // The verb row at the detail foot names whichever half is in the
        // player's hands (promptAltCommitKey). Refusals are the Session's to
        // say, out loud, with the page staying up.
        if (render::isAltCommitKey(key)) {
            // Contract (b): the commit beat, armed at commit routing.
            session.armCommitPulse();
            // PHASE 15+ LANE M: PAID PASSAGE is the second commit now -- the
            // only fast travel (owner ruling). Opens the confirm, or says why
            // not; the walk-time travel is left unbound.
            session.askPassage();
            return true;
        }
        if (confirm) {
            // The commit verb at the foot of the detail pane: turn to face the
            // selection and put the map away. Contract (b): the commit beat.
            session.armCommitPulse();
            session.faceDistrictMapSelection();
            return true;
        }
        if (numbered) {
            // THE PRINTED DIGITS ON THE TAB ROW ACTUALLY SELECT. Four tabs,
            // `1` through `4`; the rest are swallowed rather than routed, for
            // the pause branch's own reason -- a number pressed over a
            // full-screen page must not reach the quick bar behind it.
            // Transition rule 2: a LANDING tab step answers with the pulse --
            // a dead digit (5-9, which setDistrictMapTab refuses) must not
            // beat for a press that did nothing.
            if (slot < render::kMapTabCount) {
                session.armCommitPulse();
            }
            session.setDistrictMapTab(slot);
            return true;
        }
        if (pageKey) {
            // UI-EA-SPEC sec. 4 violation #6: `0` = MORE where a list pages.
            // The People and Index tabs page (mapDetailScroll); when PAGES
            // lands the ten-row roster paging (budgets #22/#23) this routes
            // `0` to the detail page-turn. Inert-but-swallowed until then.
            return true;
        }
        return declined();
    }

    if (session.picking()) {
        // S9. THE WIRE OWNS THE KEYBOARD WHILE IT IS IN. A mode the SIMULATION
        // is in, which the client reads and routes for.
        if (up) {
            session.movePick(1);
            return true;
        }
        if (downward) {
            session.movePick(-1);
            return true;
        }
        // #85. Jump and Punch RETIRED into Vertical and Attack -- the wire
        // still reuses whichever key opens the lock and whichever one forces
        // it, unchanged in feel, under the new names.
        if (key == render::Key::Space || action == render::Action::Vertical) {
            session.probeLock();
            return true;
        }
        if (action == render::Action::Attack) {
            session.forceLock();
            return true;
        }
        if (tab != 0 || page != 0) {
            return true;  // the wire has no pages -- swallowed, see the pause branch
        }
        return declined();
    }

    if (session.talking()) {
        // Phase 10: when the two-column trade page is open, it owns Tab (column
        // swap), Up/Down (row cursor), Enter (buy/sell), H (haggle sub-mode),
        // and Esc (close trade back to conversation). Haggle sub-mode runs
        // first when active.
        // ===== PHASE 15+ (LANE T): the barter screen -- begin =====
        // Up/Down walk the side you're on, Left/Right move the HAGGLE slider,
        // Tab (pad Y) is BUY|SELL, [ ] (LB RB) the pack filter, Enter buys or
        // sells at the slider, Esc goes back to the talk. The oversell box
        // takes Enter (sell for what they have) and Esc (keep it).
        if (session.tradeOpen() && !session.haggling()) {
            if (session.tradeConfirmOpen()) {
                if (confirm) {
                    session.tradeConfirmAnswer(true);
                } else if (key == render::Key::Escape) {
                    session.tradeConfirmAnswer(false);
                }
                return true;
            }
            if (key == render::Key::Tab || tab != 0 || key == render::Key::PadNorth) {
                session.tradeSwapColumn();
                return true;
            }
            if (page != 0) {
                session.tradeCycleFilter(page > 0 ? 1 : -1);
                return true;
            }
            if (up) {
                session.tradeMoveCursor(-1);
                return true;
            }
            if (downward) {
                session.tradeMoveCursor(1);
                return true;
            }
            if (leftward) {
                session.tradeSlide(-5);
                return true;
            }
            if (rightward) {
                session.tradeSlide(5);
                return true;
            }
            if (confirm) {
                (void)session.tradeCommit();
                return true;
            }
            if (key == render::Key::Escape) {
                session.closeTrade();
                return true;
            }
            return true;
        }
        // ===== PHASE 15+ (LANE T): the barter screen -- end =====
        if (session.forging()) {
            // The workbench takes the keyboard the way the counter does. Up and
            // down walk the five fields, left and right change the one under the
            // cursor, confirm asks for it.
            if (up) {
                session.moveForgeField(-1);
                return true;
            }
            if (downward) {
                session.moveForgeField(1);
                return true;
            }
            if (leftward) {
                session.adjustForge(-1);
                return true;
            }
            if (rightward) {
                session.adjustForge(1);
                return true;
            }
            if (confirm) {
                session.commitForge();
                return true;
            }
            if (key == render::Key::Escape) {
                session.endForge();
                return true;
            }
            return true;  // nothing else reaches the world through a workbench
        }
        if (session.haggling()) {
            if (tab != 0 || page != 0) {
                return true;
            }
            const int stride = g_video_shift_held ? 5 : 1;
            if (leftward || downward) {
                session.adjustOffer(-stride);
                return true;
            }
            if (rightward || up) {
                session.adjustOffer(stride);
                return true;
            }
            if (confirm) {
                session.makeOffer();
                return true;
            }
            // #85. Lift RETIRED into Interact, which this branch already
            // spends on `confirm` (making YOUR OWN offer) -- the two cannot
            // share a key inside one haggle. "Take the number on the table"
            // is the page's SECOND COMMIT, and nine and the sticks gives
            // every second commit one home: T on a keyboard (the band has
            // advertised "T - TAKE THEIR PRICE" since the haggle shipped),
            // X on a pad (the face button the nine leave free; RB is CAST
            // now and casts nothing across a counter). A raw page key
            // outranks T's world binding, WAIT, exactly as TAB outranks
            // nothing and the arrows outrank Forward: the page owns the
            // input while it is up.
            if (render::isAltCommitKey(key)) {
                session.takeAskingPrice();
                return true;
            }
            return declined();
        }
        if (session.routeTalkingKey(key)) {
            return true;
        }
        return declined();
    }

    // PHASE 13: THE JOURNAL INDEX, over the casebook page. Session owns its
    // whole key map (routeJournalKey, the 12b routeTalkingKey shape) so a
    // case drives the same router the window does. It also takes the doors
    // in from the casebook page itself: I, the pad's Y, and `/`.
    if (session.routeJournalKey(key)) {
        return true;
    }
    if (session.journalIndexOpen()) {
        return declined();
    }
    if (session.casebookPageOpen()) {
        // THE CASEBOOK PASS. The book is a composed master/detail page now and
        // every one of its verbs has to reach it -- the cursor, the two views,
        // the printed digits and the commit.
        //
        // UI-EA-SPEC sec. 4 violation #1: THE TABS STEP ON TAB AND THE
        // BUMPERS NOW, the same grammar as the map -- one tab key across
        // every tabbed surface, which is the whole point of a grammar. TAB
        // was Action::Menu when this page was drawn and the arrows were the
        // stopgap; Menu lives on J now and TAB is free, so the stopgap
        // retires. LEFT/RIGHT are FREED for in-view movement -- taken and
        // held inert here until the detail pane grows its paging (PAGES
        // lane, budget #27/#28), because letting them fall through would
        // close the page and turn the player, which is the exact class of
        // surprise sec. 4 exists to kill.
        if (up) {
            session.moveCasebookCursor(-1);
            return true;
        }
        if (downward) {
            session.moveCasebookCursor(1);
            return true;
        }
        // NINE AND THE STICKS: THE JOURNAL TILE IS THIS PAGE (casebookPageOpen
        // is the tiled Menu focused on the Journal), so it is a page of the
        // ring like the other three tiles -- the page step walks on to the
        // ward map from here. Ahead of the sub-tab step, which stays the
        // page's own LEADS / THE CASE. Without this a bumper here fell
        // through to the world and CAST, which is the exact "a verb wearing
        // another mode's clothes" the grammar exists to end.
        if (page != 0) {
            session.armCommitPulse();
            if (page > 0) {
                session.menuPageNext();
            } else {
                session.menuPagePrev();
            }
            return true;
        }
        if (tab != 0) {
            session.armCommitPulse();  // rule 2: a tab step answers instantly
            session.cycleCasebookTab(tab);
            return true;
        }
        // NINE AND THE STICKS: LEFT/RIGHT STEP THE TWO VIEWS TOO. The foot
        // has printed the left/right arrowheads beside CASE / LEADS since the
        // casebook pass, and the press sat "reserved" and inert underneath
        // it -- a band advertising a verb the router did not take, the exact
        // drift the grammar exists to kill. Two views, one sideways step: the
        // D-pad and the arrows do what the foot says, the sub-tab keys above
        // do the same from the other thumb.
        if (leftward || rightward) {
            session.armCommitPulse();
            session.cycleCasebookTab(rightward ? 1 : -1);
            return true;
        }
        if (numbered) {
            // THE PRINTED DIGITS BESIDE THE FIRST NINE LEADS ACTUALLY SELECT.
            // Rows past the ninth print no number at all, so there is no digit
            // here that answers to nothing.
            session.setCasebookCursor(slot);
            return true;
        }
        if (confirm) {
            // The commit verb at the foot of the detail pane. State chooses
            // which one it is -- see Session::commitCasebookLead.
            // Contract (b): the commit beat.
            session.armCommitPulse();
            session.commitCasebookLead();
            return true;
        }
        // THE PULL PACK: FOLLOW. F is a raw page key exactly as the map's T
        // is, and Attack is the pad's own half of the verb -- X (PadWest),
        // the one face button unclaimed on this page (A is the commit, B
        // backs out) -- the map's travel precedent to the letter, keyIsPad
        // gate included: Attack's keyboard binding is MouseLeft, and a
        // left-click on the book is already the pointer's select-then-commit.
        // A verb somebody BINDS to F outranks the convenience (the T rule).
        if ((key == render::Key::F && action == render::Action::Count) ||
            (render::keyIsPad(key) && action == render::Action::Attack)) {
            session.armCommitPulse();
            session.followCasebookSelection();
            return true;
        }
        if (pageKey) {
            // UI-EA-SPEC sec. 4 violation #6: `0` IS MORE WHERE A LIST PAGES,
            // INERT ELSEWHERE -- never BACK. Today the lead list follows its
            // cursor, so `0` is inert here; the moment PAGES lands the
            // eight-row paging (budget #27) this branch routes it to the
            // page-turn, and the foot prints `0` again. Swallowed either way:
            // a digit over a full page must not reach the quick bar.
            return true;
        }
        // Anything else falls through to the ordinary bindings, and every verb
        // down there puts the page away first.
        return declined();
    }

    if (session.casebookOpen() || session.keysOpen() || session.characterOpen() ||
        session.mapOpen() || session.lettersOpen()) {
        // UI-EA-SPEC sec. 4 violation #2, the other half: from the keys page,
        // TAB and the triggers step to the sibling Options page (the sub-tab
        // grammar). Scoped to keysOpen -- on the tiled Menu the PAGE keys
        // step tile focus, below.
        if (session.keysOpen() && tab != 0) {
            session.armCommitPulse();  // rule 2
            session.toggleOptions();
            return true;
        }
        // KIT BUILD. THE CHARACTER TILE'S THREE PRESSES OVER A CARRIED ROW,
        // and only there: LEFT/RIGHT walk the row's quick slot (the
        // Grimoire's own cycle, D-pad-reachable for the same reason), and X
        // -- the keyboard's own unbound X, or the pad's X, which is the
        // Attack binding wearing the tile's clothes exactly as PageNext
        // wears the haggle's -- DROPS it at the feet. ENTER already wears it
        // through chooseTopic. A sheet row takes none of these, so the
        // tiled Menu's own bumper/tab grammar (below) is untouched
        // everywhere else. Checked first and ahead of the ring, since it
        // reads leftward/rightward/X rather than page/tab and only claims
        // them while a kit row is actually highlighted.
        // CONTROLS LANE: the X prompt on this tile is the one to re-key if
        // the pad's X leaves Attack.
        if (session.casebookOpen() && session.menuFocus() == render::kMenuFocusCharacter &&
            session.highlightedKitRow().has_value()) {
            if (leftward) {
                session.adjustKitSlot(-1);
                return true;
            }
            if (rightward) {
                session.adjustKitSlot(1);
                return true;
            }
            if ((key == render::Key::X && action == render::Action::Count) ||
                action == render::Action::Attack) {
                session.armCommitPulse();  // contract (b): a drop commits
                session.dropHighlightedKitRow();
                return true;
            }
        }
        // NINE AND THE STICKS: THE RING. LB/RB and `[` `]` step the tiles --
        // sheet, chart, letters, casebook -- and on past the last of them to
        // the ward map and the grimoire, Session::menuPageNext/Prev's own
        // order. This used to be pressed()'s PagePrev/PageNext dispatch; the
        // two are raw page grammar now and the router is where page grammar
        // lives. The keys page has no tiles to step and is not in the ring.
        if (page != 0) {
            if (session.keysOpen()) {
                return true;  // the keys page is not a page of NOTES -- swallowed
            }
            session.armCommitPulse();
            if (page > 0) {
                session.menuPageNext();
            } else {
                session.menuPagePrev();
            }
            return true;
        }
        if (tab != 0) {
            // THE CHARACTER TILE'S ONE SUB-TAB: sheet and pack (OBLIVION-PLAN
            // phase 8). Every other tile has no sub-tabs and swallows it, see
            // the pause branch.
            if (session.casebookOpen() && session.menuFocus() == render::kMenuFocusCharacter) {
                session.armCommitPulse();
                session.toggleCharacterPack();
            }
            return true;
        }
        if (up) {
            session.moveTopicCursor(-1);
            return true;
        }
        if (downward) {
            session.moveTopicCursor(1);
            return true;
        }
        if (numbered) {
            session.chooseVisibleTopic(slot);
            return true;
        }
        if (pageKey) {
            session.nextTopicPage();
            return true;
        }
        if (confirm) {
            // KIT POLISH: THE ROW THE PLAYER IS LOOKING AT, not the
            // conversation's cursor. topicCursor() is topicCursor_, the
            // field the arrows move while somebody is TALKING; the tiles
            // keep their own (moveTopicCursor routes by focus), so under a
            // tile that number is whatever the last conversation left --
            // 0 in a fresh session, the last topic picked otherwise. The
            // Character tile never noticed (its press acts on its own
            // cursor and ignores the index); the Letters tile opened
            // letter number topicCursor_ instead of the highlighted one,
            // and nothing at all once that number was past the shelf.
            session.chooseTopic(static_cast<std::size_t>(session.menuCursor()));
            return true;
        }
        // Anything else falls through to the ordinary bindings, and every verb
        // down there puts the page away first.
        return declined();
    }
    return false;
}

// ---------------------------------------------------------------------------
// the pointer
// ---------------------------------------------------------------------------
//
// THE PARITY PASS. WHAT WAS WRONG: the window was opened with
// SDL_SetWindowRelativeMouseMode(window, true) and never left that mode except
// through the F3 escape hatch, so while a full-screen page was up there was no
// pointer on screen AT ALL. That is not "the mouse does not select"; it is "the
// mouse does not exist". Meanwhile mapPlaceAtPixel() and casebookLeadAtPixel()
// had both been written, both documented as "the inverse of what was drawn",
// and both given cases in test_map_view.cpp and test_casebook_page.cpp -- and
// NOTHING IN THE PROGRAM CALLED EITHER OF THEM. Two tested hit-tests, dead.
//
// AND THE POINTER MIRRORS THE CURSOR rather than running beside it -- the rule
// run_creation_window() already keeps for the character screen (see its own
// header). Hovering a lead calls the same setCasebookCursor() a D-pad press
// calls; hovering a building calls the same selection a d-pad step calls. There
// is no second "hovered" highlight the pad cannot see, so the three devices
// cannot disagree about which row is live, and a click is only ever "put the
// cursor here, then confirm".
//
// FRAMEBUFFER PIXELS, NOT WINDOW PIXELS. Both hit-tests are the inverse of a
// draw into a `width x height` framebuffer that SDL then presents with
// SDL_SetRenderLogicalPresentation at an integer scale; at the default
// --scale=2 a window coordinate is twice a frame coordinate, and at a resized
// window there is a letterbox as well. SDL_ConvertEventToRenderCoordinates is
// the only correct conversion across both, and the caller does it before
// calling in here -- same as the creation window.

/// True while a page owns the input, which is the one condition under which the
/// player gets a pointer back. Deliberately the same six flags `listening`
/// reads in the frame loop: "is a page eating the keyboard" and "should there be
/// a cursor on screen" are the same question, and two hand-kept copies of that
/// list is the drift session.hpp's own menuOpen() comment warns about.
[[nodiscard]] bool pointer_page_open(const render::Session& session) {
    // JUSTICE BUILD: the hearing page, the rope's plate and the end rows own
    // the input the way every page does -- the pointer comes back over the
    // bench, and the pad's B is Escape there (pageBackRemap).
    return session.menuOpen() || session.pauseOpen() || session.talking() ||
           session.waitOpen() || session.picking() || session.inCustody();
}

/// A hover or a click at framebuffer pixel (px, py). `click` commits; a hover
/// only moves the cursor. Returns true when the page took it -- a false says
/// "no page wanted this pixel", and the caller then leaves the press alone.
bool session_pointer(render::Session& session, int frameWidth, int frameHeight, int px, int py,
                     bool click) {
    // ---- PHASE 15+ (LANE J): the notes' strip and pages; Pass = the map's.
    if (session.notesUp()) {
        const render::Session::NotesKey notes =
            session.notesPointer(frameWidth, frameHeight, px, py, click);
        if (notes == render::Session::NotesKey::Taken) {
            return true;
        }
        if (notes == render::Session::NotesKey::Declined) {
            return false;
        }
    }
    // ---- end PHASE 15+ (LANE J) ---------------------------------------------
    // ===== PHASE 15+ (LANE T): container, barter and service-row pointer -- begin =====
    // Each page's own hit-test inverts its own layout (container_view.hpp,
    // trade_view.hpp, dialogue_view.hpp). Hover moves the cursor; a click acts.
    if (session.containerOpen()) {
        const render::ContainerViewState page = session.containerView();
        const render::ContainerHit hit =
            render::containerHitAt(page, frameWidth, frameHeight, px, py);
        switch (hit.kind) {
            case render::ContainerHitKind::Row:
                session.containerPickRow(hit.column, hit.value);
                if (click && hit.column == 0) {
                    session.armCommitPulse();
                    session.containerTake();
                }
                break;
            case render::ContainerHitKind::Filter:
                if (click) {
                    session.containerSetFilter(hit.column);
                }
                break;
            case render::ContainerHitKind::TakeAll:
                if (click) {
                    session.armCommitPulse();
                    session.containerTakeAll();
                }
                break;
            case render::ContainerHitKind::QuantityLess:
                if (click) {
                    session.containerQuantityStep(-1);
                }
                break;
            case render::ContainerHitKind::QuantityMore:
                if (click) {
                    session.containerQuantityStep(1);
                }
                break;
            case render::ContainerHitKind::QuantityYes:
                if (click) {
                    session.containerQuantityAnswer(true);
                }
                break;
            case render::ContainerHitKind::QuantityNo:
                if (click) {
                    session.containerQuantityAnswer(false);
                }
                break;
            case render::ContainerHitKind::None:
                break;
        }
        return true;
    }
    if (session.tradeOpen() && !session.haggling()) {
        const render::TradeViewState page = session.tradeView();
        const render::TradeHit hit = render::tradeHitAt(page, frameWidth, frameHeight, px, py);
        if (!click) {
            if (hit.kind == render::TradeHitKind::Row) {
                session.tradePickRow(hit.column, hit.value);
            }
            return true;
        }
        switch (hit.kind) {
            case render::TradeHitKind::Row: {
                const bool again = hit.column == page.activeColumn &&
                                   hit.value == (hit.column == 0 ? page.leftCursor
                                                                 : page.rightCursor);
                session.tradePickRow(hit.column, hit.value);
                if (again) {
                    session.armCommitPulse();
                    (void)session.tradeCommit();
                }
                break;
            }
            case render::TradeHitKind::Buy:
                session.tradeSetColumn(0);
                break;
            case render::TradeHitKind::Sell:
                session.tradeSetColumn(1);
                break;
            case render::TradeHitKind::Filter:
                session.tradeSetFilter(hit.column);
                break;
            case render::TradeHitKind::Slider:
                session.tradeSetSlider(hit.value);
                break;
            case render::TradeHitKind::ConfirmYes:
                session.tradeConfirmAnswer(true);
                break;
            case render::TradeHitKind::ConfirmNo:
                session.tradeConfirmAnswer(false);
                break;
            case render::TradeHitKind::None:
                break;
        }
        return true;
    }
    if (session.talking() && !session.forging() && !session.haggling() && !session.tradeOpen()) {
        const int service = render::dialogueServiceAtPixel(session.dialogueView(), frameWidth,
                                                           frameHeight, px, py);
        if (service >= 0) {
            if (click) {
                session.armCommitPulse();
                session.chooseDialogueService(service);
            }
            return true;
        }
    }
    // ===== PHASE 15+ (LANE T): container, barter and service-row pointer -- end =====
    if (session.districtMapOpen()) {
        // PHASE 15+ LANE M: the local map and the passage confirm take no
        // clicks; the pointer only drives the ward page.
        if (session.passageConfirmOpen() ||
            session.mapView() == render::MapScreenView::Local) {
            return true;
        }
        // THE WARD MAP. mapPageLayout() is the same layout drawDistrictMap()
        // composes from -- map_view.hpp exposes it for exactly this reason
        // ("a mouse, a test and the scrolling arithmetic all need the same
        // answer the drawing used") -- so the viewport handed to mapPlaceAtPixel
        // is the viewport the plan was drawn through, not a second guess at it.
        const render::DistrictMapState plan = session.districtMapState();
        const render::MapPageLayout layout =
            render::mapPageLayout(frameWidth, frameHeight, plan);
        if (!layout.usable) {
            return false;
        }
        // UI-EA-SPEC sec. 4 violation #8: THE TAB ROW ANSWERS CLICKS NOW,
        // through the same setDistrictMapTab a digit presses -- the casebook's
        // own pattern, which this page took-and-dropped while its sibling
        // answered. Click-only, like the casebook's: a pointer crossing the
        // frame must not flip the detail pane.
        const int tab = render::mapTabAtPixel(plan, frameWidth, frameHeight, px, py);
        if (tab >= 0) {
            if (click && tab != static_cast<int>(plan.tab)) {
                session.armCommitPulse();  // rule 2: a tab step answers
                session.setDistrictMapTab(tab);
            }
            return true;
        }
        const int at = render::mapPlaceAtPixel(layout.viewport, px, py);
        if (at < 0) {
            // OFF THE PLAN IS NOT A MISS THAT FALLS THROUGH. A click on the
            // detail pane, the tab row or the frame is still a click ON THE
            // PAGE, and letting it reach pressed() would put a punch through a
            // full-screen map. Taken and dropped.
            return true;
        }
        const std::vector<render::MapPlace>& places = render::mapPlaces();
        if (at >= static_cast<int>(places.size())) {
            return true;
        }
        (void)session.selectDistrictMapPlace(places[static_cast<std::size_t>(at)].name);
        if (click) {
            // THE COMMIT VERB AT THE FOOT OF THE DETAIL PANE, which is what the
            // page prints and what ENTER and PadSouth already do: turn to face
            // it and put the map away. A click is a select-then-confirm, so a
            // player who only wants to look moves the pointer and does not
            // press. Contract (b): the commit beat.
            session.armCommitPulse();
            session.faceDistrictMapSelection();
        }
        return true;
    }
    if (session.courtOpen() && !session.pauseOpen()) {
        // JUSTICE BUILD. THE BENCH: hearingRowAtPixel is the exact inverse of
        // what drawHearingPage drew. Hover moves the same cursor the keys
        // move (and disarms an armed plea, as moving it always does); a click
        // is the same press ENTER makes on the row -- which ARMS a plea on
        // the first click and confirms it on the second, so a stray click
        // cannot plead either. Off the rows is still a click ON THE PAGE:
        // taken and dropped, never a punch through the court.
        const render::HearingPageState page = session.hearingPageState();
        const int at = render::hearingRowAtPixel(page, frameWidth, frameHeight, px, py);
        if (at >= 0) {
            if (at != page.cursor) {
                session.moveCourtCursor(at - page.cursor);
            }
            if (click) {
                session.chooseCourtRow();
            }
        }
        return true;
    }
    if (session.inCustody() && !session.pauseOpen()) {
        // The plate and the end rows: the pointer is taken and dropped; the
        // two rows are the keys' and the pad's.
        return true;
    }
    // ==== PHASE 15+ LANE F: THE OPTIONS PAGE. Hover puts the cursor on a
    // row, a click on the row under it is its ENTER; a click on a tab opens
    // the tab. Held still while a key is being listened for. ====
    if (session.optionsOpen()) {
        if (session.awaitingKey()) {
            return true;
        }
        const render::OptionsPageState page = session.optionsPageView();
        const int tabAt = render::optionsTabAtPixel(page, frameWidth, frameHeight, px, py);
        if (click && tabAt >= 0) {
            session.openOptionTab(static_cast<render::Session::OptionTab>(tabAt));
            return true;
        }
        const int at = render::optionsRowAtPixel(page, frameWidth, frameHeight, px, py);
        if (at >= 0) {
            const std::span<const int> rows = render::Session::optionTabRows(session.optionTab());
            if (static_cast<std::size_t>(at) < rows.size()) {
                const int flat = rows[static_cast<std::size_t>(at)];
                const bool already = session.optionCursor() == flat;
                session.pointOptionRow(flat);
                if (click && already) {
                    session.armCommitPulse();
                    session.chooseOption();
                }
            }
        }
        return true;
    }
    // ==== end PHASE 15+ LANE F ====
    if (session.keysOpen()) {
        // THE CONTROLS PAGE. keysRowAtPixel is the exact inverse of what
        // drawKeysPage drew (same composition, same whole-list plan, same
        // scroll). A row here is a reference, not a choice -- the number keys
        // only move the cursor (chooseVisibleTopic's own keysOpen_ rule) -- so
        // hover AND click both put the cursor on the row, through the same
        // moveTopicCursor a W press walks, and nothing else fires.
        const render::KeysPageState page = session.keysPageState();
        const int at = render::keysRowAtPixel(page, frameWidth, frameHeight, px, py);
        if (at >= 0 && at != page.cursor) {
            // The exact delta lands exactly: the keysOpen_ cursor wraps modulo
            // the list (wrapCursorAndPage), and |delta| < count here.
            session.moveTopicCursor(at - page.cursor);
        }
        return true;
    }
    if (session.journalIndexOpen()) {
        // PHASE 13: the index is keys and pad. A click on it lands on
        // nothing rather than on the casebook page drawn under it.
        return true;
    }
    if (session.frontPageOpen()) {
        // PHASE 14: the pause menu, the title and the SAVE / LOAD lists are
        // front pages, and frontPageRowAt is the same layout the frame drew.
        // Hover puts the cursor on a live row; a click on the row under the
        // cursor is that row's ENTER (and on an armed row, the second press
        // the question asks for).
        const render::FrontPageState view = session.frontPageView();
        const int row = render::frontPageRowAt(view, frameWidth, frameHeight, px, py);
        if (row < 0) {
            return true;
        }
        session.pointSavePageCursor(row);
        if (click && session.frontPageView().cursor == row) {
            session.armCommitPulse();
            session.chooseVisibleTopic(row);
        }
        return true;
    }
    if (session.casebookPageOpen()) {
        const render::CasebookPageState page = session.casebookPageState();
        // THE TAB ROW FIRST -- the ship note names it: LEFT/RIGHT worked and
        // clicking LEADS / THE CASE did nothing. Hover deliberately does NOT
        // switch the view (the tab row is not a cursor; a pointer crossing the
        // frame must not flip the detail pane), so this is click-only, through
        // the same cycleCasebookTab an arrow press turns.
        const int tab = render::casebookTabAtPixel(page, frameWidth, frameHeight, px, py);
        if (tab >= 0) {
            if (click && tab != static_cast<int>(page.tab)) {
                session.armCommitPulse();  // rule 2: a tab step answers
                session.cycleCasebookTab(tab - static_cast<int>(page.tab));
            }
            return true;
        }
        const int at = render::casebookLeadAtPixel(page, frameWidth, frameHeight, px, py);
        if (at < 0) {
            return true;
        }
        if (page.tab == render::CasebookTab::Cases) {
            // THE PULL PACK: the pointer on a LEAD while the shelf is up is
            // the pointer asking for the leads -- step the view back first,
            // so the click commits the lead it landed on and not the shelf
            // row the keyboard cursor happened to be resting on.
            if (!click) {
                return true;
            }
            session.cycleCasebookTab(static_cast<int>(render::CasebookTab::Leads) -
                                     static_cast<int>(page.tab));
        }
        session.setCasebookCursor(at);
        if (click) {
            session.armCommitPulse();  // contract (b): the commit beat
            session.commitCasebookLead();
        }
        return true;
    }
    if (session.casebookOpen()) {
        // THE TILED MENU -- the three top tiles plus the unfocused Journal
        // band (Journal FOCUS is the composed book page, handled above). The
        // state handed to the hit-test is assembled from the same four public
        // views drawFrame assembles its own from; only list geometry is read
        // (topics, cursor, page, the Journal's prose, an open letter), so the
        // focus eases and the alert routing the drawing also carries cannot
        // move a row.
        render::MenuTileState tiles;
        tiles.open = true;
        tiles.character = session.characterPanelView();
        tiles.inspect = session.inspectPaneView();
        tiles.map = session.mapPanelView();
        tiles.letters = session.lettersPanelView();
        tiles.journal = session.journalPanelView();
        tiles.focus = session.menuFocus();
        const render::MenuTileHit hit =
            render::menuTileHitAtPixel(tiles, frameWidth, frameHeight, px, py);
        if (hit.tile < 0) {
            // The frame, a rule, a divider: on the page, not on a tile.
            return true;
        }
        if (hit.tile == render::kMenuFocusJournal) {
            // FOCUSING THE JOURNAL SWAPS THE WHOLE SURFACE (casebookPageOpen
            // becomes true and the composed book replaces the tiles), so it is
            // a CLICK verb, never a hover one -- a pointer drifting across the
            // bottom band must not tear the screen out from under itself.
            if (click) {
                session.setMenuFocus(render::kMenuFocusJournal);
            }
            return true;
        }
        // HOVER FOCUSES THE TILE UNDER THE POINTER -- Session's own
        // setMenuFocus, the same focus state the bumpers cycle, so there is
        // no second focus the pad cannot see.
        session.setMenuFocus(hit.tile);
        if (hit.row >= 0) {
            const render::DialogueViewState& view = hit.tile == render::kMenuFocusCharacter
                                                        ? tiles.character
                                                    : hit.tile == render::kMenuFocusMap
                                                        ? tiles.map
                                                        : tiles.letters;
            if (hit.row != view.cursor) {
                // The same wrap-by-delta a held arrow walks; exact for
                // |delta| < count.
                session.moveTopicCursor(hit.row - view.cursor);
            }
            if (click) {
                // The commit: opens a letter under the pointer; on the
                // Character and Chart tiles chooseTopic is the same honest
                // read-only no-op a number press is.
                session.chooseTopic(static_cast<std::size_t>(hit.row));
            }
        } else if (hit.more && click) {
            session.nextTopicPage();
        }
        return true;
    }
    if (session.picking()) {
        // THE WIRE. Not a composed page -- the lock is one HUD row (a mode,
        // hud.cpp's own ruling) -- so there is no geometry to invert. The
        // pointer's verbs mirror the keys the row advertises: a click PROBES,
        // exactly what SPACE does, and the wheel already walks the pick
        // through route_menu_key's QuickPrev/QuickNext. Off the row or on it,
        // the click stays on the mode.
        if (click) {
            session.probeLock();
        }
        return true;
    }
    if (session.stripCardOpen()) {
        // UI-EA-SPEC 1.7, joined at integration: the pause stack (pause,
        // wait, options, grimoire) draws as PAGES' composed card now, so the
        // pointer inverts THAT composition -- creationPageHitTest off the
        // same stripCard() the frame drew -- not the old strip-band geometry,
        // which no longer matches anything on screen. The verbs mirror the
        // keyboard router above, exactly: hover walks the cursor by delta,
        // a click is select-then-confirm with the commit beat, and a click
        // on the BACK keycap is the ESC it prints. The card's unselectable
        // `+N` row reports no hit; `0` still turns the page.
        const render::CreationPage card = session.stripCard();
        const render::CreationHit hit =
            render::creationPageHitTest(card, frameWidth, frameHeight, px, py);
        if (hit.zone == render::CreationHit::Zone::Back) {
            if (click) {
                session.closeConversation();
            }
            return true;
        }
        if (hit.zone == render::CreationHit::Zone::Row) {
            const int delta = hit.index - card.cursor;
            if (delta != 0) {
                if (session.waitOpen()) {
                    session.moveWaitCursor(delta);
                } else if (session.pauseOpen()) {
                    session.movePauseCursor(delta);
                } else if (session.grimoireOpen()) {
                    session.moveGrimoireCursor(delta);
                } else {
                    session.moveOptionCursor(delta);
                }
            }
            if (click) {
                session.armCommitPulse();  // contract (b): the commit beat
                if (session.waitOpen()) {
                    session.chooseWaitRow(session.waitCursor() -
                                          session.waitPage() * render::kTopicPageSize);
                } else if (session.pauseOpen()) {
                    session.choosePause();
                } else if (session.grimoireOpen()) {
                    session.chooseGrimoireRow(session.grimoireCursor() -
                                              session.grimoirePage() * render::kTopicPageSize);
                } else {
                    session.chooseOption();
                }
            }
        }
        // On the page is on the page: a miss must not swing a fist through
        // the card.
        return true;
    }
    if (session.talking()) {
        // ONE PAGE LEFT ON THE WIDGET: a live conversation still draws its
        // list through drawDialogue's bottom band, so dialogueTopicAtPixel
        // is its mouse. The pause stack that used to share this branch now
        // draws as the composed card and is inverted above.
        const render::DialogueViewState view = session.dialogueView();
        if (view.haggling || view.forging || view.letter) {
            // The counter, the workbench and an open letter stay modal for
            // now: the band's body is not the topic list there, and a click
            // must still not swing a fist through the panel.
            return true;
        }
        const render::DialogueTopicHit hit =
            render::dialogueTopicAtPixel(view, frameWidth, frameHeight, px, py);
        if (hit.more) {
            // The 0 MORE row: a click turns the page, exactly what 0 does.
            if (click) {
                if (session.waitOpen()) {
                    session.nextWaitPage();
                } else if (session.grimoireOpen()) {
                    session.nextGrimoirePage();
                } else {
                    session.nextTopicPage();
                }
            }
            return true;
        }
        if (hit.index < 0) {
            return true;
        }
        // HOVER MIRRORS THE CURSOR -- the same per-page move a D-pad press
        // makes, by exact delta (every one of these cursors wraps modulo its
        // own count, and |delta| < count). Only when it actually moves, so a
        // resting pointer costs nothing and cannot, say, disarm QUIT.
        const int delta = hit.index - view.cursor;
        if (delta != 0) {
            if (session.waitOpen()) {
                session.moveWaitCursor(delta);
            } else if (session.pauseOpen()) {
                session.movePauseCursor(delta);
            } else if (session.grimoireOpen()) {
                session.moveGrimoireCursor(delta);
            } else if (session.optionsOpen()) {
                session.moveOptionCursor(delta);
            } else {
                session.moveTopicCursor(delta);
            }
        }
        if (click) {
            // A CLICK IS SELECT-THEN-CONFIRM (the map's own rule): the commit
            // is each page's ENTER -- pass the hours, ready the crafting,
            // fire the pause row, nudge or arm the option, say the thing.
            // Contract (b): the commit beat, the same arm the keyboard's
            // confirm gets.
            session.armCommitPulse();
            if (session.waitOpen()) {
                session.chooseWaitRow(hit.slot);
            } else if (session.grimoireOpen()) {
                session.chooseGrimoireRow(hit.slot);
            } else if (session.optionsOpen()) {
                session.chooseOption();
            } else {
                session.chooseVisibleTopic(hit.slot);
            }
        }
        return true;
    }
    // ANY PAGE STILL WITHOUT ITS OWN HIT-TEST STAYS MODAL: a click lands on
    // the page and stops there rather than swinging a fist at somebody
    // through it. After the pointer pass this is the closing tail of an
    // animation and nothing else.
    return pointer_page_open(session);
}

// ---------------------------------------------------------------------------
// SDL <-> this game's own key vocabulary
// ---------------------------------------------------------------------------
//
// granadad-render owns the bindings, the hold-or-toggle modifiers, the stick
// deadzones and the settings file, and it does all of that without one SDL
// include -- see render/controls.hpp on why. What is left in this file is the
// translation, and it is a table.
//
// SCANCODES, NOT KEYCODES, for anything held. A scancode is a PHYSICAL key, so
// WASD stays where the fingers are on an AZERTY or Dvorak layout instead of
// scattering itself across the board. Keycodes would make "W" mean the letter,
// which is the wrong question for a movement key.
//
// VERIFICATION GAP (#77): THIS TABLE IS NOT TESTED. Everything downstream of it
// is -- render/controls.hpp's binding table, the modifiers, the pad and the
// settings file all have cases in tests/test_controls.cpp, and every verb it
// dispatches to has cases of its own. What no case covers is whether
// SDL_SCANCODE_W actually arrives here as Key::W. That is a smaller hole than
// the one S3 left ("NOTHING TESTS THIS SWITCH", three hundred lines of game
// logic), but it is the same KIND of hole and it is still open: closing it needs
// an SDL harness, not another case.

struct ScanRow {
    render::Key key;
    SDL_Scancode scancode;
};

constexpr ScanRow kScanTable[] = {
    {render::Key::A, SDL_SCANCODE_A},
    {render::Key::B, SDL_SCANCODE_B},
    {render::Key::C, SDL_SCANCODE_C},
    {render::Key::D, SDL_SCANCODE_D},
    {render::Key::E, SDL_SCANCODE_E},
    {render::Key::F, SDL_SCANCODE_F},
    {render::Key::G, SDL_SCANCODE_G},
    {render::Key::H, SDL_SCANCODE_H},
    {render::Key::I, SDL_SCANCODE_I},
    {render::Key::J, SDL_SCANCODE_J},
    {render::Key::K, SDL_SCANCODE_K},
    {render::Key::L, SDL_SCANCODE_L},
    {render::Key::M, SDL_SCANCODE_M},
    {render::Key::N, SDL_SCANCODE_N},
    {render::Key::O, SDL_SCANCODE_O},
    {render::Key::P, SDL_SCANCODE_P},
    {render::Key::Q, SDL_SCANCODE_Q},
    {render::Key::R, SDL_SCANCODE_R},
    {render::Key::S, SDL_SCANCODE_S},
    {render::Key::T, SDL_SCANCODE_T},
    {render::Key::U, SDL_SCANCODE_U},
    {render::Key::V, SDL_SCANCODE_V},
    {render::Key::W, SDL_SCANCODE_W},
    {render::Key::X, SDL_SCANCODE_X},
    {render::Key::Y, SDL_SCANCODE_Y},
    {render::Key::Z, SDL_SCANCODE_Z},
    {render::Key::Num0, SDL_SCANCODE_0},
    {render::Key::Num1, SDL_SCANCODE_1},
    {render::Key::Num2, SDL_SCANCODE_2},
    {render::Key::Num3, SDL_SCANCODE_3},
    {render::Key::Num4, SDL_SCANCODE_4},
    {render::Key::Num5, SDL_SCANCODE_5},
    {render::Key::Num6, SDL_SCANCODE_6},
    {render::Key::Num7, SDL_SCANCODE_7},
    {render::Key::Num8, SDL_SCANCODE_8},
    {render::Key::Num9, SDL_SCANCODE_9},
    {render::Key::F1, SDL_SCANCODE_F1},
    {render::Key::F2, SDL_SCANCODE_F2},
    {render::Key::F3, SDL_SCANCODE_F3},
    {render::Key::F4, SDL_SCANCODE_F4},
    {render::Key::F5, SDL_SCANCODE_F5},
    {render::Key::F6, SDL_SCANCODE_F6},
    {render::Key::F7, SDL_SCANCODE_F7},
    {render::Key::F8, SDL_SCANCODE_F8},
    {render::Key::F9, SDL_SCANCODE_F9},
    {render::Key::F10, SDL_SCANCODE_F10},
    {render::Key::F11, SDL_SCANCODE_F11},
    {render::Key::F12, SDL_SCANCODE_F12},
    {render::Key::Up, SDL_SCANCODE_UP},
    {render::Key::Down, SDL_SCANCODE_DOWN},
    {render::Key::Left, SDL_SCANCODE_LEFT},
    {render::Key::Right, SDL_SCANCODE_RIGHT},
    {render::Key::Space, SDL_SCANCODE_SPACE},
    {render::Key::Enter, SDL_SCANCODE_RETURN},
    {render::Key::Escape, SDL_SCANCODE_ESCAPE},
    {render::Key::Tab, SDL_SCANCODE_TAB},
    {render::Key::Backspace, SDL_SCANCODE_BACKSPACE},
    {render::Key::LeftShift, SDL_SCANCODE_LSHIFT},
    {render::Key::RightShift, SDL_SCANCODE_RSHIFT},
    {render::Key::LeftCtrl, SDL_SCANCODE_LCTRL},
    {render::Key::RightCtrl, SDL_SCANCODE_RCTRL},
    {render::Key::LeftAlt, SDL_SCANCODE_LALT},
    {render::Key::RightAlt, SDL_SCANCODE_RALT},
    {render::Key::Minus, SDL_SCANCODE_MINUS},
    {render::Key::Equals, SDL_SCANCODE_EQUALS},
    {render::Key::Comma, SDL_SCANCODE_COMMA},
    {render::Key::Period, SDL_SCANCODE_PERIOD},
    {render::Key::Slash, SDL_SCANCODE_SLASH},
    {render::Key::Semicolon, SDL_SCANCODE_SEMICOLON},
    {render::Key::Apostrophe, SDL_SCANCODE_APOSTROPHE},
    {render::Key::LeftBracket, SDL_SCANCODE_LEFTBRACKET},
    {render::Key::RightBracket, SDL_SCANCODE_RIGHTBRACKET},
    {render::Key::Backslash, SDL_SCANCODE_BACKSLASH},
    {render::Key::Grave, SDL_SCANCODE_GRAVE},
    {render::Key::PageUp, SDL_SCANCODE_PAGEUP},
    {render::Key::PageDown, SDL_SCANCODE_PAGEDOWN},
};

struct PadRow {
    render::Key key;
    SDL_GamepadButton button;
};

constexpr PadRow kPadTable[] = {
    {render::Key::PadSouth, SDL_GAMEPAD_BUTTON_SOUTH},
    {render::Key::PadEast, SDL_GAMEPAD_BUTTON_EAST},
    {render::Key::PadWest, SDL_GAMEPAD_BUTTON_WEST},
    {render::Key::PadNorth, SDL_GAMEPAD_BUTTON_NORTH},
    {render::Key::PadLeftBumper, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
    {render::Key::PadRightBumper, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
    {render::Key::PadLeftStick, SDL_GAMEPAD_BUTTON_LEFT_STICK},
    {render::Key::PadRightStick, SDL_GAMEPAD_BUTTON_RIGHT_STICK},
    {render::Key::PadStart, SDL_GAMEPAD_BUTTON_START},
    {render::Key::PadBack, SDL_GAMEPAD_BUTTON_BACK},
    {render::Key::PadUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
    {render::Key::PadDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
    {render::Key::PadLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
    {render::Key::PadRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
};

[[nodiscard]] render::Key key_of_scancode(SDL_Scancode code) {
    for (const ScanRow& row : kScanTable) {
        if (row.scancode == code) {
            return row.key;
        }
    }
    return render::Key::None;
}

[[nodiscard]] SDL_Scancode scancode_of_key(render::Key key) {
    for (const ScanRow& row : kScanTable) {
        if (row.key == key) {
            return row.scancode;
        }
    }
    return SDL_SCANCODE_UNKNOWN;
}

[[nodiscard]] render::Key key_of_pad_button(Uint8 button) {
    for (const PadRow& row : kPadTable) {
        if (static_cast<Uint8>(row.button) == button) {
            return row.key;
        }
    }
    return render::Key::None;
}

[[nodiscard]] render::Key key_of_mouse_button(Uint8 button) {
    switch (button) {
        case SDL_BUTTON_LEFT:
            return render::Key::MouseLeft;
        case SDL_BUTTON_RIGHT:
            return render::Key::MouseRight;
        case SDL_BUTTON_MIDDLE:
            return render::Key::MouseMiddle;
        case SDL_BUTTON_X1:
            return render::Key::MouseX1;
        case SDL_BUTTON_X2:
            return render::Key::MouseX2;
        default:
            return render::Key::None;
    }
}

/// #80. A letter, a space, a hyphen or an apostrophe off a Key -- everything
/// CreationFlow::typeNameChar accepts, and nothing it does not. Shift is not
/// read: the name field stores everything upper-case regardless of case, the
/// same way the rest of this game's font draws lower-case as upper-case, so
/// there is nothing a shifted key would change.
[[nodiscard]] char name_char_of_key(render::Key key) noexcept {
    if (key >= render::Key::A && key <= render::Key::Z) {
        return static_cast<char>('A' + (static_cast<int>(key) - static_cast<int>(render::Key::A)));
    }
    if (key == render::Key::Space) {
        return ' ';
    }
    if (key == render::Key::Minus) {
        return '-';
    }
    if (key == render::Key::Apostrophe) {
        return '\'';
    }
    return '\0';
}

/// Is this key down right now? Keyboard, mouse or pad -- so a movement key can
/// be rebound to any of the three and the held-key sweep below does not care
/// which it got.
[[nodiscard]] bool key_is_down(render::Key key, const bool* keyboard, Uint32 mouseButtons,
                               SDL_Gamepad* pad) {
    if (key == render::Key::None) {
        return false;
    }
    const SDL_Scancode code = scancode_of_key(key);
    if (code != SDL_SCANCODE_UNKNOWN) {
        return keyboard != nullptr && keyboard[code];
    }
    switch (key) {
        case render::Key::MouseLeft:
            return (mouseButtons & SDL_BUTTON_LMASK) != 0;
        case render::Key::MouseRight:
            return (mouseButtons & SDL_BUTTON_RMASK) != 0;
        case render::Key::MouseMiddle:
            return (mouseButtons & SDL_BUTTON_MMASK) != 0;
        case render::Key::MouseX1:
            return (mouseButtons & SDL_BUTTON_X1MASK) != 0;
        case render::Key::MouseX2:
            return (mouseButtons & SDL_BUTTON_X2MASK) != 0;
        default:
            break;
    }
    if (pad != nullptr) {
        for (const PadRow& row : kPadTable) {
            if (row.key == key) {
                return SDL_GetGamepadButton(pad, row.button);
            }
        }
    }
    return false;
}

/// True when either binding of this action is held.
[[nodiscard]] bool action_is_down(const render::ControlSettings& controls, render::Action action,
                                  const bool* keyboard, Uint32 mouseButtons, SDL_Gamepad* pad) {
    const std::size_t index = static_cast<std::size_t>(action);
    return key_is_down(controls.primary[index], keyboard, mouseButtons, pad) ||
           key_is_down(controls.secondary[index], keyboard, mouseButtons, pad);
}

// ---------------------------------------------------------------------------
// #93. ONE DISPATCH, THREE DEVICES -- controller, mouse and keyboard parity
// ---------------------------------------------------------------------------
//
// WHAT WAS WRONG. run_creation_window() opened with SDL_Init(SDL_INIT_VIDEO)
// and read SDL_EVENT_KEY_DOWN. That is the whole story: the first screen of the
// game could not be driven by a pad at all -- the subsystem was not even
// initialised -- and the mouse did nothing whatsoever. A player who picked up a
// controller to start a new game got a window that ignored them.
//
// WHAT THIS IS. Every device funnels into ONE function, creation_input(), which
// is the only place that knows what a key MEANS on this screen. A keyboard
// arrow, a d-pad press, a left-stick push and a mouse click on a row all end up
// calling the same CreationFlow method with the same argument. Parity is not
// three parallel handlers kept in sync by discipline; it is one handler with
// three doors into it, so a verb cannot exist for one device and not another.
//
// AND THE POINTER MIRRORS THE CURSOR rather than running beside it. Hovering a
// row calls the same set*Cursor() a d-pad press would; there is no second
// "hovered" highlight the keyboard cannot see and no way for the two to
// disagree about which row is live. That is why CreationFlow grew clamping
// setters (creation.hpp) instead of this file keeping a pointer-row of its own.

/// A digit key, 1-9, or 0 for anything else. DIRECT SELECT is the reference's
/// own idiom -- "Numbered rows, direct-select" -- and the numbers the screen
/// prints beside its rows have to actually do something or they are decoration.
[[nodiscard]] int creation_digit_of_key(render::Key key) noexcept {
    if (key >= render::Key::Num1 && key <= render::Key::Num9) {
        return 1 + (static_cast<int>(key) - static_cast<int>(render::Key::Num1));
    }
    return 0;
}

/// What a key MEANS here, whatever device it arrived from. The pad's face
/// buttons take the platform-conventional roles (south confirms, east backs
/// out) and the d-pad doubles the arrows; WASD doubles them too, because this
/// screen is the one place in the game where a player may not yet have found
/// the arrow keys.
enum class CreationVerb : std::uint8_t { None, Up, Down, Left, Right, Confirm, Cancel };

[[nodiscard]] CreationVerb creation_verb_of_key(render::Key key) noexcept {
    switch (key) {
        case render::Key::Up:
        case render::Key::W:
        case render::Key::PadUp:
            return CreationVerb::Up;
        case render::Key::Down:
        case render::Key::S:
        case render::Key::PadDown:
            return CreationVerb::Down;
        case render::Key::Left:
        case render::Key::A:
        case render::Key::PadLeft:
            return CreationVerb::Left;
        case render::Key::Right:
        case render::Key::D:
        case render::Key::PadRight:
            return CreationVerb::Right;
        case render::Key::Enter:
        case render::Key::Space:
        case render::Key::PadSouth:
        case render::Key::PadStart:
            return CreationVerb::Confirm;
        case render::Key::Escape:
        case render::Key::PadEast:
        case render::Key::PadBack:
            return CreationVerb::Cancel;
        default:
            return CreationVerb::None;
    }
}

/// Did this key come off a PAD? The on-screen keyboard is opened by that fact
/// and by nothing else, which is what keeps a typing player from ever seeing
/// it: a keyboard ENTER on the NAME row opens text entry exactly as it always
/// did, and only a pad confirm opens the grid as well.
[[nodiscard]] bool creation_key_is_pad(render::Key key) noexcept {
    switch (key) {
        case render::Key::PadSouth:
        case render::Key::PadEast:
        case render::Key::PadWest:
        case render::Key::PadNorth:
        case render::Key::PadStart:
        case render::Key::PadBack:
        case render::Key::PadUp:
        case render::Key::PadDown:
        case render::Key::PadLeft:
        case render::Key::PadRight:
            return true;
        default:
            return false;
    }
}

/// One input, applied. Returns false when the player asked to leave the screen
/// entirely (cancel at the front door), which is the one thing the flow itself
/// has no way to express.
bool creation_input(render::CreationFlow& flow, render::Key key) {
    // TEXT ENTRY OWNS THE INPUT WHOLE, on every device -- the same rule the
    // options page's own awaitingKey() keeps for a binding. WASD have to be
    // letters here, not arrows, which is exactly why this branch comes first.
    // PHASE 15+ LANE C: on the quick starts' sheet AND the guided NAME step.
    if (flow.editingName()) {
        // THE ON-SCREEN KEYBOARD, WHEN IT IS UP, OWNS THE INPUT IN ITS TURN.
        // Nested inside text entry rather than beside it, because it is the
        // name field's own grid and not a seventh step of the flow.
        if (flow.oskOpen()) {
            switch (key) {
                case render::Key::Up:
                case render::Key::PadUp:
                    flow.moveOskCursor(0, -1);
                    return true;
                case render::Key::Down:
                case render::Key::PadDown:
                    flow.moveOskCursor(0, 1);
                    return true;
                case render::Key::Left:
                case render::Key::PadLeft:
                    flow.moveOskCursor(-1, 0);
                    return true;
                case render::Key::Right:
                case render::Key::PadRight:
                    flow.moveOskCursor(1, 0);
                    return true;
                case render::Key::PadSouth:
                    flow.commitOsk();
                    return true;
                case render::Key::PadWest:
                    flow.backspaceName();
                    return true;
                case render::Key::PadStart:
                case render::Key::Enter:
                    // THE COMMIT VERB AT THE FOOT, pressed. Puts the keyboard
                    // away and closes text entry with the name kept -- which is
                    // exactly what chooseCustomizeRow() on the NAME row does.
                    flow.closeOsk();
                    flow.commitNameEntry();
                    return true;
                case render::Key::PadEast:
                case render::Key::Escape:
                    flow.closeOsk();
                    flow.backToOrigin();
                    return true;
                default:
                    break;
            }
            // A REAL KEYSTROKE STILL TYPES, and typeNameChar() puts the grid
            // away as it goes. Somebody who reaches for the keyboard mid-way
            // gets the keyboard.
            const char typedOnGrid = name_char_of_key(key);
            if (typedOnGrid != '\0') {
                flow.typeNameChar(typedOnGrid);
            }
            return true;
        }
        if (key == render::Key::PadSouth || key == render::Key::PadStart) {
            // A PAD ASKING TO TYPE GETS SOMETHING IT CAN TYPE WITH. Before this
            // the same press closed text entry again, which is why a pad-only
            // player could reach the NAME row and never put a glyph in it.
            flow.openOsk();
            return true;
        }
        if (key == render::Key::Enter) {
            flow.commitNameEntry();
            return true;
        }
        if (key == render::Key::Escape || key == render::Key::PadEast) {
            flow.backToOrigin();
            return true;
        }
        if (key == render::Key::Backspace || key == render::Key::PadWest) {
            flow.backspaceName();
            return true;
        }
        const char typed = name_char_of_key(key);
        if (typed != '\0') {
            flow.typeNameChar(typed);
        }
        return true;
    }

    const CreationVerb verb = creation_verb_of_key(key);
    const int digit = creation_digit_of_key(key);
    const render::CreationStep step = flow.step();

    if (step == render::CreationStep::Origin) {
        // UI-EA-SPEC sec. 4 violation #7: ESC AT THE DOOR ARMS BEFORE IT
        // LEAVES. One slip of the universal back key used to close the whole
        // window unarmed -- the exact "eats your evening once and is never
        // trusted again" the in-world quit already asks twice about. First
        // ESC arms (the page prints `ESC AGAIN - LEAVE` off flow.quitArmed(),
        // PAGES' row copy); a second in a row leaves; any other press is a
        // change of mind and disarms, the pause menu's own movePauseCursor
        // manners.
        switch (verb) {
            case CreationVerb::Up:
                flow.disarmQuit();
                flow.moveOriginCursor(-1);
                return true;
            case CreationVerb::Down:
                flow.disarmQuit();
                flow.moveOriginCursor(1);
                return true;
            case CreationVerb::Confirm:
                flow.disarmQuit();
                flow.chooseOrigin();
                return true;
            case CreationVerb::Cancel:
                if (!flow.quitArmed()) {
                    flow.armQuit();
                    return true;
                }
                return false;
            default:
                break;
        }
        if (digit > 0 && digit <= static_cast<int>(render::originTemplates().size())) {
            flow.disarmQuit();
            flow.setOriginCursor(digit - 1);
            flow.chooseOrigin();
        }
        return true;
    }

    // ---- PHASE 15+ LANE C: the step bar and the guided steps ---------------
    if (flow.guidedStage().has_value()) {
        if (key == render::Key::Q || key == render::Key::PageUp ||
            key == render::Key::PadLeftBumper) {
            flow.stepBar(-1);
            return true;
        }
        if (key == render::Key::E || key == render::Key::PageDown ||
            key == render::Key::PadRightBumper) {
            flow.stepBar(1);
            return true;
        }
    }
    if (step == render::CreationStep::Name || step == render::CreationStep::Homeland ||
        step == render::CreationStep::Omen || step == render::CreationStep::Custom ||
        step == render::CreationStep::Review) {
        switch (verb) {
            case CreationVerb::Up:
                flow.moveGuidedCursor(-1);
                return true;
            case CreationVerb::Down:
                flow.moveGuidedCursor(1);
                return true;
            case CreationVerb::Left:
                flow.adjustGuided(-1);
                return true;
            case CreationVerb::Right:
                flow.adjustGuided(1);
                return true;
            case CreationVerb::Confirm:
                flow.chooseGuided();
                // A PAD that opened text entry gets the on-screen keyboard
                // with it, the sheet's own rule.
                if (creation_key_is_pad(key) && flow.editingName()) {
                    flow.openOsk();
                }
                return true;
            case CreationVerb::Cancel:
                flow.back();
                return true;
            default:
                break;
        }
        // The builder's rows carry no numbers (twenty-seven of them); every
        // other guided list's do.
        if (digit > 0 && step != render::CreationStep::Custom) {
            flow.setGuidedCursor(digit - 1);
            if (flow.guidedCursor() == digit - 1) {
                flow.chooseGuided();
            }
        }
        return true;
    }
    // ---- end PHASE 15+ LANE C -------------------------------------------------

    if (step == render::CreationStep::Calling || step == render::CreationStep::Quiz ||
        step == render::CreationStep::Background) {
        switch (verb) {
            case CreationVerb::Up:
                flow.moveChoiceCursor(-1);
                return true;
            case CreationVerb::Down:
                flow.moveChoiceCursor(1);
                return true;
            case CreationVerb::Confirm:
                flow.chooseChoice();
                return true;
            case CreationVerb::Cancel:
                flow.back();
                return true;
            default:
                break;
        }
        if (digit > 0) {
            // DIRECT SELECT. The row numbers are printed; pressing one picks
            // that row and commits it, which is what a printed number means in
            // this register. setChoiceCursor clamps, so a digit past the end of
            // a five-answer question moves nothing and commits nothing new.
            flow.setChoiceCursor(digit - 1);
            if (flow.choiceCursor() == digit - 1) {
                flow.chooseChoice();
            }
        }
        return true;
    }

    // The sheet.
    switch (verb) {
        case CreationVerb::Up:
            flow.moveCustomizeCursor(-1);
            return true;
        case CreationVerb::Down:
            flow.moveCustomizeCursor(1);
            return true;
        case CreationVerb::Left:
            flow.adjustCustomizeRow(-1);
            return true;
        case CreationVerb::Right:
            flow.adjustCustomizeRow(1);
            return true;
        case CreationVerb::Confirm:
            flow.chooseCustomizeRow();
            // WHICHEVER ROW OPENED TEXT ENTRY -- NAME directly, or BEGIN
            // refusing a blank name and putting the cursor there -- a PAD that
            // opened it gets the on-screen keyboard with it, in the same press.
            // A keyboard confirm does not, and that is the whole of the "a
            // typist never sees it" rule at this end.
            if (creation_key_is_pad(key) && flow.editingName()) {
                flow.openOsk();
            }
            return true;
        case CreationVerb::Cancel:
            flow.backToOrigin();
            return true;
        default:
            return true;
    }
}

// ---------------------------------------------------------------------------
// THE DEMO'S FIRST BEAT: the character screen, walked
// ---------------------------------------------------------------------------
//
// THE BRIEF'S FIRST BEAT IS THE QUIZ, and the quiz lives on the FIRST window a
// launch opens, not on the world one. So the demo needs a driver here too --
// separate from the world's DemoDirector for exactly the reason PadDriver is
// separate from PadDriver: this window runs its own SDL_Init/SDL_Quit pair and
// its own flow object, and nothing survives between them.
//
// A STATE MACHINE, NOT A KEY LIST. The obvious version -- "Down, Enter, Enter,
// Enter, ..." -- is a second, silent description of how many questions the quiz
// has and how many rows the sheet has, and it goes wrong the day content adds a
// question. This looks at the flow each tick and decides the next key from what
// is actually on screen, which is what a player does. It presses NOTHING the
// keyboard cannot press: every key goes through creation_input(), the same call
// SDL_EVENT_KEY_DOWN makes.
//
// PACED. The first three questions are answered slowly, with the cursor visibly
// walking to the answer first, because the beat being shown is AN ANSWER'S
// CONSEQUENCE LANDING -- the four meters stepping as each one commits. The
// remaining seven go by at a reading pace: this is a taste of the flow, not the
// whole flow, and a demo that sat through ten identical questions would lose
// the room before it reached the ward.
struct CreationReel {
    /// The name typed into the sheet. THE GAME'S OWN WORD for the player --
    /// DOCKS-GAZETTEER calls the protagonist the Wielder -- so the demo invents
    /// no name any more than it invents a place.
    static constexpr const char* kName = "WIELDER";

    bool active = false;
    int wait = 0;
    int answered = 0;
    std::size_t nameAt = 0;
    bool nameDone = false;
    bool onBegin = false;
    int guard = 0;

    /// One frame's worth. Returns the key to press, or None.
    [[nodiscard]] render::Key next(const render::CreationFlow& flow) {
        if (!active || flow.done()) {
            return render::Key::None;
        }
        if (wait > 0) {
            --wait;
            return render::Key::None;
        }
        // A HARD CEILING. A flow that somehow stopped answering to keys must
        // not spin the reel forever with a window open and nothing happening;
        // past this the demo simply stops driving and the screen is the
        // player's, which is a visible failure rather than a hang.
        if (++guard > 4000) {
            active = false;
            return render::Key::None;
        }
        switch (flow.step()) {
            case render::CreationStep::Origin:
                // PHASE 15+ LANE C: row 0 is MAKE YOUR OWN.
                if (flow.originCursor() != 0) {
                    wait = 26;
                    return render::Key::Up;
                }
                wait = 60;
                return render::Key::Enter;
            // PHASE 15+ LANE C: name it, take the first homeland and omen,
            // ANSWER FOR YOURSELF on the roster, BEGIN off the review.
            case render::CreationStep::Name:
                if (!nameDone) {
                    break;  // the text-entry path below
                }
                wait = 30;
                return render::Key::E;
            case render::CreationStep::Homeland:
            case render::CreationStep::Omen:
                wait = 40;
                return render::Key::Enter;
            case render::CreationStep::Review:
                if (flow.guidedCursor() != render::kGuidedStageCount) {
                    // BEGIN is the last row; the cursor lands on it when the
                    // build is whole.
                    wait = 22;
                    return render::Key::Down;
                }
                wait = 50;
                return render::Key::Enter;
            case render::CreationStep::Custom:
                wait = 22;
                return render::Key::Escape;
            case render::CreationStep::Quiz: {
                const bool slow = answered < 3;
                if (slow && flow.choiceCursor() != answered % 3) {
                    wait = 22;
                    return render::Key::Down;
                }
                ++answered;
                wait = slow ? 78 : 26;
                return render::Key::Enter;
            }
            case render::CreationStep::Calling:
                // PHASE 15+ LANE C: walk to ANSWER FOR YOURSELF, the row
                // after the nine trades.
                if (flow.choiceCursor() !=
                    static_cast<int>(flow.callings().callings().size())) {
                    wait = 22;
                    return render::Key::Up;
                }
                wait = 40;
                return render::Key::Enter;
            case render::CreationStep::Background:
                wait = 22;
                return render::Key::Enter;
            case render::CreationStep::Customize:
                break;
        }
        if (flow.editingName()) {
            if (nameAt < std::strlen(kName)) {
                const char c = kName[nameAt++];
                wait = 7;
                return static_cast<render::Key>(
                    static_cast<int>(render::Key::A) + (c - 'A'));
            }
            nameDone = true;
            wait = 40;
            return render::Key::Enter;
        }
        if (!nameDone) {
            // The cursor lands on NAME (row 0) when the sheet opens, and ENTER
            // on that row is what opens text entry.
            wait = 34;
            return render::Key::Enter;
        }
        if (!onBegin) {
            // BEGIN IS THE LAST ROW and the cursor wraps, so ONE press of UP
            // from NAME reaches it whatever the sheet's length -- which is the
            // whole reason this is a state machine and not a count of Downs.
            onBegin = true;
            wait = 46;
            return render::Key::Up;
        }
        wait = 30;
        return render::Key::Enter;
    }
};

/// A pointer at (px, py) in FRAMEBUFFER pixels. `click` false is a hover, which
/// moves the cursor and nothing else.
bool creation_pointer(render::CreationFlow& flow, int frameWidth, int frameHeight, int px, int py,
                      bool click) {
    const render::CreationHit hit = render::creationHitTest(flow, frameWidth, frameHeight, px, py);
    switch (hit.zone) {
        case render::CreationHit::Zone::Row:
            // HOVER MIRRORS THE CURSOR. Same setter a d-pad press reaches, so
            // there is exactly one live row on this screen and every device
            // agrees which one it is.
            if (flow.oskOpen()) {
                // The grid reads ACROSS and is now DRAWN across, so the
                // hit-test answers in the cursor's own order and the transpose
                // that used to live here is gone. See CreationFlow::oskCells().
                flow.setOskCursor(hit.index);
                if (click) {
                    flow.commitOsk();
                }
                return true;
            }
            switch (flow.step()) {
                case render::CreationStep::Origin:
                    flow.setOriginCursor(hit.index);
                    break;
                case render::CreationStep::Customize:
                    flow.setCustomizeCursor(hit.index);
                    break;
                // PHASE 15+ LANE C: the guided steps share their own cursor.
                case render::CreationStep::Name:
                case render::CreationStep::Homeland:
                case render::CreationStep::Omen:
                case render::CreationStep::Custom:
                case render::CreationStep::Review:
                    flow.setGuidedCursor(hit.index);
                    break;
                default:
                    flow.setChoiceCursor(hit.index);
                    break;
            }
            if (click) {
                return creation_input(flow, render::Key::Enter);
            }
            return true;
        case render::CreationHit::Zone::Commit:
            // The commit verb at the foot of the detail pane is a real target:
            // it says what ENTER does, so clicking it does that.
            if (click) {
                return creation_input(flow, render::Key::Enter);
            }
            return true;
        case render::CreationHit::Zone::Back:
            if (click) {
                return creation_input(flow, render::Key::Escape);
            }
            return true;
        case render::CreationHit::Zone::Tab:
            // PHASE 15+ LANE C: a click on the step bar goes to that stage.
            if (click && hit.index >= 0 && hit.index < render::kGuidedStageCount) {
                flow.jumpToStage(static_cast<render::GuidedStage>(hit.index));
            }
            return true;
        case render::CreationHit::Zone::None:
        default:
            return true;
    }
}

// ---------------------------------------------------------------------------
// #80. THE ORIGIN-SELECT/CUSTOMIZE FLOW, CAPTURED WITH NO WINDOW.
// ---------------------------------------------------------------------------
//
// NO WINDOW AND NO WORLD, the same reason --screenshot never needed one:
// CreationFlow draws through render::drawDialogue, which is a pure function
// of a framebuffer and a state struct.
//
// "customize" LANDS ON CUSTOM AND SPENDS A REAL FEW POINTS: their sheet is
// fixed and adjustCustomizeRow is a no-op on it by design (see
// creation.hpp), so capturing CUSTOM is the only way to photograph
// LEFT/RIGHT actually having done something. Three skill rows get one point
// each so the picture shows real numbers -- PRIMARY 3/3 or similar -- rather
// than every row reading "Undesignated", the same reason --character's own
// capture flag spends nothing on an empty sheet.
//
// "devin"/"hesk" LAND ON THEIR OWN FIXED SHEET, unspent -- there is nothing
// to spend. "gabri" still works and lands on HESK: that row was GABRI till the
// owner's 2026-12-10 ruling (you're his apprentice, never him), and old
// scripts shouldn't break over a rename. Added while verifying this round's
// LOOK row: hesk.json's (then gabri.json's)
// appearanceType is "priest_of_the_flame", whose label ("PRIEST OF THE
// FLAME") is nineteen glyphs, longer than any CUSTOM skill row this pass
// checked by looking, and headless was the only way to actually see whether
// it clips the identical way the skill rows did before this round's fix.
// ---- PHASE 15+ LANE C: the creation walks, shared by the capture and the hold
//
// Every walk goes through the public calls a key, a pad or a pointer reaches
// -- creation_input(), creation_pointer(), the flow's own choose/move calls --
// never a field set from outside. The capture photographs where a walk lands;
// --creation-hold= holds a real window there and times it.
namespace {

/// Answers one quiz question by its AUTHORED index (0=A, 1=B, 2=C), through the
/// display shuffle the screen itself applies.
void creation_answer_quiz(render::CreationFlow& flow, int authored) {
    const std::array<int, 3> order =
        render::quizDisplayOrder(static_cast<int>(flow.quizAnswers().size()));
    for (int pos = 0; pos < 3; ++pos) {
        if (order[static_cast<std::size_t>(pos)] == authored) {
            while (flow.choiceCursor() != pos) {
                flow.moveChoiceCursor(1);
            }
            flow.chooseChoice();
            return;
        }
    }
}

/// Where a master row or a step-bar tab is, asked of the screen's own hit-test
/// -- so the mouse walk clicks what a player would click.
bool creation_pixel_of(const render::CreationFlow& flow, int w, int h,
                       render::CreationHit::Zone zone, int index, int* px, int* py) {
    const render::CreationPage page = flow.page();
    const render::CreationLayout layout = render::creationLayout(page, w, h);
    if (!layout.usable) {
        return false;
    }
    const int stepY = std::max(1, layout.metric.cellH() / 2);
    const int stepX = std::max(1, layout.metric.cellW());
    const render::PanelRect area =
        zone == render::CreationHit::Zone::Tab ? layout.interior : layout.listRect;
    for (int y = area.y; y < area.bottom(); y += stepY) {
        for (int x = area.x; x < area.right(); x += stepX) {
            const render::CreationHit hit = render::creationPageHitTest(page, w, h, x, y);
            if (hit.zone == zone && hit.index == index) {
                *px = x;
                *py = y;
                return true;
            }
        }
    }
    return false;
}

void creation_type(render::CreationFlow& flow, std::string_view name) {
    for (const char c : name) {
        flow.typeNameChar(c);
    }
}

/// MAKE YOUR OWN, named and placed: MARLE, a Mercian born under the eclipse.
void creation_walk_named(render::CreationFlow& flow) {
    flow.setOriginCursor(0);
    flow.chooseOrigin();
    flow.chooseGuided();  // NAME: open entry
    creation_type(flow, "MARLE");
    flow.commitNameEntry();
    flow.jumpToStage(render::GuidedStage::Homeland);
    flow.setGuidedCursor(1);  // MERCIAN, in the folder's own order
    flow.chooseGuided();
    flow.setGuidedCursor(0);  // THE ECLIPSE
    flow.chooseGuided();
}

/// The roster's NETTER (index 3): a mixed-axis sheet.
void creation_take_netter(render::CreationFlow& flow) {
    flow.setChoiceCursor(3);
    flow.chooseChoice();
}

/// The custom builder, part-filled: THE MUDLARK, AGILITY favoured, four majors.
void creation_walk_custom(render::CreationFlow& flow, bool finish) {
    flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()) + 1);
    flow.chooseChoice();  // MAKE YOUR OWN -> the builder
    flow.setGuidedCursor(1);  // THE MUDLARK
    flow.chooseGuided();
    flow.setGuidedCursor(3 + 1);  // AGILITY
    flow.chooseGuided();
    // The register's own skills come first after the four attributes, HAND's
    // nine and then MUDLARK's six: rows 7.. are HAND, 16.. MUDLARK.
    const int mudlark = 3 + 4 + static_cast<int>(flow.registers().skillsOf(sim::ChargenAxis::A).size());
    for (int i = 0; i < 4; ++i) {
        flow.setGuidedCursor(mudlark + i);
        flow.chooseGuided();
    }
    if (finish) {
        flow.setGuidedCursor(3 + 3);  // WIT
        flow.chooseGuided();
        for (int i = 4; i < 6; ++i) {
            flow.setGuidedCursor(mudlark + i);
            flow.chooseGuided();
        }
        flow.setGuidedCursor(3 + 4 + 5);  // a HAND skill outside the register
        flow.chooseGuided();
        flow.setGuidedCursor(flow.guidedRowCount() - 1);  // TAKE IT
        flow.chooseGuided();
        return;
    }
    // Mid-validation: hover the fifth MUDLARK skill, three majors and a
    // favoured attribute still short.
    flow.setGuidedCursor(mudlark + 4);
}

}  // namespace

/// Walks `flow` to `step` the way the capture flag names it. False for a step
/// it does not know.
bool walk_creation(render::CreationFlow& flow, const std::string& step, int w, int h) {
    if (step == "input-keyboard" || step == "input-pad" || step == "input-mouse") {
        // #93's PARITY WALKS, rerouted for the guided door: MAKE YOUR OWN, the
        // step bar to CALLING, ANSWER FOR YOURSELF, four answers, the second
        // row hovered. Three devices, one journey, byte-identical frames.
        const int answerRow = static_cast<int>(flow.callings().callings().size());
        if (step == "input-mouse") {
            const auto press = [&](render::CreationHit::Zone zone, int index) {
                int px = 0;
                int py = 0;
                if (!creation_pixel_of(flow, w, h, zone, index, &px, &py)) {
                    std::printf("granadad: no pixel found for %d\n", index);
                    return;
                }
                std::printf("granadad: pointer %d at (%d,%d)\n", index, px, py);
                (void)creation_pointer(flow, w, h, px, py, false);
                (void)creation_pointer(flow, w, h, px, py, true);
            };
            press(render::CreationHit::Zone::Row, 0);  // MAKE YOUR OWN
            press(render::CreationHit::Zone::Tab, static_cast<int>(render::GuidedStage::Calling));
            press(render::CreationHit::Zone::Row, answerRow);
            for (int i = 0; i < 4; ++i) {
                press(render::CreationHit::Zone::Row, 0);
            }
            int px = 0;
            int py = 0;
            if (creation_pixel_of(flow, w, h, render::CreationHit::Zone::Row, 1, &px, &py)) {
                std::printf("granadad: hover row 1 at (%d,%d)\n", px, py);
                (void)creation_pointer(flow, w, h, px, py, false);
            }
        } else {
            const bool viaPad = step == "input-pad";
            const render::Key up = viaPad ? render::Key::PadUp : render::Key::Up;
            const render::Key down = viaPad ? render::Key::PadDown : render::Key::Down;
            const render::Key confirm = viaPad ? render::Key::PadSouth : render::Key::Enter;
            const render::Key bar = viaPad ? render::Key::PadRightBumper : render::Key::E;
            (void)creation_input(flow, confirm);  // MAKE YOUR OWN
            for (int i = 0; i < 3; ++i) {
                (void)creation_input(flow, bar);  // NAME -> HOMELAND -> OMEN -> CALLING
            }
            // UP rings off the top to the last row; two of them reach ANSWER.
            (void)creation_input(flow, up);
            (void)creation_input(flow, up);
            (void)creation_input(flow, confirm);
            for (int i = 0; i < 4; ++i) {
                (void)creation_input(flow, confirm);
            }
            (void)creation_input(flow, down);
        }
        return flow.step() == render::CreationStep::Quiz;
    }
    if (step == "name") {
        // NAME mid-type: the field open, four letters in.
        flow.chooseOrigin();
        flow.chooseGuided();
        creation_type(flow, "MARL");
        return true;
    }
    // CLIMAX (P12): "look-N" -- the NAME step, the cursor on LOOK, stepped
    // N looks along (N 0..10), so the bust can be shot changing with it.
    if (step.size() > 5 && step.compare(0, 5, "look-") == 0) {
        const int steps = std::atoi(step.c_str() + 5);
        if (steps < 0 || steps > 10) {
            return false;
        }
        creation_walk_named(flow);  // homeland and omen on the bust
        flow.jumpToStage(render::GuidedStage::Name);
        flow.setGuidedCursor(1);
        for (int i = 0; i < steps; ++i) {
            flow.adjustGuided(1);
        }
        return true;
    }
    if (step == "osk") {
        // THE ON-SCREEN KEYBOARD on the NAME step, walked by the pad's own
        // calls: the cursor moved and committed, never the name assigned.
        flow.chooseOrigin();
        flow.chooseGuided();
        flow.openOsk();
        for (const int cell : {12, 0, 17, 11}) {  // M A R L
            flow.setOskCursor(cell);
            flow.commitOsk();
        }
        flow.setOskCursor(4);  // one press from MARLE
        return true;
    }
    if (step == "homeland") {
        creation_walk_named(flow);
        flow.jumpToStage(render::GuidedStage::Homeland);
        flow.setGuidedCursor(2);  // hover REMAN, MERCIAN taken
        return true;
    }
    if (step == "omen") {
        creation_walk_named(flow);
        flow.jumpToStage(render::GuidedStage::Omen);
        flow.setGuidedCursor(1);  // hover THE OFFERING NIGHT, THE ECLIPSE taken
        return true;
    }
    if (step == "calling") {
        // The guided roster, hovering NETTER.
        creation_walk_named(flow);
        flow.setChoiceCursor(3);
        return true;
    }
    if (step == "calling-own") {
        creation_walk_named(flow);
        flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()) + 1);
        return true;
    }
    if (step == "custom") {
        creation_walk_named(flow);
        flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()) + 1);
        flow.chooseChoice();
        return true;
    }
    if (step == "custom-mid") {
        creation_walk_named(flow);
        creation_walk_custom(flow, false);
        return true;
    }
    if (step == "custom-take") {
        // Everything but the seventh major, the cursor on TAKE IT.
        creation_walk_named(flow);
        creation_walk_custom(flow, false);
        flow.setGuidedCursor(3 + 3);  // WIT
        flow.chooseGuided();
        const int mudlark =
            3 + 4 + static_cast<int>(flow.registers().skillsOf(sim::ChargenAxis::A).size());
        for (int i = 4; i < 6; ++i) {
            flow.setGuidedCursor(mudlark + i);
            flow.chooseGuided();
        }
        flow.setGuidedCursor(flow.guidedRowCount() - 1);
        return true;
    }
    if (step == "quiz") {
        // Four answers in (A, A, B, C), question five on screen, the second
        // row hovered.
        creation_walk_named(flow);
        flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()));
        flow.chooseChoice();
        creation_answer_quiz(flow, 0);
        creation_answer_quiz(flow, 0);
        creation_answer_quiz(flow, 1);
        creation_answer_quiz(flow, 2);
        flow.moveChoiceCursor(1);
        return true;
    }
    if (step == "verdict") {
        // 5 A, 3 B, 2 C -- the tally's DECKHAND row.
        creation_walk_named(flow);
        flow.setChoiceCursor(static_cast<int>(flow.callings().callings().size()));
        flow.chooseChoice();
        for (int i = 0; i < 5; ++i) {
            creation_answer_quiz(flow, 0);
        }
        for (int i = 0; i < 3; ++i) {
            creation_answer_quiz(flow, 1);
        }
        for (int i = 0; i < 2; ++i) {
            creation_answer_quiz(flow, 2);
        }
        return true;
    }
    if (step == "review-missing") {
        // Named, nothing else: REVIEW lists what is still to do.
        flow.chooseOrigin();
        flow.chooseGuided();
        creation_type(flow, "MARLE");
        flow.commitNameEntry();
        flow.jumpToStage(render::GuidedStage::Review);
        return true;
    }
    if (step == "background") {
        // REVIEW's YOUR PAST row: three questions in, the fourth on screen.
        creation_walk_named(flow);
        creation_take_netter(flow);
        flow.setGuidedCursor(4);
        flow.chooseGuided();
        for (int i = 0; i < 3; ++i) {
            flow.chooseChoice();
        }
        return true;
    }
    if (step == "review") {
        // The whole build: MARLE, Mercian, the eclipse, NETTER, a past told,
        // the cursor on BEGIN.
        creation_walk_named(flow);
        creation_take_netter(flow);
        flow.setGuidedCursor(4);
        flow.chooseGuided();
        for (int i = 0; i < 12; ++i) {
            flow.chooseChoice();
        }
        return true;
    }
    if (step == "review-own") {
        // The same, with a custom calling: REVIEW on the CALLING row.
        creation_walk_named(flow);
        creation_walk_custom(flow, true);
        flow.setGuidedCursor(3);
        return true;
    }
    if (step == "devin") {
        flow.setOriginCursor(2);
        flow.chooseOrigin();
        return true;
    }
    if (step == "hesk" || step == "gabri") {
        flow.setOriginCursor(1);
        flow.chooseOrigin();
        return true;
    }
    return step == "origin";
}
// ---- end PHASE 15+ LANE C walks ---------------------------------------------

int run_creation_capture(const Options& options) {
    render::CreationFlow flow(granadad::content::contentDir());
    const int walkW = std::max(64, options.smoke.session.width);
    const int walkH = std::max(64, options.smoke.session.height);
    if (!walk_creation(flow, options.creationStep, walkW, walkH)) {
        std::printf(
            "granadad: --creation wants origin, name, osk, homeland, omen, calling, "
            "calling-own, custom, custom-mid, custom-take, look-0..look-10, quiz, verdict, background, "
            "review, review-own, review-missing, input-keyboard, input-pad, input-mouse, "
            "devin or hesk\n");
        return 2;
    }

    const int width = std::max(64, options.smoke.session.width);
    const int height = std::max(64, options.smoke.session.height);
    render::Framebuffer frame(width, height);
    render::TextProbe textAudit;  // LAYOUT PASS (P15+): the smoke line's audit
    render::setTextProbe(&textAudit);
    render::drawCreation(frame, flow);
    render::setTextProbe(nullptr);

    std::printf("granadad: creation flow captured, step=%s | text cut=%zu dropped=%d off=%d "
                "overlap=%d rail=%d\n",
                options.creationStep.c_str(), textAudit.cuts.size(), textAudit.droppedRows,
                textAudit.offFrame, textAudit.overlaps(), textAudit.borderHits());
    for (std::size_t i = 0; i < textAudit.cuts.size() && i < 4; ++i) {
        std::printf("granadad:   cut \"%s\"\n", textAudit.cuts[i].c_str());
    }
    if (!options.smoke.screenshot.empty()) {
        const render::Framebuffer output = render::upscaleNearest(frame, options.windowScale);
        if (!render::writePng(output, options.smoke.screenshot)) {
            std::printf("granadad: FAILED to write %s\n",
                        options.smoke.screenshot.string().c_str());
            return 1;
        }
        std::printf("granadad: wrote %s\n", options.smoke.screenshot.string().c_str());
    }
    return 0;
}

// ---------------------------------------------------------------------------
// 3D BUILD: THE WINDOW IS RAYLIB'S; THE LOOP STILL SPEAKS SDL EVENTS
// ---------------------------------------------------------------------------
//
// WHAT CHANGED. raylib (granadad-render3d-rl) owns the window and the GL
// context now, because the 3D pass has to be drawn INTO the window and SDL's
// 2D renderer cannot host it. SDL is therefore never initialised with VIDEO
// in this file any more -- it keeps the audio device and the gamepad, both of
// which work with SDL_INIT_GAMEPAD alone (the gamepad selftest has always
// done exactly that).
//
// WHAT DID NOT CHANGE, AND WHY. Every line under the event loops below reads
// an SDL_Event: the scancode table, route_menu_key, pressed()/released(), the
// pad parity pass, the virtual-pad harness that pushes its own button edges
// with SDL_PushEvent. That code was proven page by page and frame by frame,
// and rewriting it onto a second input vocabulary in the toolchain lane would
// be a week of re-proving for no new feature. So the bridge does the one
// translation that exists anyway -- raylib reports keys as PHYSICAL keys in
// GLFW's US-layout tokens, the adapter turns those into USB HID usage ids,
// and a HID usage id IS an SDL scancode -- and hands the loop what it already
// speaks: SDL_EVENT_KEY_DOWN/UP with a scancode, MOUSE_MOTION with relative
// counts, MOUSE_BUTTON_DOWN/UP and MOUSE_WHEEL with the pointer already in
// FRAMEBUFFER pixels (what SDL_ConvertEventToRenderCoordinates used to do),
// and QUIT. SDL_PushEvent needs no video subsystem; the queue is the event
// subsystem's, which SDL_INIT_GAMEPAD implies.
//
// The two things the loop used to POLL rather than receive -- the held-key
// array (SDL_GetKeyboardState) and the mouse button mask (SDL_GetMouseState)
// -- are kept here off the same edges, because without VIDEO those two calls
// answer for a keyboard SDL no longer reads.
struct VideoBridge {
    std::array<bool, SDL_SCANCODE_COUNT> held{};
    Uint32 mouseMask = 0;

    /// Reads a frame of raylib input and pushes it as SDL events. Once per
    /// frame, right before the SDL_PollEvent loop drains them.
    void pump(render3d::Backend& video, int frameWidth, int frameHeight) {
        const render3d::InputFrame in = video.poll();
        const render3d::OverlayPlacement placement =
            video.overlayPlacement(frameWidth, frameHeight);
        const Uint64 now = SDL_GetTicksNS();

        if (in.closeRequested) {
            SDL_Event out{};
            out.type = SDL_EVENT_QUIT;
            out.common.timestamp = now;
            (void)SDL_PushEvent(&out);
        }
        for (const render3d::KeyEdge& key : in.keys) {
            if (key.hid >= held.size()) {
                continue;
            }
            if (!key.repeat) {
                held[key.hid] = key.down;
            }
            g_video_shift_held = held[SDL_SCANCODE_LSHIFT] || held[SDL_SCANCODE_RSHIFT];
            SDL_Event out{};
            out.type = key.down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
            out.key.timestamp = now;
            out.key.scancode = static_cast<SDL_Scancode>(key.hid);
            out.key.down = key.down;
            out.key.repeat = key.repeat;
            out.key.mod = static_cast<SDL_Keymod>(g_video_shift_held ? SDL_KMOD_SHIFT : SDL_KMOD_NONE);
            (void)SDL_PushEvent(&out);
        }
        for (const render3d::MouseButtonEdge& button : in.buttons) {
            const Uint32 bit = SDL_BUTTON_MASK(button.button);
            if (button.down) {
                mouseMask |= bit;
            } else {
                mouseMask &= ~bit;
            }
            SDL_Event out{};
            out.type = button.down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
            out.button.timestamp = now;
            out.button.button = button.button;
            out.button.down = button.down;
            out.button.clicks = 1;
            out.button.x = static_cast<float>(placement.toFrameX(button.x));
            out.button.y = static_cast<float>(placement.toFrameY(button.y));
            (void)SDL_PushEvent(&out);
        }
        if (in.mouseDeltaX != 0.0F || in.mouseDeltaY != 0.0F) {
            SDL_Event out{};
            out.type = SDL_EVENT_MOUSE_MOTION;
            out.motion.timestamp = now;
            out.motion.state = mouseMask;
            out.motion.x = static_cast<float>(placement.toFrameX(in.mouseX));
            out.motion.y = static_cast<float>(placement.toFrameY(in.mouseY));
            // Raw window counts, exactly what SDL's relative mode delivered:
            // MouseSettings::yawFor turns them into BAM downstream.
            out.motion.xrel = in.mouseDeltaX;
            out.motion.yrel = in.mouseDeltaY;
            (void)SDL_PushEvent(&out);
        }
        if (in.wheelY != 0.0F) {
            SDL_Event out{};
            out.type = SDL_EVENT_MOUSE_WHEEL;
            out.wheel.timestamp = now;
            out.wheel.x = 0.0F;
            out.wheel.y = in.wheelY;
            (void)SDL_PushEvent(&out);
        }
    }
};

/// 3D BUILD. ONE FRAME THROUGH THE BACKEND: clear to the sky, the 3D pass, the
/// HUD frame as the overlay, present -- and, when asked, the finished frame
/// read back before the swap.
render3d::SceneStats present_frame(render3d::Backend& video, render3d::SceneRig& rig,
                                   const render::Session& session,
                                   const render::Framebuffer& overlay,
                                   render::Framebuffer* capture,
                                   render::SaveThumb* thumb = nullptr) {
    const float aspect = static_cast<float>(std::max(1, video.width())) /
                         static_cast<float>(std::max(1, video.height()));
    // ===== PHASE 15+ LANE M (and LANE J): a page that owns the whole frame --
    // the ward map, or the notes -- hides the world entirely, so the world
    // isn't drawn under it -- the 60 fps bar. =====
    // (PHASE 15+ LANE P: each stage timed into --perf-log's frame when a hold
    // is running; one branch each when not.)
    const bool hidden = session.mapCoversFrame() || session.notesCoverWorld();
    if (!hidden) {
        const render::perf::Scope timed(render::perf::Section::Rig);
        rig.refresh(session, aspect);
    }
    video.beginFrame(rig.scene.clearColour);
    const render3d::SceneStats stats =
        hidden ? render3d::SceneStats{} : video.drawScene(rig.scene);
    // ===== END PHASE 15+ LANE M =====
    // PHASE 15+ (Lane F): the save's picture, read off the scene BEFORE the
    // HUD goes over it -- only on the frames the client asks (a page just
    // came up over play), never every frame. A map that hides the world
    // (Lane M) leaves no scene to read, so that save carries no picture.
    if (thumb != nullptr) {
        thumb->width = render::kThumbWidth;
        thumb->height = render::kThumbHeight;
        if (hidden || !video.captureSceneThumbnail(thumb->width, thumb->height, thumb->rgb)) {
            *thumb = render::SaveThumb{};
        }
    }
    {
        const render::perf::Scope timed(render::perf::Section::Overlay);
        video.drawOverlay(overlay);
    }
    {
        const render::perf::Scope timed(render::perf::Section::Present);
        video.endFrame(capture);
    }
    return stats;
}

// ==== PHASE 15+ LANE F: A SAVE'S PICTURE, FOR A SCRIPTED SAVE. ==============
// The --front= drive seeds saves from sessions of its own; each one's picture
// comes through the same backend and the same readback the live client uses
// (present_frame's thumb), on a 1280x720 frame with nothing over it.
[[nodiscard]] bool thumb_through_backend(const Options& options, const render::Session& session,
                                         render::SaveThumb& thumb) {
    render3d::BackendConfig config;
    config.width = 1280;
    config.height = 720;
    config.windowScale = 1;
    config.resizable = false;
    config.vsync = false;
    config.headless = render3d::Backend::headlessCapable();
    config.modelDir = render3d::rigModelDir();
    config.staticDir = render3d::staticModelDir();
    std::unique_ptr<render3d::Backend> video = render3d::Backend::open(config);
    if (video == nullptr) {
        return false;
    }
    render3d::SceneRig rig;
    rig.perPixel = options.perPixelLight;
    rig.sheet = options.sheet;
    const render::Framebuffer clear(config.width, config.height);
    (void)present_frame(*video, rig, session, clear, nullptr, &thumb);
    return !thumb.empty();
}
// ==== end PHASE 15+ LANE F ====

/// 3D BUILD. THE SMOKE PATH'S SHUTTER: runSmoke drove the session and drew
/// its HUD frame (the overlay); this composites that frame over the 3D world
/// through the backend the window uses and writes what the window would have
/// shown. On the shipped
/// build that opens a real window for the length of one frame -- which is
/// exactly what scripts/verify-windows.ps1 wants proved on the host -- and on
/// the Linux build it opens none (headless, Mesa llvmpipe).
[[nodiscard]] bool shutter_through_backend(const Options& options, const render::Session& session,
                                           const render::Framebuffer& software) {
    render3d::BackendConfig config;
    config.width = software.width();
    config.height = software.height();
    config.windowScale = options.smoke.captureScale;
    config.resizable = false;
    config.vsync = false;
    // The Linux build draws the shutter on a context with no window (Mesa
    // llvmpipe); the shipped .exe opens a real window for one frame.
    config.headless = render3d::Backend::headlessCapable();
    config.modelDir = render3d::rigModelDir();
    config.staticDir = render3d::staticModelDir();
    std::unique_ptr<render3d::Backend> video = render3d::Backend::open(config);
    if (video == nullptr) {
        std::printf("granadad: the 3D backend could not open for the shutter\n");
        return false;
    }
    render3d::SceneRig rig;
    rig.perPixel = options.perPixelLight;
    rig.handsKind = options.handsKind;
    rig.sheet = options.sheet;
    render::Framebuffer shot(1, 1);
    const render3d::SceneStats stats =
        present_frame(*video, rig, session, software, &shot);
    // The headless frame is the framebuffer's own size; the window build
    // already presented at the capture scale.
    const bool needsUpscale =
        shot.width() == software.width() && options.smoke.captureScale > 1;
    const render::Framebuffer output =
        needsUpscale ? render::upscaleNearest(shot, options.smoke.captureScale) : shot;
    const bool ok = render::writePng(output, options.smoke.screenshot);
    // --bench-frames: the composed scene again, N times, timed end to end
    // (refresh, draw, overlay, swap). The shutter's own frame already paid
    // the loads, so every counted frame is a steady-state one.
    if (options.benchFrames > 0) {
        using Clock = std::chrono::steady_clock;
        double worstMs = 0.0;
        int worstAt = -1;  // PHASE 15+ LANE M: which frame was slowest
        int over16 = 0;    // PHASE 15+ LANE M: frames slower than 1/60 s
        std::vector<double> frameMs;  // PHASE 15+ LANE M: for the 99th percentile
        frameMs.reserve(static_cast<std::size_t>(options.benchFrames));
        // R3-STAGE: the worst frame after the first -- the first redraw
        // pays a one-off hitch every scene shares, which hid the real min.
        double steadyWorstMs = 0.0;
        const Clock::time_point start = Clock::now();
        // ==== PHASE 15+ LANE F: the HUD and its page are drawn again every
        // counted frame too, as the live loop draws them -- a page's own cost
        // (its layout, its text, the overlay upload) is in the number. Lane
        // M's --bench-redraw and lanes H's and T's --bench-hud asked for the
        // same thing; it is now always on and both flags stay accepted. Lane H's
        // overlay share is timed on its own. ====
        render::Framebuffer live(software.width(), software.height());
        double worstHudMs = 0.0;
        double totalHudMs = 0.0;
        // ==== end PHASE 15+ LANE F ====
        for (int i = 0; i < options.benchFrames; ++i) {
            const Clock::time_point t0 = Clock::now();
            session.drawFrame(live);  // PHASE 15+ (Lane F), see above
            const double hudMs =
                std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            worstHudMs = std::max(worstHudMs, hudMs);  // PHASE 15+ LANE H
            totalHudMs += hudMs;
            (void)present_frame(*video, rig, session, live, nullptr);
            const double ms = std::chrono::duration<double, std::milli>(Clock::now() - t0).count();
            if (ms > worstMs) {
                worstAt = i;  // PHASE 15+ LANE M
            }
            worstMs = std::max(worstMs, ms);
            over16 += ms > 1000.0 / 60.0 ? 1 : 0;  // PHASE 15+ LANE M
            frameMs.push_back(ms);
            if (i > 0) {
                steadyWorstMs = std::max(steadyWorstMs, ms);
            }
        }
        const double totalMs =
            std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        const double avgMs = totalMs / static_cast<double>(options.benchFrames);
        std::printf("granadad: bench -- %d frame(s) at %dx%d on %s, %.3f ms avg, %.3f ms worst, "
                    "%.1f fps (min %.1f)\n",
                    options.benchFrames, video->width(), video->height(),
                    video->rendererName().c_str(), avgMs, worstMs,
                    avgMs > 0.0 ? 1000.0 / avgMs : 0.0, worstMs > 0.0 ? 1000.0 / worstMs : 0.0);
        // PHASE 15+ LANE M: the floor too -- the slowest frame as a rate, and
        // the 99th percentile.
        const std::size_t p99 = frameMs.size() * 99 / 100;
        std::nth_element(frameMs.begin(), frameMs.begin() + static_cast<std::ptrdiff_t>(p99),
                         frameMs.end());
        const double p99Ms = frameMs.empty() ? 0.0 : frameMs[p99];
        std::printf("granadad: bench fps -- min %.1f, avg %.1f, 99%% of frames at %.1f or better, "
                    "over %.2f s, slowest frame #%d, %d frame(s) over 16.7 ms (overlay redrawn "
                    "each frame)\n",
                    worstMs > 0.0 ? 1000.0 / worstMs : 0.0, avgMs > 0.0 ? 1000.0 / avgMs : 0.0,
                    p99Ms > 0.0 ? 1000.0 / p99Ms : 0.0, totalMs / 1000.0, worstAt, over16);
        // PHASE 15+ LANE H: the overlay's own share of the frame.
        std::printf("granadad: bench overlay redraw -- %.3f ms avg, %.3f ms worst\n",
                    totalHudMs / static_cast<double>(options.benchFrames), worstHudMs);
        // R3-STAGE: the worst frame after the first -- the first redraw pays a
        // one-off hitch every scene shares, which hid the real min.
        std::printf("granadad: bench steady -- min %.1f fps after the first frame\n",
                    steadyWorstMs > 0.0 ? 1000.0 / steadyWorstMs : 0.0);
    }
    // THE SCENE HASH IS PRINTED ON PURPOSE: it is the whole SceneDescription
    // (chunks, sky, the crowd, the hands, the camera) folded to one number,
    // so two separate processes of the same scripted drive prove the 3D
    // frame's INPUT twin-runs identical across processes -- the frame's
    // bytes are never hashed on a GPU, the description is.
    std::printf("granadad: 3d shutter -- %s backend (%s), %dx%d, %zu instance(s), %zu triangle(s), "
                "%zu piece(s) of %zu placed (%zu drawn, %zu piece file(s)), "
                "%zu bod%s (%zu skinned, %zu rig file(s)), hands %s/%s %s %zu part(s)%s, "
                "scene 0x%016llX%s\n",
                video->kind() == render3d::VideoKind::Headless ? "headless" : "gpu",
                video->rendererName().c_str(), output.width(),
                output.height(), stats.instancesDrawn, stats.trianglesDrawn,
                rig.scene.statics.size(), rig.world != nullptr ? rig.world->stats().piecesPlaced : std::size_t{0},
                stats.staticsDrawn, stats.staticModelsLoaded, stats.actorsDrawn,
                stats.actorsDrawn == 1 ? "y" : "ies", stats.actorsSkinned, stats.rigModelsLoaded,
                render3d::viewmodelKindName(
                    static_cast<render3d::ViewmodelKind>(rig.scene.viewmodel.kind))
                    .data(),
                render::viewmodelStateName(rig.scene.viewmodel.state).data(),
                session.viewmodel().handsUp ? "up" : "down", stats.viewmodelPartsDrawn,
                stats.viewmodelSkinned ? " (skinned glb)" : "",
                static_cast<unsigned long long>(render3d::sceneHash(rig.scene)),
                session.inOutfallDungeon() ? " (the Outfall in 3D under the HUD)"
                                           : " (the Docks in 3D under the HUD)");
    // THE BODIES IN FRAME, by rig: the nearest of each look to the eye and
    // its tile, so a frame of a townswoman, a wastrel or an urchin can be
    // composed from the shutter's own report rather than by walking the
    // ward blind. Description-side, nothing drawn.
    {
        const render3d::Vec3 eye = rig.scene.camera.position;
        std::string report;
        for (std::uint32_t r = 0; r < render3d::kActorRigCount; ++r) {
            const std::string_view file = render3d::actorRigFile(static_cast<std::uint8_t>(r));
            if (file.empty()) {
                continue;
            }
            const render3d::ActorInstance* nearest = nullptr;
            float best = 0.0F;
            int count = 0;
            for (const render3d::ActorInstance& body : rig.scene.actors) {
                if (body.rig != r) {
                    continue;
                }
                ++count;
                const float dx = body.instance.position.x - eye.x;
                const float dz = body.instance.position.z - eye.z;
                const float d = dx * dx + dz * dz;
                if (nearest == nullptr || d < best) {
                    nearest = &body;
                    best = d;
                }
            }
            if (nearest == nullptr) {
                continue;
            }
            char line[160];
            (void)std::snprintf(line, sizeof(line), " %.*s x%d nearest (%d,%d) at %.1f;",
                                static_cast<int>(file.size()), file.data(), count,
                                static_cast<int>(std::floor(nearest->instance.position.x)),
                                static_cast<int>(std::floor(nearest->instance.position.z)),
                                static_cast<double>(std::sqrt(best)));
            report += line;
        }
        std::printf("granadad: 3d bodies by rig --%s\n", report.empty() ? " none" : report.c_str());
    }
    return ok;
}

// ---- PHASE 15+ (LANE P): THE PERF HOLD ------------------------------------
}  // namespace
namespace granadad::client {
void raisePerfPriority() noexcept;  // gpu_preference.cpp
}  // namespace granadad::client
namespace {
/// `--perf-log`. The scripted line has put the session where it was asked
/// (a street at an hour, the taproom, the piers, the dungeon, a fight); this
/// keeps it running the way the window's own loop does -- StepPump's 60 Hz
/// steps off the wall clock, idle input, Session::drawFrame, present_frame --
/// for one untimed second (the loads) and then `--perf-seconds` timed ones,
/// vsync off, so the number is what a frame COSTS this machine rather than
/// what the panel paces it to. Render-side only: it steps the same session
/// the same way the window would, and never feeds anything back.
// ---- PHASE 15+ (A2): the hold's drives ----------------------------------
/// One step's input for `--perf-drive`, and the tally that proves it did
/// something: tiles walked and turns made, blows landed each way. Reads the
/// sim, never writes it except through the verbs a player has.
struct PerfDrive {
    std::string mode;
    std::int64_t step = 0;
    std::int32_t lastX = 0;
    std::int32_t lastY = 0;
    std::int64_t tilesMoved = 0;
    std::int64_t yawTurned = 0;
    std::int32_t lastHp = -1;
    std::vector<std::int32_t> foeHp;
    std::int64_t blowsTaken = 0;
    std::int64_t blowsLanded = 0;
    std::int64_t swings = 0;
    std::int32_t pressHeld = 0;
    bool putDown = false;

    [[nodiscard]] sim::MoveInput next(render::Session& session) {
        sim::MoveInput move;
        ++step;
        if (mode == "walk") {
            // Four seconds ahead, then a quarter turn over one, walking on:
            // a square through the street, the view swinging every corner.
            move.forward = 1;
            if (step % 300 >= 240) {
                move.yawDelta = sim::kTurnQuarter / 60;
                yawTurned += move.yawDelta;
            }
            return move;
        }
        if (mode != "fight" || !session.inOutfallDungeon()) {
            return move;
        }
        const sim::PlayerBody& body = session.body();
        const auto& foes = session.dungeon().foes();
        std::size_t best = foes.size();
        std::int32_t bestApart = 1 << 30;
        for (std::size_t i = 0; i < foes.size(); ++i) {
            if (foes[i].band != body.band() || foes[i].hp <= 0 ||
                session.dungeon().tellOf(i) == sim::FoeTell::Down) {
                continue;
            }
            const std::int32_t apart = std::max(std::abs(foes[i].x - body.tileX()),
                                                std::abs(foes[i].y - body.tileY()));
            if (apart < bestApart) {
                bestApart = apart;
                best = i;
            }
        }
        if (best == foes.size()) {
            return move;
        }
        const sim::DungeonFoe& foe = foes[best];
        session.body().setYaw(sim::bearingTo(body.tileX(), body.tileY(), foe.x, foe.y));
        if (pressHeld > 0) {
            if (++pressHeld > 2) {
                session.attackUp();
                pressHeld = 0;
            }
            return move;
        }
        const bool windUp = session.dungeon().tellOf(best) == sim::FoeTell::WindUp;
        session.setBlocking(windUp && bestApart <= 1);
        if (bestApart > 1) {
            return move;  // let him come
        }
        if (!windUp && session.tavern().playerCombatIdle()) {
            session.attackDown();
            pressHeld = 1;
            ++swings;
        }
        return move;
    }

    /// After each step: what moved.
    void tally(const render::Session& session) {
        const std::int32_t x = session.body().tileX();
        const std::int32_t y = session.body().tileY();
        if (step > 1 && (x != lastX || y != lastY)) {
            ++tilesMoved;
        }
        lastX = x;
        lastY = y;
        const std::int32_t hp = session.tavern().playerHp();
        if (lastHp >= 0 && hp < lastHp) {
            ++blowsTaken;
        }
        if (lastHp >= 0 && hp > lastHp + 10) {
            putDown = true;  // up whole from nowhere: the revive
        }
        lastHp = hp;
        if (session.inOutfallDungeon()) {
            const auto& foes = session.dungeon().foes();
            foeHp.resize(foes.size(), -1);
            for (std::size_t i = 0; i < foes.size(); ++i) {
                if (foeHp[i] >= 0 && foes[i].hp < foeHp[i]) {
                    ++blowsLanded;
                }
                foeHp[i] = foes[i].hp;
            }
        }
    }
};
// ---- end PHASE 15+ (A2) ---------------------------------------------------

[[nodiscard]] bool perf_hold(const Options& options, render::Session& session) {
    render3d::BackendConfig config;
    config.width = session.config().width;
    config.height = session.config().height;
    config.windowScale = options.smoke.captureScale;
    config.resizable = false;
    config.vsync = false;
    config.headless = render3d::Backend::headlessCapable();
    config.modelDir = render3d::rigModelDir();
    config.staticDir = render3d::staticModelDir();
    std::unique_ptr<render3d::Backend> video = render3d::Backend::open(config);
    if (video == nullptr) {
        std::printf("granadad: perf -- the 3D backend could not open\n");
        return false;
    }
    render3d::SceneRig rig;
    rig.perPixel = options.perPixelLight;
    rig.handsKind = options.handsKind;
    rig.sheet = options.sheet;
    render::Framebuffer frame(session.config().width, session.config().height);
    render::StepPump pump;
    // Room for a few thousand frames a second, reserved before the clock
    // starts, so the hold never allocates for its own bookkeeping.
    render::perf::FrameLog log(static_cast<std::size_t>(options.perfSeconds) * 4000U);
    render::perf::setActive(&log);
    granadad::client::raisePerfPriority();
    // PHASE 15+ (A2): the page up and the drive set, before the clock.
    PerfDrive drive;
    drive.mode = options.perfDrive;
    if (options.perfPage == "journal" && !session.notesUp()) {
        session.toggleNotesRemembered();
    }
    using Clock = std::chrono::steady_clock;
    const Clock::time_point start = Clock::now();
    // The untimed lead-in: at least a second AND at least 60 frames, since
    // the first frame alone can spend seconds loading models.
    constexpr double kWarmupSeconds = 1.0;
    constexpr int kWarmupFrames = 60;
    int warmFrames = 0;
    bool timing = false;
    Clock::time_point timedFrom = start;
    Clock::time_point last = start;
    render3d::SceneStats lastStats;
    for (;;) {
        const Clock::time_point now = Clock::now();
        if (!timing && warmFrames >= kWarmupFrames &&
            std::chrono::duration<double>(now - start).count() >= kWarmupSeconds) {
            timing = true;
            timedFrom = now;
        }
        if (timing && std::chrono::duration<double>(now - timedFrom).count() >=
                          static_cast<double>(options.perfSeconds)) {
            break;
        }
        ++warmFrames;
        log.beginFrame();
        const double frameSeconds = std::chrono::duration<double>(now - last).count();
        last = now;
        {
            const render::perf::Scope timed(render::perf::Section::Sim);
            const std::int32_t steps = pump.advance(frameSeconds);
            for (std::int32_t i = 0; i < steps; ++i) {
                session.step(pump.nextStepInput(drive.next(session)));
                drive.tally(session);
            }
        }
        {
            const render::perf::Scope timed(render::perf::Section::Hud);
            session.drawFrame(frame);
        }
        lastStats = present_frame(*video, rig, session, frame, nullptr);
        log.endFrame(timing);
    }
    render::perf::setActive(nullptr);
    const render::perf::Summary summary = render::perf::summarise(log.frames());
    const std::string label = "perf hold at " + std::to_string(video->width()) + "x" +
                              std::to_string(video->height()) + " on " + video->rendererName();
    std::printf("granadad: perf -- %s, %s\n", label.c_str(),
                render::perf::FrameLog::describe(summary).c_str());
    std::string sections;
    for (std::size_t s = 0; s < render::perf::kSectionCount; ++s) {
        char part[48];
        const std::string_view name =
            render::perf::sectionName(static_cast<render::perf::Section>(s));
        (void)std::snprintf(part, sizeof part, " %.*s %.2f/%.2f", static_cast<int>(name.size()),
                            name.data(), summary.sectionAvgMs[s], summary.sectionWorstMs[s]);
        sections += part;
    }
    std::printf("granadad: perf -- ms avg/worst:%s\n", sections.c_str());
    std::printf("granadad: perf -- last frame: %zu instance(s), %zu triangle(s), %zu piece(s) drawn, "
                "%zu off view, %zu bod%s (%zu skinned)\n",
                lastStats.instancesDrawn, lastStats.trianglesDrawn, lastStats.staticsDrawn,
                lastStats.staticsCulled, lastStats.actorsDrawn,
                lastStats.actorsDrawn == 1 ? "y" : "ies", lastStats.actorsSkinned);
    if (!log.write(options.perfLog, label)) {
        std::printf("granadad: perf -- could not write %s\n", options.perfLog.string().c_str());
        return false;
    }
    std::printf("granadad: perf -- wrote %s\n", options.perfLog.string().c_str());
    // PHASE 15+ (A2): the drive's own proof, after the frames, as # lines.
    if (!drive.mode.empty() || !options.perfPage.empty()) {
        const bool pageUp = options.perfPage != "journal" || session.notesUp();
        std::FILE* tail = std::fopen(options.perfLog.string().c_str(), "a");
        if (tail != nullptr) {
            std::fprintf(tail,
                         "# drive %s\n# page_up %d\n# tiles_moved %lld\n# yaw_turned %lld\n"
                         "# swings %lld\n# blows_landed %lld\n# blows_taken %lld\n# put_down %d\n",
                         drive.mode.empty() ? "idle" : drive.mode.c_str(), pageUp ? 1 : 0,
                         static_cast<long long>(drive.tilesMoved),
                         static_cast<long long>(drive.yawTurned),
                         static_cast<long long>(drive.swings),
                         static_cast<long long>(drive.blowsLanded),
                         static_cast<long long>(drive.blowsTaken), drive.putDown ? 1 : 0);
            (void)std::fclose(tail);
        }
        std::printf("granadad: perf -- drive %s: page up %d, %lld tile(s) walked, %lld BAM turned, "
                    "%lld swing(s), %lld blow(s) landed, %lld taken%s\n",
                    drive.mode.empty() ? "idle" : drive.mode.c_str(), pageUp ? 1 : 0,
                    static_cast<long long>(drive.tilesMoved),
                    static_cast<long long>(drive.yawTurned), static_cast<long long>(drive.swings),
                    static_cast<long long>(drive.blowsLanded),
                    static_cast<long long>(drive.blowsTaken), drive.putDown ? ", PUT DOWN" : "");
    }
    return true;
}
// ---- end PHASE 15+ (LANE P) -----------------------------------------------

// ---------------------------------------------------------------------------
// #80: the origin-select/customize flow, in its own small window
// ---------------------------------------------------------------------------
//
// ITS OWN LOOP RATHER THAN A RESTRUCTURED run_client(). No Session and no
// world exist yet at this point in the boot sequence -- this screen has to
// run BEFORE either -- and the alternative (hoisting run_client's own setup
// above the Session construction it currently follows) touches code every
// other page in this build was proven against.
//
// 3D BUILD: ONE WINDOW FOR THE WHOLE LAUNCH. This used to open its own SDL
// window and tear it down before run_client opened the world's; the raylib
// window is opened once in main() and handed to both, so the creation->world
// cut is a veil over one window instead of a window swap. The pad still gets
// its own SDL_Init/QuitSubSystem pair here, exactly as before, so the virtual
// pad harness sees the same lifetime it always did.
//
// Returns an UNCONFIRMED CreationResult if the player closed the window --
// main() treats that exactly like closing the game, not like starting one.
/// JUSTICE BUILD (HEARING PAGE LANE). run_client's answer when the run ended
/// on the rope and the player chose A NEW MAN: main() reads it and goes back
/// to the creation window rather than exiting. Distinct from 0 (closed) and
/// 1 (a failure), and never returned to the shell -- main() consumes it.
constexpr int kRunClientNewMan = 3;
/// PHASE 14. NEW GAME chosen on the title: main() goes to the character
/// screen. And a save chosen (CONTINUE, LOAD, the pause menu's LOAD) and
/// already LOADED -- run_client hands the built session back through
/// ClientHandoff and main() runs the next window on it. Never returned to
/// the shell.
constexpr int kRunClientNewGame = 4;
constexpr int kRunClientLoad = 5;

/// PHASE 14. What one run_client hands the next: the session a LOAD already
/// built (load first, tear down second -- a save that refuses never costs
/// the player the game they're in), and whether this window is the title.
struct ClientHandoff {
    std::unique_ptr<render::Session> loaded;
    bool title = false;
    std::string titleNote;
    /// A pad drive that LOADED A SAVE picks its script up where it left it in
    /// the next window, rather than replaying it from the top over the loaded
    /// game. 0: from the top.
    std::size_t padResume = 0;
};

/// PHASE 14. The title shows on a PLAIN interactive start and nowhere else:
/// not the demo, not the case watch, not a pad-scripted run, not a frame
/// dump -- every one of those has committed frames or a script that expects
/// the character screen first -- and never on --smoke/--threshold/
/// --screenshot, which never reach the window at all.
[[nodiscard]] bool plainInteractive(const Options& options) {
    return !options.demo && !options.caseWatch && options.padScript.empty() &&
           options.padCreation.empty() && options.frameDumpDir.empty();
}

/// Whether this run reads and writes saves: a plain interactive run, or a pad
/// drive that asked for it with --pad-saves= (and only that -- the demo, the
/// case watch and a frame dump never do). Everything else a plain run takes
/// off the machine (the day length, the dial, the window mode) stays
/// plainInteractive's, so a pad drive's clock is still its own.
[[nodiscard]] bool savesOn(const Options& options) {
    return plainInteractive(options) || (options.padSaves && !options.demo &&
                                          !options.caseWatch && options.frameDumpDir.empty());
}

[[nodiscard]] bool titleAllowed(const Options& options) {
    return plainInteractive(options) && !options.noTitle;
}

/// The wall clock, read by the client and handed to the session -- the sim
/// never asks the machine what time it is.
[[nodiscard]] std::uint64_t wallClockSeconds() {
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto secs = std::chrono::duration_cast<std::chrono::seconds>(now).count();
    return secs > 0 ? static_cast<std::uint64_t>(secs) : 0U;
}

// ---- PHASE 15+ LANE C: --creation-hold ---------------------------------------
//
// THE 60 IS MEASURED, NOT ASSUMED. The real window, the real loop's work per
// frame (pump the input, advance the flow, draw the page, present it), held on
// one step of the walk for N seconds with vsync off, so the number is the
// headroom and not the panel's refresh. The first second is warm-up and is not
// counted. Prints one line; reads nothing back into any sim.
int run_creation_hold(const Options& options, render3d::Backend& video) {
    render::CreationFlow flow(granadad::content::contentDir());
    const int width = options.smoke.session.width;
    const int height = options.smoke.session.height;
    if (!walk_creation(flow, options.creationStep, width, height)) {
        std::printf("granadad: --creation-hold does not know the step %s\n",
                    options.creationStep.c_str());
        return 2;
    }
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        std::printf("SDL_Init (creation hold) failed: %s\n", SDL_GetError());
        return 1;
    }
    VideoBridge bridge;
    video.setRelativeMouse(false);
    render::Framebuffer frame(width, height);
    constexpr Uint64 kWarmNs = 1'000'000'000ULL;
    const Uint64 holdNs = static_cast<Uint64>(options.creationHoldSeconds) * 1'000'000'000ULL;
    const Uint64 startNs = SDL_GetTicksNS();
    Uint64 lastNs = startNs;
    Uint64 worstNs = 0;
    Uint64 drawTotalNs = 0;
    Uint64 drawWorstNs = 0;
    std::int64_t frames = 0;
    std::int64_t redraws = 0;
    std::int64_t slow = 0;
    Uint64 countedNs = 0;
    const auto nowWarm = [startNs](Uint64 at) { return at - startNs >= kWarmNs; };
    for (;;) {
        bridge.pump(video, width, height);
        SDL_Event drained;
        while (SDL_PollEvent(&drained)) {
        }
        flow.advance();
        if (options.creationHoldChurn) {
            flow.invalidateCache();
            flow.invalidateDrawn();
        }
        const Uint64 drawStart = SDL_GetTicksNS();
        const bool changed = render::drawCreationIfChanged(frame, flow);
        const Uint64 drawEnd = SDL_GetTicksNS();
        if (changed && nowWarm(drawEnd)) {
            ++redraws;
        }
        video.beginFrame(render3d::Rgba8{0, 0, 0, 255});
        video.drawOverlay(frame, changed);
        video.endFrame();
        const Uint64 nowNs = SDL_GetTicksNS();
        const Uint64 frameNs = nowNs - lastNs;
        lastNs = nowNs;
        if (nowNs - startNs < kWarmNs) {
            continue;
        }
        ++frames;
        if (frameNs > 1'000'000'000ULL / 60ULL) {
            ++slow;
        }
        countedNs += frameNs;
        worstNs = std::max(worstNs, frameNs);
        drawTotalNs += drawEnd - drawStart;
        drawWorstNs = std::max(drawWorstNs, drawEnd - drawStart);
        if (nowNs - startNs >= kWarmNs + holdNs) {
            break;
        }
    }
    const double seconds = static_cast<double>(countedNs) / 1e9;
    const double avgFps = seconds > 0.0 ? static_cast<double>(frames) / seconds : 0.0;
    const double minFps = worstNs > 0 ? 1e9 / static_cast<double>(worstNs) : 0.0;
    std::printf(
        "granadad: creation hold -- step=%s %dx%d, %.1f s, %lld frame(s), avg %.1f fps, "
        "min %.1f fps (worst frame %.2f ms), page draw avg %.3f ms worst %.3f ms, "
        "%lld redraw(s), %lld frame(s) over 16.7 ms%s\n",
        options.creationStep.c_str(), width, height, seconds, static_cast<long long>(frames),
        avgFps, minFps, static_cast<double>(worstNs) / 1e6,
        frames > 0 ? static_cast<double>(drawTotalNs) / 1e6 / static_cast<double>(frames) : 0.0,
        static_cast<double>(drawWorstNs) / 1e6, static_cast<long long>(redraws),
        static_cast<long long>(slow), options.creationHoldChurn ? " (churn)" : "");
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    return 0;
}
// ---- end PHASE 15+ LANE C ---------------------------------------------------

render::CreationResult run_creation_window(const Options& options, render3d::Backend& video) {
    render::CreationFlow flow(granadad::content::contentDir());

    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        std::printf("SDL_Init (creation) failed: %s\n", SDL_GetError());
        return {};
    }
    const int width = options.smoke.session.width;
    const int height = options.smoke.session.height;
    VideoBridge bridge;
    // A pointer, not mouselook: this screen is lists and a name field.
    video.setRelativeMouse(false);

    // #93. A PAD THAT IS PLUGGED IN SHOULD JUST WORK, on the FIRST screen of
    // the game and not only after it. Opened here and hot-plugged below, the
    // same way run_client() already does it for the world.
    SDL_Gamepad* pad = nullptr;
    {
        int count = 0;
        SDL_JoystickID* ids = SDL_GetGamepads(&count);
        if (ids != nullptr) {
            if (count > 0) {
                pad = SDL_OpenGamepad(ids[0]);
            }
            SDL_free(ids);
        }
    }
    // THE STICK IS A CURSOR, NOT A CAMERA, on this screen. An analog axis has
    // no press event, so it is latched: one step when it crosses the deadzone,
    // and nothing more until it comes back under. Without the latch a leaned
    // stick would scroll a list at the frame rate, which is unusable.
    constexpr Sint16 kStickOn = 18000;
    constexpr Sint16 kStickOff = 9000;
    bool stickVertical = false;
    bool stickHorizontal = false;

    render::Framebuffer frame(width, height);
    bool cancelled = false;

    // UI-EA-SPEC sec. 3 rule 3: BOOT IS A WORLD SEAM AND WEARS THE VEIL. The
    // first dozen frames of the first window ease up from black instead of
    // slamming the door screen on -- the same vocabulary the travel dip and
    // the creation->world cut below speak, windowed-only so no headless
    // capture is touched. Counted in frames of this window's own loop
    // (vsync'd; the reel path is already clamped to 60), not steps: there is
    // no step pump on this screen and nothing here is captured.
    constexpr int kCreationVeilFrames = 12;
    int bootVeilFrame = kCreationVeilFrames;

    // THE PARITY PASS. THE CHARACTER SCREEN IS THE FIRST SURFACE A PLAYER
    // TOUCHES, and a windowed launch opens it before the world -- so a pad
    // script aimed at the world would never reach the world without one aimed
    // at this. Its own driver, because this window runs its own SDL_Init/
    // SDL_Quit pair and a virtual joystick does not survive that. See
    // PadDriver's header.
    PadDriver creationPad;
    (void)creationPad.attach(options.padCreation, options.padShotDir);

    // THE DEMO'S FIRST BEAT. See CreationReel's header. When it is not asked
    // for, `active` is false and next() returns None on every frame, so this
    // window is byte-for-byte the shipped one.
    CreationReel reel;
    reel.active = options.demo;
    std::string lastShot;
    int shotIn = -1;
    Uint64 reelLastNs = 0;

    while (!flow.done() && !cancelled) {
        SDL_Event event;
        // 3D BUILD: raylib's keys and pointer onto SDL's queue, ahead of the
        // drain -- see VideoBridge.
        bridge.pump(video, width, height);
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT) {
                cancelled = true;
                continue;
            }
            switch (event.type) {
                case SDL_EVENT_GAMEPAD_ADDED:
                    if (pad == nullptr) {
                        pad = SDL_OpenGamepad(event.gdevice.which);
                    }
                    continue;
                case SDL_EVENT_GAMEPAD_REMOVED:
                    if (pad != nullptr &&
                        SDL_GetGamepadID(pad) == event.gdevice.which) {
                        SDL_CloseGamepad(pad);
                        pad = nullptr;
                    }
                    continue;
                case SDL_EVENT_GAMEPAD_BUTTON_DOWN: {
                    const render::Key key = key_of_pad_button(event.gbutton.button);
                    // SHIP NOTE MOVE 3: the feet re-word for the pad before
                    // this press is even routed -- see CreationFlow::
                    // promptDevice().
                    flow.noteInputDevice(render::InputDevice::Pad);
                    if (key != render::Key::None && !creation_input(flow, key)) {
                        cancelled = true;
                    }
                    continue;
                }
                case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
                    const Sint16 value = event.gaxis.value;
                    const Sint16 magnitude =
                        static_cast<Sint16>(value < 0 ? -std::max<int>(value, -32767) : value);
                    if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTY) {
                        if (!stickVertical && magnitude >= kStickOn) {
                            stickVertical = true;
                            // A stick push past the on-threshold is a
                            // discrete, deliberate list step -- a press.
                            flow.noteInputDevice(render::InputDevice::Pad);
                            (void)creation_input(flow, value < 0 ? render::Key::Up
                                                                 : render::Key::Down);
                        } else if (stickVertical && magnitude <= kStickOff) {
                            stickVertical = false;
                        }
                    } else if (event.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) {
                        if (!stickHorizontal && magnitude >= kStickOn) {
                            stickHorizontal = true;
                            flow.noteInputDevice(render::InputDevice::Pad);
                            (void)creation_input(flow, value < 0 ? render::Key::Left
                                                                 : render::Key::Right);
                        } else if (stickHorizontal && magnitude <= kStickOff) {
                            stickHorizontal = false;
                        }
                    }
                    continue;
                }
                case SDL_EVENT_MOUSE_MOTION:
                case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                    // ALREADY IN FRAMEBUFFER PIXELS. The window presents the
                    // frame at an integer scale with a letterbox, so a window
                    // coordinate is not a frame coordinate; VideoBridge
                    // converts through the backend's own placement before the
                    // event is queued (what SDL_ConvertEventToRenderCoordinates
                    // did when SDL owned the window).
                    const bool click = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN;
                    if (click) {
                        // A click is a press; bare motion deliberately is
                        // not -- Session::promptDevice() states the rule.
                        flow.noteInputDevice(render::InputDevice::KeyboardMouse);
                    }
                    const float fx = click ? event.button.x : event.motion.x;
                    const float fy = click ? event.button.y : event.motion.y;
                    if (click && event.button.button == SDL_BUTTON_RIGHT) {
                        // RIGHT-CLICK IS BACK, everywhere. The one gesture a
                        // mouse has that nothing else on this screen wants.
                        if (!creation_input(flow, render::Key::Escape)) {
                            cancelled = true;
                        }
                        continue;
                    }
                    if (click && event.button.button != SDL_BUTTON_LEFT) {
                        continue;
                    }
                    if (!creation_pointer(flow, width, height, static_cast<int>(fx),
                                          static_cast<int>(fy), click)) {
                        cancelled = true;
                    }
                    continue;
                }
                default:
                    break;
            }
            if (event.type != SDL_EVENT_KEY_DOWN || event.key.repeat) {
                continue;
            }
            flow.noteInputKey(key_of_scancode(event.key.scancode));
            if (!creation_input(flow, key_of_scancode(event.key.scancode))) {
                cancelled = true;
            }
        }

        if (reel.active) {
            const render::Key key = reel.next(flow);
            if (key != render::Key::None && !creation_input(flow, key)) {
                cancelled = true;
            }
        }

        flow.advance();
        // PHASE 15+ LANE C, 60 FPS: compose and upload only when the frame moved.
        bool overlayChanged = render::drawCreationIfChanged(frame, flow);
        // THE DEMO'S OWN SHUTTER on this screen, taken a beat AFTER the state
        // it names arrives -- the answer-commit pulse and the panel fades are
        // steps-based, so a frame grabbed on the instant of a change is a
        // photograph of something half-open.
        if (reel.active && !options.demoShotDir.empty()) {
            std::string want;
            switch (flow.step()) {
                case render::CreationStep::Origin:
                    want = "creation-origin";
                    break;
                case render::CreationStep::Quiz:
                    want = reel.answered >= 3 ? "creation-quiz-answered" : "creation-quiz";
                    break;
                case render::CreationStep::Customize:
                    want = reel.nameDone ? "creation-sheet" : "creation-name";
                    break;
                // PHASE 15+ LANE C: the guided route's own two beats.
                case render::CreationStep::Name:
                    want = "creation-name";
                    break;
                case render::CreationStep::Review:
                    want = "creation-sheet";
                    break;
                default:
                    break;
            }
            if (!want.empty() && want != lastShot) {
                lastShot = want;
                shotIn = 40;
            }
            if (shotIn == 0) {
                std::error_code ec;
                std::filesystem::create_directories(options.demoShotDir, ec);
                (void)render::writePng(frame,
                                       (options.demoShotDir / (lastShot + ".png")).string());
            }
            if (shotIn >= 0) {
                --shotIn;
            }
        }
        // The boot veil, applied AFTER the reel's shutter reads the frame --
        // committed reel PNGs are veil-free by construction (and the shutter
        // waits 40 frames regardless).
        if (bootVeilFrame > 0) {
            --bootVeilFrame;
            frame.fillRect(0, 0, frame.width(), frame.height(), render::Rgb{0.0F, 0.0F, 0.0F},
                           static_cast<float>(bootVeilFrame) /
                               static_cast<float>(kCreationVeilFrames));
            flow.invalidateDrawn();  // the veil is on the frame now (lane C)
            overlayChanged = true;
        }
        // No 3D pass on this screen: the sheet is the whole frame, opaque.
        video.beginFrame(render3d::Rgba8{0, 0, 0, 255});
        video.drawOverlay(frame, overlayChanged);
        video.endFrame();
        if (reel.active) {
            // The same 60 Hz floor the world loop keeps while the demo is up,
            // and for the same reason: the reel's pacing is counted in frames,
            // so a 144 Hz panel would otherwise play the character screen at
            // two and a half times speed.
            constexpr Uint64 kBudgetNs = 1'000'000'000ULL / 60ULL;
            const Uint64 nowNs = SDL_GetTicksNS();
            reelLastNs = reelLastNs == 0 || nowNs > reelLastNs + kBudgetNs
                             ? nowNs + kBudgetNs
                             : reelLastNs + kBudgetNs;
            for (Uint64 t = SDL_GetTicksNS(); t < reelLastNs; t = SDL_GetTicksNS()) {
                SDL_DelayNS(reelLastNs - t);
            }
        }
        if (!creationPad.advance(frame)) {
            // THE SCRIPT ENDING IS NOT A CANCEL. A pad script that walked the
            // flow to its confirm has already set flow.done(); one that has not
            // leaves this window the way closing it does.
            cancelled = !flow.done();
            break;
        }
    }

    // UI-EA-SPEC sec. 3 rule 3: CREATION->WORLD IS DRESSED. Black falls over
    // the finished sheet BEFORE the world's session is built -- so the moment
    // that follows reads as one deliberate cut to black, not as the app
    // restarting -- and run_client dresses the other side, easing the world
    // up from black through the travel dip's own machinery
    // (Session::dressInstantCut). Windowed-only, played only on a COMPLETED
    // flow: a cancel (the armed door quit) still leaves plainly.
    if (flow.done() && !cancelled) {
        for (int i = 1; i <= kCreationVeilFrames; ++i) {
            render::drawCreation(frame, flow);
            frame.fillRect(0, 0, frame.width(), frame.height(), render::Rgb{0.0F, 0.0F, 0.0F},
                           static_cast<float>(i) / static_cast<float>(kCreationVeilFrames));
            video.beginFrame(render3d::Rgba8{0, 0, 0, 255});
            video.drawOverlay(frame);
            video.endFrame();
            // The input this frame brought in is drained, not acted on: the
            // flow is done and nothing here reads it, but a queue left full
            // would hand run_client a stale click.
            bridge.pump(video, width, height);
            SDL_Event drained;
            while (SDL_PollEvent(&drained)) {
            }
        }
    }

    const render::CreationResult result = flow.done() ? flow.result() : render::CreationResult{};

    creationPad.detach();
    if (pad != nullptr) {
        SDL_CloseGamepad(pad);
    }
    SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
    return result;
}

// ---------------------------------------------------------------------------
// the window
// ---------------------------------------------------------------------------

/// The config every windowed session is built from -- a new game's, the
/// title's backdrop (with the boot pages taken off it) and a LOAD's base (the
/// save puts its own world, seed, starting hour and courier switch over it).
[[nodiscard]] render::SessionConfig client_session_config(const Options& options) {
    // A NEW GAME OPENS ON THE CASE, AND AT DAWN.
    //
    // The window path -- and only the window path. A scripted capture and two
    // hundred test cases build a Session too and most of them want a frame of
    // the world rather than a frame of a menu over it; see
    // SessionConfig::openingPage. And the hour: the gazetteer has the Wielder
    // arriving at the Docks at dawn with a passport and white garb, which is
    // also simply the right hour to hand somebody a district -- the ward is at
    // work, the Weighhouse is open and the Tarwalk is not a black corridor.
    // `--time` still wins, because an hour the player asked for is an hour they
    // meant.
    render::SessionConfig start = options.smoke.session;
    // WEATHER: the demo's route and the case watch's replay have committed
    // frames shot under the clear sky, and a fog easing in mid-reel would
    // move them -- the courier's own rule, one block down. Both keep the
    // clear sky unless --weather named one.
    if ((options.demo || options.caseWatch) && !options.weatherGiven) {
        start.liveWeather = false;
        start.weather = render::WeatherKind::Clear;
    }
    if (options.caseWatch) {
        // CASE WATCH: THE HARNESS'S OWN SESSION, not the client's. The watch
        // replays the recorded --case drive onto this session, and the replay
        // is only the drive's twin if the two were born identical -- so no
        // opening page, no courier config (the tape hails on its own, exactly
        // as runCaseLine does), and the scripted line's own hour unless the
        // caller named one. Everything below that would touch simulation
        // state (the chargen sheet, the biography) is skipped the same way.
        if (!start.timeOfDayGiven) {
            const int scriptedHour = render::scriptedStartHour(options.smoke);
            if (scriptedHour >= 0) {
                start.timeOfDay = scriptedHour * 3600;
            }
        }
    } else {
        start.openingPage = true;
        start.duelFeel = !options.demo;  // PHASE 15+ FEEL (P4)
        // COURIER CASE (lane: case). The windowed game gets the courier; the
        // demo does NOT -- its route and its committed frames predate the
        // sheet, and a hail landing mid-reel would move street frames the ship
        // note proves byte-identical. Same off-by-default-on-in-the-client
        // pattern as openingPage, one line up.
        start.courier = !options.demo;
        // Phase 11: real new games start with the bare-hand starter Heal
        // crafting (`knit_the_skin`) ready; --demo keeps its committed frames.
        start.grantStarterSpells = !options.demo;
        if (!start.timeOfDayGiven) {
            start.timeOfDay = 8 * 3600;
        }
    }
    return start;
}

// ==== PHASE 15+ LANE F: THE CALLING, IN THE SAVE BROWSER'S WORDS. ====
// CreationResult carries the sheet, not the calling's name, so the name is
// found again the way the flow found it: the calling whose three Primary
// skills the sheet designates (callings.json, the raws' own order). A
// companion is their epithet; a sheet built by hand is OWN PATH.
std::string calling_word_for(const render::CreationResult& chosen) {
    const auto upper = [](std::string text) {
        for (char& c : text) {
            c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        }
        return text;
    };
    if (chosen.companion.loaded()) {
        return upper(chosen.companion.epithet().empty() ? chosen.companion.name()
                                                        : chosen.companion.epithet());
    }
    if (chosen.originId == "custom") {
        return "OWN PATH";
    }
    try {
        const std::filesystem::path dir = granadad::content::contentDir();
        const sim::SkillTrack skills = sim::SkillTrack::load(dir);
        const sim::CallingRegistry callings = sim::CallingRegistry::load(dir, skills);
        for (const sim::CallingTemplate& calling : callings.callings()) {
            bool all = !calling.primary.empty();
            for (const std::string& skill : calling.primary) {
                all = all && chosen.chargen.designationOf(skill) == sim::SkillDesignation::Primary;
            }
            if (all) {
                return upper(calling.name);
            }
        }
    } catch (const std::exception&) {
        // No raws, no name: the browser just leaves the calling off.
    }
    return {};
}
// ==== end PHASE 15+ LANE F ====

int run_client(const Options& options, const render::CreationResult& chosen,
               render3d::Backend& video, ClientHandoff& handoff) {
    render::SessionConfig start = client_session_config(options);
    // PHASE 14: THREE WAYS IN. A session a LOAD already built (handed over,
    // never rebuilt); the TITLE, over a backdrop session nobody plays; or a
    // new game off the character screen, as every build before this one.
    const bool loadedRun = handoff.loaded != nullptr;
    const bool titleRun = !loadedRun && handoff.title;
    const bool savesAllowed = plainInteractive(options);
    const bool savesLive = savesOn(options);  // the disk: + a --pad-saves drive
    std::unique_ptr<render::Session> owned;
    if (loadedRun) {
        owned = std::move(handoff.loaded);
    } else if (titleRun) {
        render::SessionConfig backdrop = start;
        backdrop.openingPage = false;
        backdrop.courier = false;
        backdrop.grantStarterSpells = false;
        owned = std::make_unique<render::Session>(backdrop);
    } else {
        owned = std::make_unique<render::Session>(start);
    }
    render::Session& session = *owned;
    if (!session.body().spawnedLegally()) {
        std::printf("granadad: spawn tile is not standable -- check --spawn\n");
        return 1;
    }

    // UI-EA-SPEC sec. 3 rule 3: THE WORLD EASES UP FROM BLACK AT BOOT -- the
    // other half of the dressed creation->world cut (the creation window let
    // black fall before its teardown; this window rises from it), through
    // the travel dip's own machinery so boot, travel and the case-watch seam
    // all speak one veil. NOT under --demo or --case-watch: their committed
    // frames and byte-stable replays predate the veil, and a boot dip would
    // move every early frame of both. Their guards stay green untouched.
    if (!options.demo && !options.caseWatch) {
        session.dressInstantCut();
    }

    // #84. THE SEAM #80 NAMED, CLOSED. run_creation_window() built a real
    // point-bought Chargen sheet or handed back DEVIN's/HESK's real fixed
    // one, and until now `chosen` stopped being read the moment this
    // function's own signature ended -- SEEN, ABOVE, AS A COMMENT NAMING
    // ITSELF: "Nothing downstream of this line reads either yet." It is read
    // now, against the SAME SkillTrack every mechanic in this build already
    // checks -- session.tavern().dialogue().skills(), the one
    // DialogueDirector talkToWard()'s own comment names as shared between the
    // taproom and the whole ward ("the SAME director, the same authored
    // tables"). A Devin who signed on fluent in cracksmanship now opens a
    // strongbox measurably faster than a custom sheet that never touched it,
    // haggles off STREETWISE the same way, and is safer on the roofs off
    // SKYRUNNING -- the same three skills characterRows() already prints, so
    // the sheet built at the door is the sheet the character screen shows
    // back.
    //
    // ATTRIBUTES FINALLY CROSS THE SEAM. The comment that stood here from #84
    // to the fatigue build said "DELIBERATELY LEFT UNCROSSED", because no
    // mechanic weighed an AttributeId and wiring the block into nothing would
    // have been inventing a mechanic. The fatigue build is the mechanic:
    // MGT feeds the punch, AGI the legs and the climb costs, VIG the fatigue
    // pool's size and recovery, WIT the cast check and the link's own
    // recovery clock (sim/fatigue.hpp carries every formula, each exactly
    // neutral at the base-40 sheet). So the AttributeBlock Chargen::apply()
    // was [[nodiscard]] for is finally KEPT, the companions' preset sheets
    // walk their derivedAttribute() rows into the same shape, and one call
    // hands the whole sheet to the room and the body together --
    // Session::applyPlayerAttributes. CHARGEN'S ATTRIBUTE SPENDING MATTERS
    // FROM THIS BOOT ON.
    // CASE WATCH SKIPS THE WHOLE SHEET: the harness applies no chargen, so the
    // watch must not either -- a Wielder who punches harder than the drive's
    // default sheet would put Finch down on a different blow.
    // ---- PHASE 15+ LANE C: the build spec, handed over in ONE place --------
    // Both blocks that used to live here (#84's sheet, #92's effects) are
    // render::onCharacterCreated now, moved whole and extended with the
    // homeland and the omen; a quick start applies exactly what it did.
    // #92, THE SIM HALF OF THE DAGGERFALL FLOW. Everything the biography (or
    // the custom path's advantage shop) did to this character BEYOND the
    // sheet rides CreationResult::effects -- see chargen_raws.hpp -- and is
    // applied here, once, through the engine's own public seams: the same
    // SkillTrack the block above just wrote, Tavern::setPlayerCoin beside the
    // purse the barter verbs move, FactionLedger::seedStanding (the DIRECT
    // row write the doc's zero-sum bookkeeping requires -- addStanding's
    // rival mirror would double-count an authored spread), SocialLedger::seed
    // (the entry point built for "the seeded starting standing an authored
    // relationship implies"), CrimeLedger::addHeat over a heat of zero, and
    // Tavern::setPlayerHealth over the base the field itself declares. A
    // default ChargenEffects -- DEVIN, HESK, or a custom sheet that skipped
    // the biography -- makes every branch below a no-op, so the three old
    // doors boot exactly the character they always did.
    //
    // ORDER MATTERS ONCE: skill deltas land AFTER the sheet, because the
    // doc's own mechanism line is "added onto the designated start". Each
    // effect is applied exactly once from the engine's own base values, which
    // is what keeps the whole application idempotent per boot -- the
    // accumulator itself is pure (chargen_raws.hpp).
    // (Skipped under --case-watch with the sheet above, and for the same
    // reason -- though a default-constructed ChargenEffects is a no-op in
    // every branch anyway, per its own header.)
    if (!options.caseWatch && !loadedRun && !titleRun) {
        render::onCharacterCreated(session, chosen);
    }
    // ---- end PHASE 15+ LANE C ---------------------------------------------

    // THE CONTROLS SURVIVE THE PROCESS. Beside the executable, because this game
    // has no installer and no user-profile directory yet, and a file the player
    // can see and delete beats one they cannot find.
    const std::filesystem::path controlsFile =
        options.controlsFile.empty() ? std::filesystem::path(render::kControlsFileName)
                                     : options.controlsFile;
    render::ControlSettings controls = render::loadControls(controlsFile);
    if (options.sensitivityGiven) {
        controls.mouse.sensitivity = options.sensitivity;
    }
    if (options.invertY) {
        controls.mouse.invertY = true;
    }
    // THE FILE'S FOV SURVIVES A RELAUNCH. Only an explicit --fov= overrides
    // it, for this launch; the slider's saved value is otherwise what the
    // camera reads. (start.fovDegrees is the option's default, 90, whenever
    // nobody passed --fov=, and writing that over the file every boot was
    // the VIEW ANGLE slider "saving" into a value nothing ever read back.)
    if (options.fovGiven) {
        controls.fovDegrees = start.fovDegrees;
    }
    controls.sanitise();
    session.setControls(controls);
    // ==== PHASE 15+ LANE F: the dial a new game starts on (the last one set
    // on this machine -- a loaded save keeps its own), and who you are, for
    // the save browser. ====
    if (savesAllowed && !loadedRun) {
        session.setDifficulty(controls.difficulty);
    }
    if (!options.caseWatch && !loadedRun && !titleRun && chosen.confirmed) {
        session.setCharacterIdentity(chosen.name, calling_word_for(chosen));
    }
    // ==== end PHASE 15+ LANE F ====
    // ---- PHASE 15: THE DAY LENGTH, OFF THE CONTROLS FILE ------------------
    // The OPTIONS page's DAY row is per machine, like the volumes (those
    // reach the engine when setAudio attaches it, below), so a new game, a
    // loaded save and the title's backdrop all run at the pace this machine
    // picked.
    // A plain run only: the demo, the case watch and the pad drives are
    // committed lines and keep their own clocks. And --clock= wins when it's
    // given (anything but its default 1, which is real time anyway).
    if (savesAllowed && options.smoke.session.clockScale == 1) {
        session.setClockScale(render::dayLengthScale(controls.dayMinutes));
    }
    // ---- end PHASE 15 -------------------------------------------------------
    // PHASE 14: THE SAVE FOLDER AND THE WALL CLOCK, a plain interactive
    // run's only -- the demo, the case watch and a scripted pad drive never
    // write a save. Then the title, if this window is it.
    // THE FOLDER IS BESIDE THE EXE, worked out off the exe's own path (the
    // same lookup the content directory uses), never the working directory
    // -- a shortcut that starts the game from somewhere else still finds the
    // saves. --save-dir= overrides it.
    if (savesLive) {
        session.setSaveContext(options.saveDir.empty()
                                   ? render::defaultSaveDir(granadad::content::executableDir())
                                   : options.saveDir,
                               [] { return wallClockSeconds(); });
    }
    if (titleRun) {
        session.openTitle(handoff.titleNote);
        handoff.titleNote.clear();
    }
    if (loadedRun) {
        std::printf("granadad: loaded -- %s\n", session.savePlaceLabel().c_str());
    }
    // SHIP NOTE SEAM #2, CLOSED: THE FEET READ THE HAND FROM THE DOOR. The
    // creation window already knew which device drove it (CreationFlow's own
    // promptDevice), and that fact used to die with the flow -- so a pad
    // player's first world screen, the auto-opened casebook, said ENTER
    // SHOWS YOU WHERE until their first world press. The result carries the
    // device now and the Session is seeded with it at spawn, AFTER
    // setControls so the opening hint re-words against the live table. A
    // keyboard result is the Session's own default and this is a no-op.
    session.noteInputDevice(chosen.device);

    std::printf("granadad: %s loaded, %zu lamp(s), art=%s\n",
                options.smoke.session.world.c_str(), session.lampCount(),
                session.atlas().fromAuthoredArt() ? "content/art/custom" : "procedural fallback");
    std::printf("granadad: controls from %s\n", controlsFile.string().c_str());

    // SDL_INIT_GAMEPAD, and ONLY that. A pad that is plugged in should just
    // work; asking a player to turn one on in a menu is a 2006 courtesy. 3D
    // BUILD: no VIDEO -- the window is raylib's (see VideoBridge) and SDL's
    // video subsystem would open a second one nobody draws into.
    if (!SDL_Init(SDL_INIT_GAMEPAD)) {
        std::printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    // THE AUDIO WIRING PASS. Once, after SDL_Init, exactly as
    // audio_engine.hpp's plan states (createSdlAudioEngine does its own
    // SDL_InitSubSystem(SDL_INIT_AUDIO), so the VIDEO|GAMEPAD line above did
    // not change). Null only on allocation failure; a machine with no sound
    // device gets a fully functional engine whose every call is a cheap
    // no-op, and one line here says which of the three this launch got --
    // the same "a verifier reading stdout can know for certain" reasoning
    // the gamepad count above states for itself. The scripted/headless paths
    // (--smoke/--screenshot, every test) never reach this function, so none
    // of them ever open a device.
    //
    // NOT const: the shutdown at the foot of this function has to drop the
    // engine BEFORE SDL_Quit(), not on the way out of scope after it. See the
    // comment there for the crash that ordering caused.
    std::unique_ptr<granadad::audio::AudioEngine> audio =
        granadad::audio::createSdlAudioEngine();
    if (audio != nullptr) {
        std::printf("granadad: audio %s\n",
                    audio->deviceOpen() ? "device open (48kHz float stereo)"
                                        : "no output device -- running silent");
        // THE LOT PASS: the director's one start line -- which pairs, which
        // layout -- so a verifier reading stdout can know what the music is
        // doing without ears, the same reasoning the device line states.
        if (options.musicOff) {
            audio->music().setEnabled(false);
        }
        std::printf("granadad: %s\n", audio->music().describe().c_str());
        session.setAudio(audio.get());
    } else {
        std::printf("granadad: audio engine unavailable -- running silent\n");
    }

    // 3D BUILD. The window was opened in main() and handed in; it presents
    // at the largest integer scale that fits (nearest neighbour, always --
    // the chunkiness is the art direction) with vsync on, exactly the two
    // properties the SDL renderer used to be configured for here. The
    // bridge is what turns its keys and pointer into the SDL events the
    // loop below reads; the rig is the 3D scene under the overlay.
    VideoBridge bridge;
    render3d::SceneRig rig;
    rig.perPixel = options.perPixelLight;
    rig.handsKind = options.handsKind;
    rig.sheet = options.sheet;
    std::printf("granadad: video %s backend, %dx%d window%s\n",
                video.kind() == render3d::VideoKind::Headless ? "headless" : "gpu", video.width(),
                video.height(), ", 3D world");

    render::Framebuffer frame(options.smoke.session.width, options.smoke.session.height);
    /// F12 was pressed: the next presented frame is read back and written.
    bool screenshotPending = false;

    bool mouseLook = true;
    video.setRelativeMouse(true);
    // THE PARITY PASS. THE POINTER COMES BACK WHEN A PAGE IS UP, and this is
    // the whole of the mechanism: one bool that says which of the two mouse
    // modes the window is in, flipped at the top of the frame off
    // pointer_page_open(). Relative mode is mouselook and hides the cursor;
    // absolute mode is a pointer over a full-screen page, which is the only
    // time the game has anything for a pointer to point AT.
    //
    // The owner asked for "easily navigatable with controller or mouse or
    // keyboard" and the mouse half of that was one call away the whole time --
    // the hit-tests were written and tested, the window was simply never taking
    // the pointer out of the corner. F3 still forces relative mode off entirely
    // for a player who wants their cursor to alt-tab; that is unrelated and
    // untouched.
    bool pointerLive = false;
    /// What SDL was last told. Kept so the flip is an EDGE and not a call every
    /// frame, and so F3's own toggle and the page's both read off one place.
    bool relativeMouse = true;
    /// The last place the pointer was seen this frame, and whether it moved --
    /// see the MOUSE_MOTION case on why the hover is resolved once per frame
    /// and not once per event.
    int pointerX = 0;
    int pointerY = 0;
    bool pointerMoved = false;

    // Whichever pad turned up first. One player, one pad.
    //
    // THE COUNT IS PRINTED UNCONDITIONALLY, ZERO INCLUDED. Before this, the
    // only gamepad line this build ever printed was "connected", which meant
    // a reader of stdout could not tell "SDL looked and found nothing" apart
    // from "this code never ran" -- exactly the gap that made an empirical
    // check of Steam Input routing depend on a human pressing a physical
    // button. A verifier (drive-windowed.ps1's own stdout capture, a CI run
    // with no controller attached, a player who wants to know why a pad is
    // not doing anything) can now read this line and know for certain.
    SDL_Gamepad* pad = nullptr;
    {
        int count = 0;
        SDL_JoystickID* ids = SDL_GetGamepads(&count);
        std::printf("granadad: gamepads detected=%d\n", count);
        if (ids != nullptr) {
            if (count > 0) {
                pad = SDL_OpenGamepad(ids[0]);
            }
            SDL_free(ids);
        }
    }
    if (pad != nullptr) {
        std::printf("granadad: gamepad '%s' connected\n", SDL_GetGamepadName(pad));
    }

    // --- THE VIRTUAL PAD, VERIFICATION ONLY -------------------------------
    //
    // ATTACHED BEFORE THE LOOP, DRIVEN INSIDE IT, and everything downstream is
    // the shipped path -- see PadBeat's header on why that is the whole point.
    // SDL_EVENT_GAMEPAD_ADDED fires during the first poll and the ordinary
    // handler above opens it into `pad`, exactly as a controller plugged in
    // mid-game does.
    PadDriver padDriver;
    (void)padDriver.attach(options.padScript, options.padShotDir);
    // A --pad-saves drive that loaded a save picks the script up where the
    // last window left it (ClientHandoff::padResume), not from the top.
    if (handoff.padResume > 0 && padDriver.live()) {
        padDriver.at = std::min(handoff.padResume, padDriver.beats.size());
        std::printf("granadad: --padscript: resumed at beat %d after the load\n",
                    static_cast<int>(padDriver.at));
        (void)std::fflush(stdout);
    }
    handoff.padResume = 0;
    bool padResumesAfter = false;

    // --- THE SCRIPTED DEMO -------------------------------------------------
    //
    // See render/demo.hpp. Three things change while it is running and nothing
    // changes when it is not:
    //
    //   1. THE CADENCE IS FIXED. One simulation step per rendered frame,
    //      instead of StepPump's wall-clock catch-up, so demo frame N is the
    //      same picture on a 60 Hz laptop, a 144 Hz desktop and inside a
    //      capture. The wall clock is used only to SLEEP so the route does not
    //      play at double speed; it cannot change what is drawn.
    //   2. THE PLAYER'S HANDS ARE OFF IT. `listening` below is forced true, so
    //      no key, stick, trigger or held movement reaches the session, and
    //      mouse look is off. ESCAPE ends the run -- the one input that still
    //      does anything, because a demo you cannot stop is a demo nobody dares
    //      start.
    //   3. THE ROUTE OWNS MoveInput. The director hands back the same struct a
    //      held W does, which is why the walk in the demo is the walk in the
    //      game and not a camera on rails.
    std::unique_ptr<render::DemoDirector> demo;
    if (options.demo) {
        demo = std::make_unique<render::DemoDirector>(options.demoSection, options.demoShotDir);
        mouseLook = false;
        std::printf("granadad: DEMO -- %d frames from '%s' at %d steps/frame\n",
                    render::demoFrameCount(options.demoSection),
                    options.demoSection.empty() ? "the top" : options.demoSection.c_str(), 1);
        if (!options.demoShotDir.empty()) {
            std::printf("granadad: DEMO -- frames to %s\n",
                        options.demoShotDir.string().c_str());
        }
        (void)std::fflush(stdout);
    }

    // --- CASE WATCH --------------------------------------------------------
    //
    // See render/case_watch.hpp. The same three demo rules hold and nothing
    // changes when it is off: the cadence is fixed (one step per frame, from
    // the tape), the player's hands are off it (ESC alone still works, the
    // same swallow as the demo's), and the tape owns MoveInput. The drive is
    // recorded HERE, headless, before the first frame -- the identical
    // runCaseLine the --case harness runs -- and the loop below replays it.
    std::unique_ptr<render::CaseWatchDirector> watch;
    if (options.caseWatch) {
        watch = std::make_unique<render::CaseWatchDirector>(
            render::recordCaseDrive(options.smoke), options.caseWatchShotDir);
        mouseLook = false;
        const render::CaseWatchDrive& drive = watch->drive();
        std::printf(
            "granadad: WATCH -- THE QUIET TENANT: drive recorded, %zu op(s), %d step(s), "
            "beats=%d/%d mask=%d\n",
            drive.ops.size(), static_cast<int>(drive.stepCount), static_cast<int>(drive.beats),
            static_cast<int>(drive.beatsWanted), static_cast<int>(drive.mask));
        std::printf("granadad: WATCH -- %d frame(s) planned at 60/s (~%d s). ESC leaves.\n",
                    static_cast<int>(watch->plannedFrames()),
                    static_cast<int>(watch->plannedFrames() / 60));
        if (!options.caseWatchShotDir.empty()) {
            std::printf("granadad: WATCH -- beat frames to %s\n",
                        options.caseWatchShotDir.string().c_str());
        }
        (void)std::fflush(stdout);
    }

    // The body advances on a fixed 60 Hz cadence whatever the frame rate does,
    // so what the simulation sees is a whole number of identical steps and a
    // slow machine plays the same game as a fast one. StepPump owns that, and
    // owns the mouse-look carry that a frame producing zero steps used to drop
    // on the floor — see granadad/render/step_pump.hpp.
    render::StepPump pump;
    using Clock = std::chrono::steady_clock;
    Clock::time_point last = Clock::now();

    // HOLD AND TOGGLE, on both of them. Players disagree about whether sprint
    // and crouch should latch and the argument has no winner, so the same key
    // does both: a tap latches, a hold holds. render::HoldToggle owns the rule
    // and tests/test_controls.cpp owns the proof.
    // NINE AND THE STICKS: RUN IS A PLAIN HOLD. The tap-to-walk toggle is
    // cut (a pad picks its gait off the stick's magnitude, and SNEAK is the
    // quiet stance every theft resolves off), so sprint no longer needs a
    // HoldToggle's tap/hold judgement -- down is running, up is not. Crouch
    // keeps the HoldToggle: tap latches, hold holds.
    bool sprintHeld = false;
    render::HoldToggle crouch;
    std::int64_t stepClock = 0;
    int quickSlot = 0;
    // COMBAT. THE ATTACK-ARMED SELF-GUARD, a plain held bool. Attack
    // is now a down-edge/release-edge pair: the down edge starts the sim's hold
    // clock, the release edge resolves the swing. But every UP edge in this loop
    // reaches released() DIRECTLY, bypassing route_menu_key -- so a press the
    // district-map fast-travel branch or a lockpick or pointerLive already ate
    // still emits a release. This flag is set ONLY inside the world pressed()
    // Attack branch below; released() resolves a swing only when it is set, and
    // clears it. A page-consumed press never set it, so its release is inert --
    // no phantom world swing. Unlike the wheel, there is no press-step timestamp
    // to keep: the SIM owns the charge counter (it advances every movement step
    // and the tier is measured room-side), so the client only guards the edges.
    bool attackHeld = false;
    // S13. THE TRIGGERS' OWN EDGE STATE. SDL reports LT/RT as AXES, never as
    // button events, so kPadTable can never produce them; the poll after the
    // stick section synthesizes pressed()/released() on threshold crossings
    // and these two remember which side of the threshold each trigger was on
    // last frame. They clear themselves the frame a pad goes away (or goes
    // quiet behind a menu): livePad reading null is an ordinary release edge.
    bool leftTriggerDown = false;
    bool rightTriggerDown = false;
    // THE B SEAM, BOTH EDGES. The down edge of PadEast is remapped to Escape
    // while a page is up (pageBackRemap); this remembers that it was, so the
    // UP edge is released as Escape too and never reaches Crouch's release
    // -- which ran setCrouched() and put the page the Escape had just backed
    // out to straight back down. See render::PadBackEdge.
    render::PadBackEdge padBack;
    // THE PARITY PASS. The left stick's own latch state while a page owns the
    // input -- see the stickNav block in the frame loop. The third is the
    // RIGHT stick's vertical latch, the ward map's zoom (nine and the sticks:
    // the triggers are the map's sub-tabs now, so the zoom went to the stick
    // nobody else reads under a page).
    bool navStickVertical = false;
    bool navStickHorizontal = false;
    bool navStickZoom = false;
    // UI-EA-SPEC sec. 2, contract (c): the device edge. noteInputDevice()
    // is called on every press and is deliberately quiet about whether the
    // hand actually CHANGED; the tutor bands want the change alone, so the
    // loop keeps yesterday's answer and wakes them on the flip.
    render::InputDevice lastPromptDevice = session.promptDevice();

    bool running = true;
    /// JUSTICE BUILD: the end rows' A NEW MAN, read beside quitRequested.
    bool newMan = false;
    /// PHASE 14: NEW GAME on the title, and a LOAD already built.
    bool newGame = false;
    bool loadNext = false;
    std::int64_t frames = 0;
    // PHASE 15+ (Lane F): the picture's edge, and the window mode applied.
    bool thumbWasWanted = false;
    int appliedWindowMode = video.fillScreen() ? 1 : 0;
    int appliedWindowSize = 0;  // LAYOUT PASS (P15+): 0 = as opened
    /// The demo's next frame deadline. See the throttle at the foot of the loop.
    Uint64 demoDeadlineNs = 0;
    // ---- PHASE 15+ (LANE S): --fps-hold -----------------------------------
    double fpsHoldWarm = 0.0;
    double fpsHoldTimed = 0.0;
    double fpsHoldWorstMs = 0.0;
    std::int64_t fpsHoldFrames = 0;
    int fpsHoldVoicesPeak = 0;
    // ---- end PHASE 15+ (LANE S) -------------------------------------------
    // ==== PHASE 15+ FEEL (P1/P2): A KEY BELONGS TO THE SCREEN IT WAS PRESSED
    // ON. For a few frames after any screen change -- the world coming up off
    // the character screen or a load, a page opening or closing -- fresh
    // presses and the mouse's look are dropped, so BEGIN's Enter can't talk
    // to Petra and a cursor recentre can't turn the opening's head. The
    // title is the one first screen with nothing before it: never eaten.
    // A plain run only; the scripted drives are committed lines. ====
    const bool swallowLive = plainInteractive(options);
    constexpr int kSwallowBootFrames = 20;
    constexpr int kSwallowPageFrames = 8;
    int swallowFrames = (swallowLive && !titleRun) ? kSwallowBootFrames : 0;
    bool swallowPageWas = pointer_page_open(session);
    // ==== end PHASE 15+ FEEL ====
    while (running) {
        sim::MoveInput held;
        SDL_Event event;
        // ==== PHASE 15+ FEEL (P1): the page edge starts the swallow. ====
        {
            const bool pageNow = pointer_page_open(session);
            if (pageNow != swallowPageWas) {
                swallowPageWas = pageNow;
                if (swallowLive && swallowFrames < kSwallowPageFrames) {
                    swallowFrames = kSwallowPageFrames;
                }
            }
        }
        // ==== end PHASE 15+ FEEL ====
        // WHICH MOUSE THE WINDOW HAS, decided once, before a single event is
        // read. Ahead of the pump on purpose: the page this pointer will click
        // on is the page that was DRAWN last frame, so the hit-tests and the
        // picture agree by construction rather than by a frame's luck.
        {
            // A PAGE OUTRANKS mouseLook, not the other way round. F3 is "give
            // me my cursor back to alt-tab with"; a page is "there is something
            // on screen to point at". Both want the pointer out, so the page
            // does not need F3's permission -- and when the page closes, the
            // window goes back to whatever F3 last left mouseLook saying.
            const bool wantPointer = pointer_page_open(session) && !session.awaitingKey();
            const bool wantRelative = mouseLook && !wantPointer;
            if (wantPointer != pointerLive || wantRelative != relativeMouse) {
                pointerLive = wantPointer;
                relativeMouse = wantRelative;
                video.setRelativeMouse(relativeMouse);
            }
        }
        // WHAT A KEY DOES, in one place, whatever pressed it. Called from the
        // keyboard, the mouse and the pad, so a verb bound to PAD_A and a verb
        // bound to E go down exactly the same path and cannot drift apart.
        const auto pressed = [&](render::Key key) {
            if (key == render::Key::None) {
                return;
            }
            // THE OPTIONS PAGE EATS THE NEXT KEY WHEN IT IS LISTENING. Before
            // any binding lookup, because the whole point of "press a key" is
            // that the key's current meaning does not matter.
            if (session.awaitingKey()) {
                // ESC cancels, and so do the pad's B and START -- the universal
                // back and the pause button, which the settings page says out
                // loud ("PRESS A KEY. B CANCELS.") and which can therefore not
                // be bound to anything, exactly as ESC cannot. A grammar key
                // that could be captured into a verb would strand the grammar.
                const bool cancel = key == render::Key::Escape || key == render::Key::PadEast ||
                                    key == render::Key::PadStart;
                session.bindAwaited(cancel ? render::Key::None : key);
                if (!cancel) {
                    (void)render::saveControls(session.controls(), controlsFile);
                }
                return;
            }
            const render::Action action = session.controls().actionFor(key);
            switch (action) {
                // #85. ONE BUTTON, CONTEXT-RESOLVED. session.interact() is the
                // WHOLE rule (stance, then who/what is faced) -- see its own
                // header. Was Interact + Examine + Steal + Lift + Rest.
                case render::Action::Interact:
                    session.interact();
                    return;
                // COMBAT. Attack is a DOWN-EDGE now, not a one-shot. It arms the
                // self-guard and starts the sim's hold clock via
                // Session::attackDown(); the swing itself resolves on the
                // release edge (see released()). The tier -- tap (Subdue) or
                // hard (Intent::Harm) -- is measured room-side across the hold,
                // so the client resolves nothing here. Set the armed flag ONLY
                // on this world path so a page-consumed press fires no phantom
                // swing on its release.
                case render::Action::Attack:
                    attackHeld = true;
                    session.attackDown();
                    return;
                // #85. Was Jump + Traverse + DropDown. session.vertical() is
                // the rule: climb (mantle-or-leap) first, a drop if there is
                // a ledge to step off, an ordinary hop if neither.
                case render::Action::Vertical:
                    session.vertical();
                    return;
                case render::Action::Crouch:
                    crouch.press(stepClock);
                    session.setCrouched(crouch.active());
                    return;
                // NINE AND THE STICKS: RUN is a plain hold -- see sprintHeld.
                case render::Action::Sprint:
                    sprintHeld = true;
                    return;
                // #85. ONE SCREEN, PAGES. Was Journal + Keys + Character +
                // Map + Letters + Options. The pages step on the raw bumpers
                // and brackets inside route_menu_key now (the ring), so there
                // is no PagePrev/PageNext case here any more.
                case render::Action::Menu:
                    session.toggleNotesRemembered();  // PHASE 15+ (LANE J): the notes
                    return;
                // S13. THE COMBAT PAIR. Cast is an ordinary press, exactly
                // like Attack; Block is HELD, a plain bool rather than a
                // HoldToggle -- a latched guard is a footgun in a fight, and
                // Session::setBlocking's own header says where the hold
                // actually becomes the room's fact.
                case render::Action::Cast:
                    session.castEquipped();
                    return;
                case render::Action::Block:
                    session.setBlocking(true);
                    return;
                // THE TENTH. THE WARD MAP -- the owner's own ask: "a map that
                // they can press M to see". The same key closes it; ESC (and
                // B) closes it through the Pause branch below (districtMapOpen
                // is part of menuOpen()). A pad reaches it as a page of NOTES.
                case render::Action::Map:
                    session.toggleNotes(render::NotesTab::Map);  // PHASE 15+ (LANE J)
                    return;
                // WAIT. Oblivion's own T and SELECT; the pause menu's WAIT row
                // is the same door. toggleWait() closes it when it is up.
                case render::Action::Wait:
                    session.toggleWait();
                    return;
                case render::Action::QuickNext:
                    session.cycleQuick(+1);
                    quickSlot = session.quickSlot();
                    return;
                case render::Action::QuickPrev:
                    session.cycleQuick(-1);
                    quickSlot = session.quickSlot();
                    return;
                case render::Action::Screenshot:
                    // 3D BUILD. THE SHUTTER CAPTURES THE COMPOSITED FRAME: the
                    // 3D world under the HUD, read back off the backend when
                    // this frame is presented (present_frame's capture), the
                    // same picture --screenshot writes -- not the software
                    // overlay alone, which was the old F12 and showed a HUD
                    // over a black world.
                    screenshotPending = true;
                    return;
                // #85. RENAMED FROM Menu, unchanged body: the system panic/
                // save/quit screen, deliberately apart from the new Menu
                // above -- see controls.hpp's own note on why that reads as
                // one system and not two.
                case render::Action::Pause:
                    // ESCAPE BACKS OUT OF WHATEVER IS OPEN, and opens the pause
                    // menu when nothing is. IT USED TO QUIT THE GAME OUTRIGHT
                    // ON THAT SECOND BRANCH -- no confirmation, no way back if
                    // a finger slipped -- which is exactly the "eats your
                    // evening once and is never trusted again" this comment
                    // already warned about for every OTHER key. ESC gets the
                    // same warning applied to itself now: the pause menu is
                    // what opens, and only QUIT, chosen twice, closes anything.
                    // #85: session.menuOpen() replaces six named flags with
                    // the one predicate that also drives the Menu action now.
                    if (session.talking() || session.picking() || session.menuOpen() ||
                        session.pauseOpen() || session.waitOpen()) {
                        if (session.picking()) {
                            session.stopPicking();
                        } else {
                            session.closeConversation();
                        }
                        return;
                    }
                    session.togglePause();
                    return;
                // PHASE 15+ LANE H (begin): THE QUICK WHEEL opens on the press.
                case render::Action::QuickRadial:
                    session.openRadial();
                    return;
                // PHASE 15+ LANE H (end)
                default:
                    break;
            }
            // The quick slots, as one range rather than ten branches.
            const int slotBase = static_cast<int>(render::Action::QuickSlot1);
            const int slotIndex = static_cast<int>(action) - slotBase;
            if (slotIndex >= 0 && slotIndex < 10) {
                quickSlot = slotIndex;
                session.selectQuickSlot(quickSlot);
            }
            // UI-EA-SPEC sec. 2, contract (c): AN UNRECOGNIZED PRESS IS THE
            // REQUEST FOR HELP. A key that resolved to no action and was
            // wanted by no page reached the end of everything and did
            // nothing -- the one moment a quiet HUD earns its silence back
            // by raising the tutor bands. Session::noteTutorWake() is the
            // edge; HUD's band helpers hold and ease on their own clocks.
            if (action == render::Action::Count) {
                session.noteTutorWake();
            }
        };

        const auto released = [&](render::Key key) {
            const render::Action action = session.controls().actionFor(key);
            if (action == render::Action::Crouch) {
                crouch.release(stepClock);
                session.setCrouched(crouch.active());
            } else if (action == render::Action::Sprint) {
                sprintHeld = false;
            } else if (action == render::Action::Attack) {
                // COMBAT. RESOLVES THE SWING on the release edge -- hard iff the
                // hold reached kHardSwingHoldSteps, measured room-side. GUARDED
                // by attackHeld, which the world pressed() Attack branch is the
                // only place to set: this released() is reached DIRECTLY on
                // every up edge (bypassing route_menu_key), so a press eaten by
                // the district-map fast-travel branch, a lockpick, or a
                // pointerLive-consumed MouseLeft never armed it, and its release
                // does nothing here. Disarm on the way out so the next press
                // starts clean.
                if (attackHeld) {
                    attackHeld = false;
                    session.attackUp();
                }
            } else if (action == render::Action::Block) {
                // S13. LOWERS THE GUARD. Held means blocking, up means not,
                // no latch -- see the press side's own note.
                session.setBlocking(false);
            } else if (action == render::Action::QuickRadial) {
                // PHASE 15+ LANE H: letting go takes up the leaned-toward slot.
                session.closeRadial(true);
            }
        };

        // 3D BUILD: raylib's keys and pointer onto SDL's queue, ahead of the
        // drain -- see VideoBridge. The pad's own events are already there.
        bridge.pump(video, frame.width(), frame.height());
        while (SDL_PollEvent(&event)) {
            // THE DEMO OWNS THE INPUT, and this is the one place that has to
            // say so -- ahead of every handler, so nothing below can be reached
            // by accident. The close button and ESCAPE still work, because an
            // unattended route the watcher cannot stop is worse than no route.
            // CASE WATCH keeps the identical rule for the identical reason.
            if (demo != nullptr || watch != nullptr) {
                if (event.type == SDL_EVENT_QUIT ||
                    (event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat &&
                     event.key.scancode == SDL_SCANCODE_ESCAPE)) {
                    running = false;
                }
                continue;
            }
            // ==== PHASE 15+ FEEL (P1/P2): eaten while the screen settles.
            // Ups still pass -- every release handler is a no-op for a key it
            // never saw go down. ====
            if (swallowFrames > 0 &&
                ((event.type == SDL_EVENT_KEY_DOWN && event.key.scancode != SDL_SCANCODE_F12) ||
                 event.type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
                 event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN ||
                 (event.type == SDL_EVENT_MOUSE_MOTION && !pointerLive))) {
                continue;
            }
            // ==== end PHASE 15+ FEEL ====
            switch (event.type) {
                case SDL_EVENT_QUIT:
                    running = false;
                    break;
                // HOT-PLUG. A pad Steam Input starts (or stops) translating
                // AFTER this window already has focus -- launch first, then
                // route the Steam Controller, or alt-tab to configure Steam --
                // arrives here exactly like a pad that was plugged in the
                // whole time, because the event pump runs every frame
                // unconditionally. Both branches print the SAME "gamepads
                // detected=" line the startup enumeration above does, so a
                // verifier watching stdout sees one consistent count that
                // moves, rather than a "connected" line with nothing to
                // compare it against.
                case SDL_EVENT_GAMEPAD_ADDED: {
                    int count = 0;
                    SDL_JoystickID* liveIds = SDL_GetGamepads(&count);
                    if (liveIds != nullptr) {
                        SDL_free(liveIds);
                    }
                    std::printf("granadad: gamepad ADDED, gamepads detected=%d\n", count);
                    if (pad == nullptr) {
                        pad = SDL_OpenGamepad(event.gdevice.which);
                        if (pad != nullptr) {
                            std::printf("granadad: gamepad '%s' connected\n",
                                        SDL_GetGamepadName(pad));
                        }
                    }
                    break;
                }
                case SDL_EVENT_GAMEPAD_REMOVED: {
                    if (pad != nullptr &&
                        SDL_GetGamepadID(pad) == event.gdevice.which) {
                        SDL_CloseGamepad(pad);
                        pad = nullptr;
                        sprintHeld = false;
                        crouch.clear();
                    }
                    int count = 0;
                    SDL_JoystickID* liveIds = SDL_GetGamepads(&count);
                    if (liveIds != nullptr) {
                        SDL_free(liveIds);
                    }
                    std::printf("granadad: gamepad REMOVED, gamepads detected=%d\n", count);
                    break;
                }
                case SDL_EVENT_GAMEPAD_BUTTON_DOWN: {
                    // SHIP NOTE MOVE 3: a pad press flips every prompt into
                    // pad vocabulary, live -- see Session::promptDevice().
                    session.noteInputDevice(render::InputDevice::Pad);
                    // THE B SEAM, CLOSED AT THE EDGE. While a page owns the
                    // input, East IS Escape -- remapped ONCE, here, so the
                    // router and the fall-through pressed() read the same
                    // key and one press cannot both close the casebook and
                    // reach Crouch's binding (the CROUCHED-banner seam the
                    // ship note's drive found). Not while the options page
                    // is listening for a key: a rebinding must capture the
                    // real PadEast. See render::pageBackRemap and
                    // route_menu_key's own header.
                    const render::Key key = padBack.down(
                        key_of_pad_button(event.gbutton.button),
                        pointer_page_open(session) && !session.awaitingKey());
                    if (!route_menu_key(session, key)) {
                        pressed(key);
                    }
                    break;
                }
                case SDL_EVENT_GAMEPAD_BUTTON_UP:
                    // The release of a remapped B is Escape's release (which
                    // nothing listens for), never Crouch's -- see padBack.
                    released(padBack.up(key_of_pad_button(event.gbutton.button)));
                    break;
                case SDL_EVENT_KEY_DOWN: {
                    const render::Key key = key_of_scancode(event.key.scancode);
                    // SHIP NOTE MOVE 3 -- through noteInputKey, so an
                    // unmapped scancode (Key::None) is nobody, not the
                    // keyboard.
                    session.noteInputKey(key);
                    if (event.key.repeat) {
                        // A held key is not a stream of presses. The one place
                        // repeat is wanted is walking a long list, and the menu
                        // router below takes it.
                        (void)route_menu_key(session, key, /*repeat=*/true);  // R3-PLAY
                        break;
                    }
                    // NINE AND THE STICKS: NOTHING IS HARD-CODED HERE ANY
                    // MORE. F3's free-mouse toggle is cut (alt-tab already
                    // gives the cursor back, and every page brings it out on
                    // its own -- see pointerLive); F1/F2 are cut with the
                    // KeysPage/OptionsPage actions (the pause menu's CONTROLS
                    // and SETTINGS rows are the door on both devices). Every
                    // key goes router first, then the binding table.
                    if (route_menu_key(session, key)) {
                        break;
                    }
                    pressed(key);
                    break;
                }
                case SDL_EVENT_KEY_UP:
                    released(key_of_scancode(event.key.scancode));
                    break;
                case SDL_EVENT_MOUSE_BUTTON_DOWN: {
                    // SHIP NOTE MOVE 3: mouse and keyboard are one device.
                    session.noteInputDevice(render::InputDevice::KeyboardMouse);
                    // THE POINTER FIRST, WHEN THERE IS ONE. `pointerLive` is
                    // only ever true while a page is up (see its declaration),
                    // and while a page is up a left click is a click ON THE
                    // PAGE -- never Action::Attack, which is what it used to be
                    // and which meant clicking a lead in the casebook threw a
                    // punch at whoever was standing in front of you.
                    if (pointerLive && !session.awaitingKey()) {
                        if (event.button.button == SDL_BUTTON_RIGHT) {
                            // RIGHT-CLICK IS BACK, the same gesture and the
                            // same reason as run_creation_window()'s, and the
                            // same route the pad's B now takes.
                            if (!route_menu_key(session, render::Key::Escape)) {
                                pressed(render::Key::Escape);
                            }
                            break;
                        }
                        if (event.button.button != SDL_BUTTON_LEFT) {
                            break;
                        }
                        // Already in framebuffer pixels -- VideoBridge
                        // converted through the backend's placement.
                        if (session_pointer(session, frame.width(), frame.height(),
                                            static_cast<int>(event.button.x),
                                            static_cast<int>(event.button.y), true)) {
                            break;
                        }
                    }
                    const render::Key key = key_of_mouse_button(event.button.button);
                    if (!route_menu_key(session, key)) {
                        pressed(key);
                    }
                    break;
                }
                case SDL_EVENT_MOUSE_BUTTON_UP:
                    released(key_of_mouse_button(event.button.button));
                    break;
                case SDL_EVENT_MOUSE_WHEEL: {
                    // The wheel walks the quick bar, and it walks a long list
                    // when one is open -- which is what a wheel is for.
                    if (event.wheel.y == 0) {
                        break;
                    }
                    session.noteInputDevice(render::InputDevice::KeyboardMouse);
                    const render::Key key =
                        event.wheel.y > 0 ? render::Key::WheelUp : render::Key::WheelDown;
                    if (!route_menu_key(session, key)) {
                        pressed(key);
                    }
                    break;
                }
                case SDL_EVENT_MOUSE_MOTION:
                    if (pointerLive && !session.awaitingKey()) {
                        // HOVER MIRRORS THE CURSOR. Not a second highlight the
                        // pad cannot see -- see session_pointer's header.
                        //
                        // RECORDED HERE, RESOLVED ONCE PER FRAME, and that is
                        // not a refinement -- the first version hit-tested
                        // inside this case and FROZE THE GAME the moment the
                        // pointer crossed the ward map. A mouse produces
                        // motion events far faster than frames, and the map's
                        // hit-test has to rebuild DistrictMapState (which
                        // gathers every person standing in the selection) and
                        // re-compose the whole page to get the viewport the
                        // plan was drawn through. Dozens of those per frame is
                        // a hang, and it was one. The pointer can only be in
                        // one place when the frame is drawn, so only the last
                        // position of the batch can matter. (Framebuffer
                        // pixels already -- see VideoBridge.)
                        pointerX = static_cast<int>(event.motion.x);
                        pointerY = static_cast<int>(event.motion.y);
                        pointerMoved = true;
                        break;
                    }
                    // PHASE 15+ LANE H (begin): while the quick wheel is held
                    // the mouse leans the pick instead of turning the head.
                    if (session.radialOpen()) {
                        session.radialPoint(event.motion.xrel, event.motion.yrel);
                        break;
                    }
                    // PHASE 15+ LANE H (end)
                    if (mouseLook && !session.awaitingKey()) {
                        // THROUGH THE SETTINGS, AND RAW. Sensitivity and
                        // invert-Y are applied once, here, by
                        // render::MouseSettings; nothing smooths, filters or
                        // accelerates it on the way -- see MouseSettings and
                        // sim::PlayerBody::step. Into the PUMP rather than into
                        // a frame local, because a frame that runs no step must
                        // still keep the rotation.
                        const render::MouseSettings& mouse = session.controls().mouse;
                        pump.addLook(
                            mouse.yawFor(static_cast<std::int32_t>(event.motion.xrel)),
                            mouse.pitchFor(static_cast<std::int32_t>(event.motion.yrel)));
                    }
                    break;
                default:
                    break;
            }
        }

        if (swallowFrames > 0) {
            --swallowFrames;  // PHASE 15+ FEEL (P1/P2)
        }
        // THE HOVER, ONCE, off the last position of whatever batch of motion
        // events this frame brought in. See the MOUSE_MOTION case.
        if (pointerMoved) {
            pointerMoved = false;
            if (pointerLive && !session.awaitingKey()) {
                (void)session_pointer(session, frame.width(), frame.height(), pointerX, pointerY,
                                      false);
            }
        }

        // UI-EA-SPEC sec. 2, contract (c): THE HAND CHANGED, WAKE THE TUTORS.
        // Once per frame, off the edge alone -- the labels already re-worded
        // themselves live (promptDevice is read at draw time); this is the
        // accompanying "here is what your new hand does" moment.
        if (session.promptDevice() != lastPromptDevice) {
            lastPromptDevice = session.promptDevice();
            session.noteTutorWake();
        }

        // Held keys move the body — unless somebody is talking to you, in which
        // case the movement keys are walking a list and must not also walk you
        // out of the room.
        //
        // #85 CLOSES A GAP THE SURVEY FOUND: this used to check talking() ||
        // picking() || optionsOpen() || pauseOpen() and NOT the casebook, the
        // keys page, the character sheet, the map or the letters -- so
        // holding W with any of those five open did not walk the topic
        // cursor a second time (route_menu_key already eats that discrete
        // press) but DID keep walking the player's own body underneath the
        // page, silently, every step. session.menuOpen() is the one
        // predicate that now answers "is a page currently eating the
        // keyboard" for all six of them, so this and route_menu_key's own
        // per-page checks and every toggle*()'s own exclusivity block read
        // off the same six flags instead of three hand-kept copies of the
        // list.
        // NOT WHILE session.firstRun() -- the brand-new-game opening casebook
        // (SessionConfig::openingPage) is the ONE exception: Session::step()
        // itself dismisses it on the first movement it sees ("FIRST STEP
        // CLOSES THE OPENING PAGE", its own comment), which needs the
        // movement KEY POLLED in the first place. Gating that read on
        // menuOpen() -- true here too, since the opening page IS the
        // casebook -- would mean the page can never be dismissed by walking
        // at all: `held` stays zero forever, step() never sees a non-zero
        // MoveInput, and firstRun_ never clears. firstRun() is a true
        // one-shot (every discrete verb press clears it, in dismissOverlays()
        // and in every toggle*()), so this only widens the gap for that exact
        // window and closes again the moment anything else happens.
        const bool listening =
            demo != nullptr || watch != nullptr || session.talking() || session.picking() ||
            (session.menuOpen() && !session.firstRun()) || session.pauseOpen() ||
            session.waitOpen() || session.inCustody();
        // 3D BUILD: the held state is the bridge's, kept off the same edges
        // the events came from -- SDL_GetKeyboardState/SDL_GetMouseState
        // answer for a keyboard SDL no longer reads.
        const bool* keys = listening ? nullptr : bridge.held.data();
        const Uint32 mouseButtons = listening ? 0U : bridge.mouseMask;
        SDL_Gamepad* livePad = listening ? nullptr : pad;
        const render::ControlSettings& controls_now = session.controls();
        if (keys != nullptr) {
            const auto down = [&](render::Action action) {
                return action_is_down(controls_now, action, keys, mouseButtons, livePad);
            };
            if (down(render::Action::Forward)) {
                held.forward += 1;
            }
            if (down(render::Action::Back)) {
                held.forward -= 1;
            }
            if (down(render::Action::StrafeRight)) {
                held.strafe += 1;
            }
            if (down(render::Action::StrafeLeft)) {
                held.strafe -= 1;
            }
            if (down(render::Action::TurnRight)) {
                held.turn += 1;
            }
            if (down(render::Action::TurnLeft)) {
                held.turn -= 1;
            }
            // ==== PHASE 15+ FEEL (P7): keyboard pitch, at half the pad's
            // full-push look rate, through the same pump the mouse feeds. ====
            {
                const int tilt = (down(render::Action::LookUp) ? 1 : 0) -
                                 (down(render::Action::LookDown) ? 1 : 0);
                if (tilt != 0) {
                    pump.addLook(0, render::padLook(tilt * render::kStickMax,
                                                    controls_now.pad.lookBamPerSecond / 2, 1));
                }
            }
            // ==== end PHASE 15+ FEEL ====
            // NINE AND THE STICKS: PACE IS A HOLD. Down is sprinting, up is
            // the ordinary jog; the tap-to-walk toggle is cut (see
            // sprintHeld's own note). A pad still picks its gait off the
            // stick's magnitude below, which is where the slow walk lives on
            // a controller.
            held.walk = false;
            held.sprint = sprintHeld;
            // ==== PHASE 15+ FEEL (P7): a plain walk into a wall is a walk
            // into a wall. Climbing is JUMP's (Session::vertical tries the
            // haul first), never something the legs do on their own. ====
            if (swallowLive) {
                held.autoTraverse = false;
            }
            // ==== end PHASE 15+ FEEL ====
        }

        // --- the pad --------------------------------------------------------
        //
        // A REAL RADIAL DEADZONE and a cubed look curve, both in
        // render/controls.hpp with cases on them. The left stick steers and
        // picks a gait; the right stick looks.
        if (livePad != nullptr) {
            const render::PadSettings& padTuning = controls_now.pad;
            const render::Stick move = render::applyDeadzone(
                render::Stick{SDL_GetGamepadAxis(livePad, SDL_GAMEPAD_AXIS_LEFTX),
                              SDL_GetGamepadAxis(livePad, SDL_GAMEPAD_AXIS_LEFTY)},
                padTuning);
            if (move.x != 0 || move.y != 0) {
                held.strafe += render::stickIntent(move.x);
                held.forward -= render::stickIntent(move.y);  // stick +y is down
                const std::int64_t magnitude = render::stickMagnitude(move);
                const std::int64_t percent = magnitude * 100 / render::kStickMax;
                if (percent >= render::kAnalogueSprintPercent) {
                    held.sprint = true;
                } else if (percent < render::kAnalogueWalkPercent) {
                    held.walk = true;
                }
            }
            const render::Stick look = render::applyDeadzone(
                render::Stick{SDL_GetGamepadAxis(livePad, SDL_GAMEPAD_AXIS_RIGHTX),
                              SDL_GetGamepadAxis(livePad, SDL_GAMEPAD_AXIS_RIGHTY)},
                padTuning);
            // PHASE 15+ LANE H (begin): the right stick leans the quick
            // wheel while it is held, and turns nothing.
            if (session.radialOpen()) {
                session.radialStickAt(static_cast<float>(look.x) / static_cast<float>(render::kStickMax),
                                      static_cast<float>(look.y) / static_cast<float>(render::kStickMax));
            } else
            // PHASE 15+ LANE H (end)
            if (look.x != 0 || look.y != 0) {
                pump.addLook(render::padLook(look.x, padTuning.lookBamPerSecond, 1),
                             render::padLook(controls_now.mouse.invertY ? look.y : -look.y,
                                             padTuning.lookBamPerSecond, 1));
            }
        }

        // --- the triggers ---------------------------------------------------
        //
        // S13. SDL reports LT/RT as AXES (SDL_GAMEPAD_AXIS_*_TRIGGER, 0..32767),
        // never as SDL_EVENT_GAMEPAD_BUTTON_DOWN -- so kPadTable can never
        // produce Key::PadLeftTrigger/PadRightTrigger and the two sat in the
        // Key enum with no way to ever fire. Polled here into synthesized
        // pressed()/released() edges on threshold crossings, which finally
        // gives PadSettings::triggerDeadzonePercent -- persisted, sanitised
        // and parsed since the pad-readiness pass, read by nothing until now
        // -- its one reader. An edge, not a level, so a held trigger behaves
        // exactly like any held key: GUARD=LT stays down for as long as the
        // finger does, SWING=RT charges from its down edge and resolves on
        // its release (nine and the sticks: the two hands on the two
        // triggers, the owner's Oblivion pair). Runs OUTSIDE the
        // `livePad != nullptr` stick block on purpose -- a pad unplugged
        // mid-pull reads as an ordinary release edge instead of a stuck guard.
        //
        // THE PARITY PASS: `pad`, NOT `livePad`, AND A CAPTURE FOUND IT. This
        // block's own comment above says a trigger goes down "the same route a
        // physical button-down takes, menu router first" -- and it could not,
        // because `listening` nulls livePad the moment any page opens, so
        // every trigger read as RELEASED under exactly the pages the router
        // exists for. The ward map's zoom went on the triggers in this pass;
        // the first photograph of it came back at ZOOM 1/4 with both pulls in,
        // which is what sent me here. Reading `pad` restores the intent, and
        // costs nothing when no page is open: `livePad` IS `pad` then. A pad
        // that goes away still reads as a release, because SDL_GetGamepadAxis
        // is only consulted when the handle is non-null.
        {
            const std::int32_t threshold =
                controls_now.pad.triggerDeadzonePercent * render::kStickMax / 100;
            const auto triggerEdge = [&](bool& wasDown, SDL_GamepadAxis axis,
                                         render::Key key) {
                const bool isDown =
                    pad != nullptr && SDL_GetGamepadAxis(pad, axis) > threshold;
                if (isDown == wasDown) {
                    return;
                }
                wasDown = isDown;
                if (isDown) {
                    // The same route a physical button-down takes, menu
                    // router first -- a trigger bound to a verb must not
                    // outrank a page that is eating the keyboard.
                    if (!route_menu_key(session, key)) {
                        pressed(key);
                    }
                } else {
                    released(key);
                }
            };
            triggerEdge(leftTriggerDown, SDL_GAMEPAD_AXIS_LEFT_TRIGGER,
                        render::Key::PadLeftTrigger);
            triggerEdge(rightTriggerDown, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                        render::Key::PadRightTrigger);
        }

        // --- THE PARITY PASS: THE LEFT STICK WALKS A LIST -------------------
        //
        // WHAT WAS WRONG. `livePad` above is null for as long as a page owns
        // the input, which is right for the two analogue readers -- a leaned
        // stick must not walk the body around underneath an open map -- but it
        // also meant the stick was the one pad control that went completely
        // silent exactly when the player was most likely to be pushing it.
        // With the D-pad unbound as well (see route_menu_key), a pad could OPEN
        // the ward map and could FACE a building, and could not move the cursor
        // between them by any means at all.
        //
        // `pad`, NOT `livePad`, and gated on `listening` -- the mirror image of
        // the block above. Below a page the stick steers the body and this does
        // nothing; under one it steers the list and the body reader is the part
        // that is quiet. The two can never both be reading it.
        //
        // A LATCH, NOT A LEVEL, and the same two thresholds run_creation_window
        // already uses: one step when the push crosses kStickOn, and nothing
        // more until it comes back under kStickOff. An axis produces no press
        // event, so without the latch a leaned stick scrolls a list at the
        // frame rate, which is unusable -- the character screen learned that
        // first and this is the same lesson, not a second guess at it.
        //
        // THROUGH route_menu_key, AS THE ARROW KEY IT STANDS FOR. Not through
        // a parallel set of Session calls: a verb that exists for the stick
        // and not for the arrows is exactly the drift this whole pass is
        // about. ARROWS, NOT THE D-PAD KEYS, since violation #3: a raw arrow
        // is pure list movement on every page and can never resolve through a
        // binding, while a synthesized PadUp would hit the Menu surface's
        // toggle-reserved rule and a leaned stick would close the page it was
        // trying to scroll. The D-pad's own physical presses still arrive as
        // themselves.
        if (pad != nullptr && listening) {
            constexpr Sint16 kNavStickOn = 18000;
            constexpr Sint16 kNavStickOff = 9000;
            const auto stickNav = [&](bool& latched, SDL_GamepadAxis axis, render::Key negative,
                                      render::Key positive) {
                const int value = SDL_GetGamepadAxis(pad, axis);
                const int magnitude = value < 0 ? -std::max(value, -32767) : value;
                if (!latched && magnitude >= kNavStickOn) {
                    latched = true;
                    (void)route_menu_key(session, value < 0 ? negative : positive);
                } else if (latched && magnitude <= kNavStickOff) {
                    latched = false;
                }
            };
            stickNav(navStickVertical, SDL_GAMEPAD_AXIS_LEFTY, render::Key::Up,
                     render::Key::Down);
            stickNav(navStickHorizontal, SDL_GAMEPAD_AXIS_LEFTX, render::Key::Left,
                     render::Key::Right);
            // NINE AND THE STICKS: THE RIGHT STICK ZOOMS THE WARD MAP. The
            // triggers are the map's sub-tabs now (Oblivion's own LT/RT), so
            // the zoom ladder rides the one stick nothing reads under a page
            // -- up is in, down is out, the same latch, routed as the `=` and
            // `-` the map branch already reads raw. Only while the map is up:
            // no other page has a zoom, and a leaned right stick over the
            // casebook must not arrive at the map already latched.
            if (session.districtMapOpen()) {
                stickNav(navStickZoom, SDL_GAMEPAD_AXIS_RIGHTY, render::Key::Equals,
                         render::Key::Minus);
            } else {
                navStickZoom = false;
            }
        } else {
            // CLEARED THE MOMENT THE PAGE CLOSES, so a stick still leaned when
            // the map goes away does not arrive at the next page already
            // latched and swallow its first push.
            navStickVertical = false;
            navStickHorizontal = false;
            navStickZoom = false;
        }

        held.crouch = crouch.active();

        // THE ONLY THING THAT ACTUALLY QUITS. Session never touches SDL, so a
        // QUIT confirmed on the pause menu sets a flag and this is the one
        // place that reads it -- one frame after the confirming press, so the
        // menu's own last frame still draws before the window goes.
        if (session.quitRequested()) {
            running = false;
        }
        // PHASE 14: NEW GAME off the title, and a LOAD from anywhere. The load
        // is BUILT HERE, before anything comes down: a save that refuses
        // leaves the player exactly where they were, with the reason said
        // (on the title, on its own note row).
        if (savesLive && session.takeNewGameRequest()) {
            newGame = true;
            running = false;
        }
        if (savesLive) {
            if (const std::optional<std::filesystem::path> file = session.takeLoadRequest()) {
                std::string problem;
                std::unique_ptr<render::Session> next =
                    render::Session::loadSaveFile(client_session_config(options), *file, &problem);
                if (next != nullptr) {
                    handoff.loaded = std::move(next);
                    loadNext = true;
                    running = false;
                    padResumesAfter = true;
                } else {
                    session.noteLoadRefused(problem);
                }
            }
        }
        // PHASE 15 (Lane D): live world transition (sawn Outfall grate ->
        // outfall_dungeon, or Merle's lift floor -> docks_surface Epilogue).
        if (running && session.hasWorldTransition()) {
            std::unique_ptr<render::Session> next =
                session.executeWorldTransition(client_session_config(options));
            if (next != nullptr) {
                handoff.loaded = std::move(next);
                loadNext = true;
                running = false;
            }
        }
        // JUSTICE BUILD (HEARING PAGE LANE). THE ROPE'S OTHER ROW. A NEW MAN
        // ends this window's loop the same way QUIT does -- one frame after
        // the confirming press, so the plate's own last frame still draws --
        // and run_client answers main() with kRunClientNewMan, which loops
        // back to the creation window for a fresh run. LEAVE sets
        // quitRequested itself and takes the quit path above. There is no
        // save, so there is nothing to erase and nothing to load.
        if (session.runEnded() &&
            session.runEndReason() == render::Session::RunEndChoice::NewMan) {
            newMan = true;
            running = false;
        }

        // THE DEMO'S OWN TICK, ahead of the step so the input it hands back is
        // the input this frame is stepped with.
        if (demo != nullptr) {
            const render::DemoDirector::Tick tick = demo->advance(session);
            held = tick.move;
            if (!tick.running) {
                // THE ROUTE ENDS THE RUN, and it ends it on the end card's own
                // last frame rather than on a street corner -- which is the
                // difference between a demo finishing and a demo stopping.
                running = false;
            }
        }
        // THE WATCH'S OWN TICK, at the demo's station and under the demo's
        // contract -- with one difference the tape forces: a frame may step
        // the simulation ZERO times (a hold showing a plate, a card) or once
        // (a recorded step), never more, so the replayed session sees exactly
        // the drive's steps and nothing the watcher's eye was given costs a
        // byte of simulation.
        std::int32_t watchSteps = 0;
        if (watch != nullptr) {
            const render::CaseWatchDirector::Tick tick = watch->advance(session);
            held = tick.move;
            watchSteps = tick.steps;
            if (!tick.running) {
                running = false;
            }
        }

        const Clock::time_point now = Clock::now();
        const double frameSeconds = std::chrono::duration<double>(now - last).count();
        last = now;
        // ---- PHASE 15+ (LANE S): --fps-hold -------------------------------
        // Whole loop iterations, wall clock: input, steps, audio, the frame.
        if (options.fpsHold > 0) {
            if (fpsHoldWarm < 2.0) {
                fpsHoldWarm += frameSeconds;
            } else {
                if (fpsHoldFrames == 0 && audio != nullptr) {
                    audio->resetFrameCost();  // the timed window only
                }
                fpsHoldTimed += frameSeconds;
                ++fpsHoldFrames;
                fpsHoldWorstMs = std::max(fpsHoldWorstMs, frameSeconds * 1000.0);
                if (audio != nullptr) {
                    fpsHoldVoicesPeak = std::max(fpsHoldVoicesPeak, audio->mixer().activeVoices());
                }
                if (fpsHoldTimed >= static_cast<double>(options.fpsHold)) {
                    std::printf("granadad: fps hold -- %.1f s, %lld frames, min %.1f fps "
                                "(worst %.2f ms), avg %.1f fps, audio voices peak %d\n",
                                fpsHoldTimed, static_cast<long long>(fpsHoldFrames),
                                1000.0 / fpsHoldWorstMs, fpsHoldWorstMs,
                                static_cast<double>(fpsHoldFrames) / fpsHoldTimed,
                                fpsHoldVoicesPeak);
                    if (audio != nullptr) {
                        const auto& cost = audio->frameCost();
                        std::printf("granadad: fps hold -- audio on the frame thread: %llu calls, "
                                    "%.1f us avg, %.1f us worst, %.2f ms total (%.3f%% of the hold)\n",
                                    static_cast<unsigned long long>(cost.calls),
                                    cost.calls > 0 ? cost.totalUs / static_cast<double>(cost.calls) : 0.0,
                                    cost.worstUs, cost.totalUs / 1000.0,
                                    cost.totalUs / (fpsHoldTimed * 1.0e6) * 100.0);
                    }
                    running = false;
                }
            }
        }
        // ---- end PHASE 15+ (LANE S) ---------------------------------------
        // ONE STEP PER FRAME WHILE THE DEMO IS UP. See the director's
        // declaration: this is the whole of the demo's determinism, and it
        // costs the ordinary game nothing because the branch is never taken.
        // The watch takes the same gate with its 0-or-1 count, above.
        // ---- PHASE 15+ (LANE J): THE NOTES HOLD THE WORLD STILL (owner
        // ruling R6). Their own eases run; the world, its clock and the pump
        // don't, so closing them doesn't spend the held seconds in a burst.
        const bool notesHold = demo == nullptr && watch == nullptr && session.notesPausesWorld();
        if (notesHold) {
            session.stepNotesPaused();
        }
        // ---- end PHASE 15+ (LANE J) -----------------------------------------
        const std::int32_t steps = notesHold          ? 0
                                   : demo != nullptr  ? 1
                                   : watch != nullptr ? watchSteps
                                                      : pump.advance(frameSeconds);
        for (std::int32_t i = 0; i < steps; ++i) {
            ++stepClock;
            session.step(demo != nullptr || watch != nullptr ? held
                                                             : pump.nextStepInput(held));
        }

        // AUDIO, PER FRAME, per the plan: the clock for the beds' day/night
        // layer gains, then one update() of wall-clock dt for the crossfades,
        // sparse one-shot timers and the footstep cadence (dt is clamped
        // internally against pauses and hitches). After the step loop, so
        // the hour the beds shape to is the hour the steps just reached.
        if (audio != nullptr) {
            audio->setTimeOfDay(session.timeOfDay());
            // WEATHER: and the wind, the same one-way wire -- a blustering
            // period lifts the wind bed, a still fog drops it.
            audio->setWind(session.weather().windGain());
            audio->update(static_cast<float>(frameSeconds));
        }

        // THE CARD OWNS THE FRAME. Asked BEFORE drawFrame, because the card is
        // drawn after it and the HUD it would sit under is drawn inside it --
        // see Session::setHudStandDown and DemoDirector::cardOwnsFrame. Without
        // this the end card, which is the last thing a viewer of the demo ever
        // sees, carried a compass, a clock, a case trail with a green bar and a
        // building name hanging off its right border.
        if (demo != nullptr) {
            session.setHudStandDown(demo->cardOwnsFrame());
        }
        if (watch != nullptr) {
            session.setHudStandDown(watch->cardOwnsFrame());
            // THE WATCHER'S EYE, after the step and before the draw: the
            // tape's raw yaw whips compass-to-compass step to step (the
            // drive's walker steers by trying facings), which the replay's
            // one-step-per-frame cadence turned into a 60 Hz strobe through
            // the near wall -- the owner's "teleporting through walls ...
            // double vision". The sim has already stepped under the tape's
            // own yaw; this eases only what is about to be DRAWN. See
            // CaseWatchDirector::composeView.
            watch->composeView(session);
        }
        // This frame is the OVERLAY: the world is the backend's own 3D pass,
        // under it.
        session.drawFrame(frame);
        // THE CARD AND THE CAPTION GO ON LAST, over the finished frame, and
        // the shutter goes after them -- so what a capture holds is exactly
        // what the window presented, furniture included.
        if (demo != nullptr) {
            demo->drawOverlay(frame, session);
            demo->shutter(frame);
        }
        if (watch != nullptr) {
            watch->drawOverlay(frame, session);
            watch->shutter(frame);
        }
        // THE FRAME DUMP, LAST -- after every overlay and both shutters, so
        // what lands on disk is exactly what the window is about to present.
        // UI-EA-SPEC ship checklist (FLOW): NO LONGER SCRIPTED-RUNS-ONLY.
        // The transition grammar's evidence -- the boot veil rising, a page
        // easing open, a back-to-opener swap, the commit beat -- lives in
        // the ORDINARY windowed session, which the demo and the watch never
        // drive. The flag is still explicit opt-in, still VERIFICATION ONLY
        // (an hour of play would write two hundred thousand PNGs -- point it
        // at a scratch dir and keep the run short), and a run that never
        // passes it is byte-for-byte untouched.
        if (!options.frameDumpDir.empty()) {
            std::error_code frameDumpEc;
            std::filesystem::create_directories(options.frameDumpDir, frameDumpEc);
            char frameName[16];
            (void)std::snprintf(frameName, sizeof(frameName), "f%05lld.png",
                                static_cast<long long>(frames));
            (void)render::writePng(frame, (options.frameDumpDir / frameName).string());
        }
        ++frames;

        // 3D BUILD: the frame goes out through the backend -- the 3D pass,
        // then this frame as the overlay, then the swap -- and,
        // on the frame after F12, read back before the swap and written.
        if (screenshotPending) {
            screenshotPending = false;
            render::Framebuffer shot(1, 1);
            (void)present_frame(video, rig, session, frame, &shot);
            const bool needsUpscale = shot.width() == frame.width() && options.windowScale > 1;
            const render::Framebuffer output =
                needsUpscale ? render::upscaleNearest(shot, options.windowScale) : shot;
            if (render::writePng(output, "granadad-screenshot.png")) {
                std::printf("granadad: wrote granadad-screenshot.png (%dx%d, the 3D frame under the HUD)\n",
                            output.width(), output.height());
            } else {
                std::printf("granadad: FAILED to write granadad-screenshot.png\n");
            }
        } else {
            // ==== PHASE 15+ LANE F: the save's picture, on the frame a page
            // comes up over play (the pause menu, the wait card, the options),
            // and the window mode the VIDEO tab asked for. ====
            const bool thumbWanted = savesLive && session.wantsSaveThumbnail();
            // ON THE EDGE A PAGE COMES UP -- and again on every frame after
            // while the run still has NO picture at all (the first capture
            // came back empty), so a save off the real menu always carries
            // one. A run that has a picture pays the readback once a page.
            if (thumbWanted && (!thumbWasWanted || !session.hasSaveThumbnail())) {
                render::SaveThumb thumb;
                (void)present_frame(video, rig, session, frame, nullptr, &thumb);
                session.stageSaveThumbnail(std::move(thumb));
            } else {
                (void)present_frame(video, rig, session, frame, nullptr);
            }
            thumbWasWanted = thumbWanted;
            if (savesAllowed && session.controls().windowMode != appliedWindowMode) {
                appliedWindowMode = session.controls().windowMode;
                video.setFillScreen(appliedWindowMode == 1);
            }
            // ==== end PHASE 15+ LANE F ====
            // ==== LAYOUT PASS (P15+): the VIDEO tab's brightness and window
            // size. Display only; nothing here reaches the sim. ====
            video.setBrightness(render::brightnessGamma(session.controls().brightness));
            if (savesAllowed && session.controls().windowSize != appliedWindowSize) {
                appliedWindowSize = session.controls().windowSize;
                if (appliedWindowSize > 0 && appliedWindowSize <= render::kWindowSizeCount) {
                    const render::WindowSizeChoice& size =
                        render::kWindowSizes[static_cast<std::size_t>(appliedWindowSize - 1)];
                    video.setWindowSize(size.width, size.height);
                }
            }
            // ==== end LAYOUT PASS ====
        }

        // PACED FOR AN EYE, NOT FOR A BENCHMARK. VSync alone is whatever the
        // monitor happens to be, so a 144 Hz panel would run the route at 2.4x
        // and a capture with no window at several hundred. One step per frame
        // plus this floor is what makes the demo play at the same speed
        // everywhere -- and it is the ONLY place wall clock touches the demo,
        // which is why it cannot change a pixel.
        //
        // A DEADLINE, NOT A PER-FRAME SLEEP, and the difference was measured:
        // the first version slept `budget - spent` each frame and the route
        // came out at about 71 frames a second, because SDL_DelayNS on Windows
        // returns early and every frame kept its own error. Accumulating the
        // deadline makes the error self-correcting, and the short loop absorbs
        // an undersleep instead of banking it. A frame that genuinely overran
        // resets the deadline rather than trying to claw the time back, which
        // is what stops a hitch turning into a sprint.
        if (demo != nullptr || watch != nullptr) {
            constexpr Uint64 kBudgetNs = 1'000'000'000ULL / 60ULL;
            const Uint64 nowNs = SDL_GetTicksNS();
            demoDeadlineNs = demoDeadlineNs == 0 || nowNs > demoDeadlineNs + kBudgetNs
                                 ? nowNs + kBudgetNs
                                 : demoDeadlineNs + kBudgetNs;
            for (Uint64 t = SDL_GetTicksNS(); t < demoDeadlineNs; t = SDL_GetTicksNS()) {
                SDL_DelayNS(demoDeadlineNs - t);
            }
        }

        if (!padDriver.advance(frame)) {
            running = false;
        }
    }

    // PHASE 14: THE AUTOSAVE ON THE WAY OUT -- QUIT confirmed or the window
    // closed. Not off the title (nothing is being played), not on the way
    // to a load or a new game (the player chose to leave this one), not
    // after the rope, and silently not at all where a save is refused
    // (talking, custody): an autosave nobody asked for never says no.
    if (savesLive && !titleRun && !newGame && !loadNext && !newMan && !session.runEnded()) {
        if (session.autosave()) {
            std::printf("granadad: autosaved\n");
        }
    }

    // THE BORROW ENDS BEFORE THE LENDER DOES. `audio` (declared after
    // `session`) destructs first on the way out of this function, so the
    // session's borrowed pointer is detached here, while both are still
    // alive -- nothing below this line steps or toggles the session, but a
    // dangling pointer that is merely never used is still a dangling pointer.
    session.setAudio(nullptr);

    // A REBINDING SURVIVES THE PROCESS. Written on the way out as well as at
    // the moment it is made, so a slider moved on the options page is still
    // moved tomorrow.
    (void)render::saveControls(session.controls(), controlsFile);

    std::printf("granadad: %lld frame(s), body ended at (%d,%d,z%d)\n",
                static_cast<long long>(frames), session.body().tileX(), session.body().tileY(),
                session.body().band());

    // THE WATCH'S VERDICT, while the session still stands. The summary line
    // carries the same fields the --case harness prints, read off the REPLAYED
    // session; the twin line says whether the replay ended exactly where the
    // recorded drive did -- and a divergence is an exit 1, because a watch
    // that shows something other than what --case proves is not a watch.
    int watchExit = 0;
    if (watch != nullptr) {
        if (watch->finished()) {
            std::printf("granadad: WATCH -- %s\n", watch->endSummary(session).c_str());
            if (watch->twinMatched(session)) {
                std::printf("granadad: WATCH -- replay matched the drive, step for step\n");
            } else {
                std::printf(
                    "granadad: WATCH -- REPLAY DIVERGED FROM THE DRIVE -- what was watched is "
                    "not what --case proves\n");
                watchExit = 1;
            }
        } else {
            std::printf("granadad: WATCH -- stopped early (ESC or close), nothing owed\n");
        }
    }

    if (pad != nullptr) {
        SDL_CloseGamepad(pad);
    }
    if (padResumesAfter && padDriver.live()) {
        // The press that loaded is still held: the next window starts on the
        // beat after it.
        handoff.padResume = padDriver.at + (padDriver.held ? 1U : 0U);
    }
    padDriver.detach();
    // The window itself is main()'s and closes after this returns.

    // THE ENGINE GOES BEFORE SDL DOES, and this is the contract setAudio()'s
    // own header in session.hpp states -- "main.cpp detaches (setAudio(nullptr))
    // before its engine goes away." It never did. `audio` is a function-scope
    // unique_ptr, so its destructor used to run on `return`, which is AFTER
    // SDL_Quit() has already torn down the audio subsystem and the callback
    // thread the engine's stream belongs to. Closing a stream SDL has freed is
    // a use-after-free, and it announced itself exactly the way one does: the
    // windowed client exited 0xC0000374 (heap corruption) or 0xC0000005
    // (access violation) -- never during play, always on the way out.
    //
    // It was invisible for as long as nothing exercised a full windowed
    // session that ended by itself: --smoke and every test are headless and
    // never open a device, and a human closing the window got the same crash
    // after the window had already gone, where it reads as Windows tidying up.
    // `--demo` is what made it reproducible, because it plays to the end and
    // then quits on its own.
    //
    // Detach first so the Session cannot touch a dead engine, then drop the
    // engine, then let SDL go. Ordering only -- no hook, no sound and no sim
    // state changes, which is why the world hash cannot feel this.
    session.setAudio(nullptr);
    audio.reset();
    SDL_Quit();
    if (newMan && watchExit == 0) {
        return kRunClientNewMan;
    }
    if (newGame) {
        return kRunClientNewGame;
    }
    if (loadNext) {
        return kRunClientLoad;
    }
    return watchExit;
}


}  // namespace

int main(int argc, char** argv) {
    print_build_banner();

    bool stop = false;
    int exitCode = 0;
    const Options options = parse(argc, argv, stop, exitCode);
    if (stop) {
        return exitCode;
    }
    // LAYOUT PASS (P15+): TEXT SIZE is read before any page is drawn --
    // creation comes before there is a session to set it per frame.
    render::setPanelTextStep(
        render::loadControls(options.controlsFile.empty()
                                 ? std::filesystem::path(render::kControlsFileName)
                                 : options.controlsFile)
            .textSize);

    try {
        if (options.wantsCreation && options.creationHoldSeconds <= 0) {
            return run_creation_capture(options);
        }
        // CASE WATCH, ahead of the smoke branch on purpose: `--case-watch` on
        // its own never sets wantsSmoke, and a command line carrying both
        // flags plainly wants the watchable one. Straight into the client with
        // an unconfirmed CreationResult -- the watch drives the HARNESS'S
        // session (default sheet, the scripted hour), so the creation window
        // and the chargen application are both deliberately skipped; run_client
        // guards every chargen touch behind !caseWatch for exactly this.
        // 3D BUILD. ONE WINDOW FOR THE WHOLE LAUNCH, opened here and handed
        // to the creation screen and the world in turn -- see VideoBridge
        // and run_creation_window's header. Opened lazily, after the
        // headless branches above, so a capture or a report still opens
        // nothing.
        const auto open_video = [&options]() {
            render3d::BackendConfig config;
            config.width = options.smoke.session.width;
            config.height = options.smoke.session.height;
            config.windowScale = options.windowScale;
            config.modelDir = render3d::rigModelDir();
            config.staticDir = render3d::staticModelDir();
            std::unique_ptr<render3d::Backend> video = render3d::Backend::open(config);
            if (video == nullptr) {
                std::printf("granadad: could not open the window -- closing.\n");
            }
            return video;
        };
        // ---- PHASE 15+ LANE C: --creation-hold, the frame-rate proof -------
        if (options.wantsCreation && options.creationHoldSeconds > 0) {
            render3d::BackendConfig config;
            config.width = options.smoke.session.width;
            config.height = options.smoke.session.height;
            config.windowScale = options.windowScale;
            config.modelDir = render3d::rigModelDir();
            config.staticDir = render3d::staticModelDir();
            config.vsync = false;
            std::unique_ptr<render3d::Backend> video = render3d::Backend::open(config);
            if (video == nullptr) {
                return 1;
            }
            return run_creation_hold(options, *video);
        }
        // ---- end PHASE 15+ LANE C ---------------------------------------------
        if (options.caseWatch) {
            std::unique_ptr<render3d::Backend> video = open_video();
            if (video == nullptr) {
                return 1;
            }
            ClientHandoff watchHandoff;
            return run_client(options, render::CreationResult{}, *video, watchHandoff);
        }
        if (options.playthrough) {
            if (!options.playthroughDir.empty()) {
                std::error_code ec;
                std::filesystem::create_directories(options.playthroughDir, ec);
            }
            render::PlaythroughShutter shutter;
            if (!options.playthroughDir.empty()) {
                shutter = [&options](const render::Session& sess, std::string_view beat) {
                    Options beatOpts = options;
                    beatOpts.smoke.screenshot =
                        options.playthroughDir / (std::string(beat) + ".png");
                    render::Framebuffer software(sess.config().width, sess.config().height);
                    sess.drawFrame(software);
                    const bool ok = shutter_through_backend(beatOpts, sess, software);
                    if (ok) {
                        std::printf("granadad: wrote %s\n",
                                    beatOpts.smoke.screenshot.string().c_str());
                    }
                    return ok;
                };
            }
            const render::PlaythroughResult res =
                render::runPlaythroughLine(options.smoke.session, shutter);
            for (const render::PlaythroughBeat& b : res.beats) {
                std::printf("granadad: playthrough [%s] %s -- %s\n", b.ok ? "OK" : "FAIL",
                            b.name.c_str(), b.detail.c_str());
            }
            std::printf("granadad: %s\n", res.summary.c_str());
            return res.ok ? 0 : 1;
        }
        if (options.wantsSmoke) {
            render::SmokeRunConfig smoke = options.smoke;
            // An EXPLICIT --controls= reaches the headless path too, so a
            // capture can be taken under a rebound table; the default file
            // beside the exe is deliberately NOT read here, which is what
            // keeps every shipped frame byte-stable against a player's own
            // bindings. Same for --fov=: given, it rides the config.
            smoke.controlsFile = options.controlsFile;
            if (!smoke.screenshot.empty()) {
                // 3D BUILD: the capture is composited through the backend the
                // window uses, so the PNG is the picture the window shows.
                smoke.shutter = [&options](const render::Session& session,
                                           const render::Framebuffer& software) {
                    return shutter_through_backend(options, session, software);
                };
            }
            // ==== PHASE 15+ LANE F: the seeded saves' pictures, read off
            // the 3D frame the way the live game reads them. ====
            if (!smoke.front.empty()) {
                smoke.thumbShutter = [&options](const render::Session& session,
                                                render::SaveThumb& thumb) {
                    return thumb_through_backend(options, session, thumb);
                };
            }
            // ==== end PHASE 15+ LANE F ====
            // PHASE 15+ (LANE P): --perf-log's timed live hold.
            if (!options.perfLog.empty()) {
                smoke.perfHold = [&options](render::Session& session) {
                    return perf_hold(options, session);
                };
            }
            const render::SmokeRunResult result = render::runSmoke(smoke);
            // PHASE 9 ROUND 3: `--hands=KIND` says what it drew, the way every
            // other drive's segment says its state -- `hand=club` beside the
            // frame. The hands are a render override (SceneRig::handsKind);
            // the sim's own hand is the gear segment's, when there is one.
            const std::string handsSegment =
                options.handsKind >= 0
                    ? " | hands hand=" +
                          std::string(render3d::viewmodelKindName(
                              static_cast<render3d::ViewmodelKind>(options.handsKind)))
                    : std::string();
            std::printf("granadad: %s%s\n", result.summary.c_str(), handsSegment.c_str());
            if (!options.smoke.screenshot.empty()) {
                // The PNG and the RUN are two different verdicts, and S5 keeps
                // them apart. A scripted line that fell short still writes its
                // frame -- that frame is evidence OF the shortfall -- and the
                // process still exits non-zero. Printing "FAILED to write" for
                // a file that WAS written sends the next reader after the wrong
                // bug, and it sent me after one.
                std::printf("granadad: wrote %s\n",
                            options.smoke.screenshot.string().c_str());
            }
            if (!options.smoke.refocus.empty()) {
                // PLANNING SPRINT (item #1). THE NUMBER BESIDE THE PICTURE.
                // See SmokeRunResult::characterFocusAtCapture's own header --
                // a PNG proves a border is SOME shade of the accent colour; this
                // prints which shade, so a review does not have to eyeball a
                // fraction off a screenshot.
                std::printf(
                    "granadad: focus at capture -- character=%.3f map=%.3f letters=%.3f"
                    " journal=%.3f\n",
                    static_cast<double>(result.characterFocusAtCapture),
                    static_cast<double>(result.mapFocusAtCapture),
                    static_cast<double>(result.lettersFocusAtCapture),
                    static_cast<double>(result.journalFocusAtCapture));
            }
            if (result.scriptFellShort()) {
                std::printf(
                    "granadad: scripted run landed %d of %d beats -- this frame is NOT a"
                    " picture of what was asked for\n",
                    static_cast<int>(result.scriptedLanded),
                    static_cast<int>(result.scriptedWanted));
            }
            return result.ok ? 0 : 1;
        }
        // #80. A NEW GAME OPENS ON THE ORIGIN SCREEN, NOT ON THE WORLD.
        // Every scripted/headless path above returns before reaching this
        // line -- a capture or a test wants a frame of the Docks (or, now,
        // of the creation flow via --creation), never a frame of one menu
        // blocking another.
        // PHASE 14: A BROKEN INSTALL DOESN'T START. Without its raws the ward,
        // its people and the Gull build from nothing -- a game that plays
        // wrong and writes saves a good install can't load. Said plainly,
        // before a window opens.
        if (const std::string missing =
                granadad::content::firstMissingRaw(granadad::content::contentDir());
            !missing.empty()) {
            std::printf("granadad: the game's files are incomplete -- %s is missing.\n"
                        "granadad: reinstall, or point %s at a full content folder.\n",
                        (granadad::content::contentDir() / missing).string().c_str(),
                        granadad::content::kContentDirEnvVar);
            return 1;
        }
        std::unique_ptr<render3d::Backend> video = open_video();
        if (video == nullptr) {
            return 1;
        }
        // JUSTICE BUILD (HEARING PAGE LANE). THE RUN'S END LOOPS BACK TO THE
        // ORIGIN SCREEN. run_creation_window() and run_client() each init and
        // quit their own SDL pad subsystem and destroy their own Session on
        // return (the seam #84 proved); the one raylib window (3D BUILD) is
        // main()'s and outlives both, so A NEW MAN -- the rope's fresh-run
        // row -- is this loop and nothing else: the client answers
        // kRunClientNewMan, the creation window opens again over the same
        // window, and a new sheet starts a new run with a clean ledger. Every
        // other answer is the shell's.
        // PHASE 14: a plain interactive start opens on the TITLE; NEW GAME
        // from there (or A NEW MAN off the rope) goes to the character
        // screen, CONTINUE / LOAD (or the pause menu's LOAD) hands the next
        // window a session the save already built.
        ClientHandoff handoff;
        handoff.title = titleAllowed(options);
        bool needCharacter = !handoff.title;
        for (;;) {
            render::CreationResult chosen;
            if (needCharacter) {
                chosen = run_creation_window(options, *video);
                if (!chosen.confirmed) {
                    std::printf("granadad: no character was made -- closing.\n");
                    return 0;
                }
                std::printf("granadad: playing as %s (%s)\n", chosen.name.c_str(),
                            chosen.originId.c_str());
            }
            // #84 CLOSED THE SEAM #80 LEFT HERE. `chosen` used to stop being
            // read the moment this function returned -- see run_client()'s own
            // header for where the sheet is actually applied now, and why the
            // attribute bonus pool still is not.
            const int code = run_client(options, chosen, *video, handoff);
            handoff.title = false;
            if (code == kRunClientLoad) {
                needCharacter = false;
                continue;
            }
            if (code == kRunClientNewGame) {
                needCharacter = true;
                continue;
            }
            if (code != kRunClientNewMan) {
                return code;
            }
            needCharacter = true;
            std::printf("granadad: hanged -- a new man.\n");
        }
    } catch (const std::exception& error) {
        std::printf("granadad: %s\n", error.what());
        std::printf("granadad: content directory is %s (set %s to move it)\n",
                    granadad::content::contentDir().string().c_str(),
                    granadad::content::kContentDirEnvVar);
        return 1;
    }
}
