cmake_minimum_required(VERSION 3.24)

# Granadad: The Darkstreets — native C++ rewrite.
#
# Console toolchains lag, so this targets C++20 and nothing newer. See
# native/README.md for both build paths (docker for reproducible, CMake preset
# for fast local iteration).
#
# VERIFICATION GAP (M0): the docker path is verified end to end — configure,
# cross-compile, host ctest, and the resulting .exe run natively on Windows.
# The CMakePresets paths (local, local-debug, sim-only, mingw-cross) are NOT
# verified: the machine this was authored on has no cmake, ninja or C++
# compiler installed, so nothing outside the container was ever executed. The
# preset definitions are believed correct but untested.

project(granadad
    # S10 ships the playable demo. The version is the ONE place the build says
    # how far along it is: the capture stamp, the title card and --help all read
    # it out of build_info() now rather than each carrying their own literal.
    # S9 shipped "GRANADAD S6" burnt into the corner of every frame, three
    # sprints stale, and the review found it in a screenshot.
    VERSION 0.10.0
    DESCRIPTION "Granadad: The Darkstreets — deterministic simulation of the Docks district of Trojia"
    LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "" FORCE)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")

option(GRANADAD_BUILD_TESTS  "Build the doctest suite" ON)
option(GRANADAD_BUILD_CLIENT "Build the SDL3 observer client (OFF = sim only, no SDL fetch)" ON)
option(GRANADAD_BUILD_GODOT "Build the sim as a Godot extension" OFF)

# The Godot extension is a shared library, so on Linux everything it pulls in
# (the sim, content, miniz) has to be built position-independent. Set before
# any target or dependency so they all get it. MinGW doesn't care.
if(GRANADAD_BUILD_GODOT AND NOT WIN32)
    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
endif()

# Stamped by the docker build so a binary can name the commit it came from.
set(GRANADAD_REVISION "local" CACHE STRING "Git revision baked into the binary")

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(Determinism)
include(StaticRuntime)
include(Dependencies)

# enable_testing() has to happen in the top-level directory BEFORE any
# add_subdirectory() that registers tests, or the subdirectory's add_test()
# calls are silently dropped from the ctest run. That silence is exactly the
# failure this build is trying not to have.
if(GRANADAD_BUILD_TESTS)
    enable_testing()
endif()

# ---------------------------------------------------------------------------
# granadad-content — the TROJSAV / world-format reader, and the tests that read
# the owner's real baked worlds.
#
# Added BEFORE granadad-sim, because as of M1 sim links it. See the seam note on
# granadad-sim below.
#
# This is deliberately part of the default build rather than a standalone
# side-project. Left out, `ctest` reported "100% tests passed, 1 tests out of 1"
# — that one test being fixed.hpp — while the 57 cases and ~900k assertions
# that prove the format reader against the actual shipped files ran nowhere.
# A green badge that narrow is worse than no badge.
#
# Configure fails outright if the baked worlds are missing (see
# content/CMakeLists.txt), which is what keeps someone from quietly dropping
# them out of the docker context again.
#
# Closed in #75: the content suite now runs on BOTH toolchains. fixtures.hpp
# resolves the content directory from $GRANADAD_CONTENT_DIR at run time, so the
# cross-built granadad-content-tests.exe is installed into dist/ and executed
# natively on Windows against the repo's own content/. Pass/fail is the weak
# half of that; the strong half is `--fingerprint`, which writes a report of the
# decoded world state (section CRCs, per-lane CRC32C, per-form / per-material /
# per-flags / per-fluid histograms over every tile) that is compared byte for
# byte between the two platforms. See docker/build.Dockerfile and
# scripts/verify-windows.ps1.
# ---------------------------------------------------------------------------

# Set here as well as in content/CMakeLists.txt, with the same name and the same
# default, so whichever directory reaches the cache first wins and the other is
# a no-op — and content/ standalone still computes its own with no reference
# upward. The DEFINE that carries it to the compiler is granadad-content's, and
# only granadad-content's.
get_filename_component(GRANADAD_DEFAULT_CONTENT_DIR
    "${CMAKE_CURRENT_SOURCE_DIR}/../content" ABSOLUTE)
set(GRANADAD_CONTENT_DIR "${GRANADAD_DEFAULT_CONTENT_DIR}" CACHE PATH
    "Repo content/ directory holding the baked .trojsav worlds")

add_subdirectory(content)

# ---------------------------------------------------------------------------
# sim-core — the deterministic simulation. No SDL, no rendering, no floats.
# ---------------------------------------------------------------------------
add_library(granadad-sim STATIC
    src/sim/fixed.cpp
    src/sim/build_info.cpp
    src/sim/system_id.cpp
    src/sim/world_hash.cpp
    src/sim/engine.cpp
    src/sim/angle.cpp
    src/sim/tile_query.cpp
    src/sim/player.cpp
    src/sim/region_path.cpp
    src/sim/brawl.cpp
    src/sim/actor.cpp
    src/sim/spellbook.cpp
    # S3 -- the social layer. barks/notables read the owner's raws and write
    # nothing; social/barter/dialogue are the state and the rules over them.
    src/sim/barks.cpp
    src/sim/notables.cpp
    src/sim/social.cpp
    src/sim/barter.cpp
    src/sim/dialogue.cpp
    src/sim/dialogue_topics.cpp
    src/sim/journal_index.cpp
    # Attribute/skill allocation mechanics -- attributes.cpp gives
    # content/raws/skills/skills.json's governingAttribute/aptitudeTier
    # columns (parsed by social.cpp's SkillTrack::load) an actual value a
    # character can hold; chargen.cpp is the Daggerfall-inspired
    # Primary/Major/Minor skill sheet and attribute bonus-point pool that
    # writes starting levels into a real SkillTrack. Listed after social.cpp
    # because both depend on SkillTrack's own definition.
    src/sim/attributes.cpp
    src/sim/chargen.cpp
    # FATIGUE BUILD -- the one-bar-everything pool (ELDER-SCROLLS-REFERENCE
    # section 1.2 adapted to MGT/AGI/VIG/WIT and integer Q8) plus the four
    # attributes' runtime readers. After attributes.cpp: the pool is sized
    # off an AttributeBlock.
    src/sim/fatigue.cpp
    # S4 -- the guilds. faction reads the owner's registry and the S4 ladders
    # hung off it; questline reads any stages-shaped quest file; spellforge is
    # canon's own cost model plus the composition verb the modular effect
    # vocabulary was authored for.
    src/sim/faction.cpp
    src/sim/questline.cpp
    src/sim/spellforge.cpp
    # S5 -- the trade the roofs run on.
    src/sim/crime.cpp
    # S6 -- the goods, the law that takes them off you, and the radiant work
    # that is the reason to be carrying them in the first place.
    src/sim/contraband.cpp
    # KIT BUILD -- the item record and what is on the body: the registry off
    # content/raws/items/items.json (the spellbook's tolerant loader shape),
    # the Kit (the Stash's dense-count pattern, hashed, byte-encodable), the
    # ground list's codec and the load rule. Listed BEFORE tavern.cpp because
    # the taproom is what owns a Kit, the stands and the corpse kits.
    src/sim/items.cpp
    src/sim/watch.cpp
    # JUSTICE BUILD -- the court: the plea, the priest's weighing and the
    # judgment, rules only, beside watch.cpp (what the paper asks for) and
    # read by crime.cpp (what the record keeps).
    src/sim/justice.cpp
    src/sim/contract.cpp
    # S9 -- being unseen, and the lock. stealth.cpp is the first integer light
    # model on this side of the line; lockpick.cpp is a lock whose pins are a
    # pure function of the seed and never re-rolled. Both listed BEFORE
    # tavern.cpp because the taproom is what owns a stance and four strongboxes.
    src/sim/stealth.cpp
    src/sim/lockpick.cpp
    src/sim/tavern.cpp
    # S7 -- the compounds. The roll (who holds what), the courtyard farms, and
    # the leasehold that moves labour between them. The first system in this
    # build whose unit of time is a DAY rather than a second.
    src/sim/compound.cpp
    # S8 -- the nemesis. Putting the player on the floor is a promotion event:
    # a rung off the owner's own ladders, a trade house founded out of
    # content/raws/factions/chapters.json with real members and a permanent
    # toll on the ward's prices, and a vacant charge taken on the compound
    # roll. Listed AFTER compound.cpp because it reaches into the roll.
    src/sim/nemesis.cpp
    # S10 -- the reason to be in the district. casebook.cpp is the bloodletter
    # trail: authored leads at the map's own script_anchor markers, a look verb,
    # and two dead ends that are the point rather than a defect. legend.cpp is
    # the long game -- five tracks the ward remembers you by, each rung of which
    # buys something a player can feel.
    src/sim/casebook.cpp
    src/sim/legend.cpp
    # #82 -- THE BLOODLETTER TRAIL, AS REAL LETTERS. letters.cpp is a second,
    # standalone raws loader (content/raws/quests/bloodletter_letters.json)
    # cross-referenced to casebook.json's own lead ids by string, not merged
    # into casebook.hpp's schema and not touching casebook.json itself. See
    # letters.hpp's own header for why a second file and what is and is not
    # claimed.
    src/sim/letters.cpp
    # #78 -- THE WARD, WITH PEOPLE IN IT. path_finder.cpp is the bounded
    # deterministic A* a district-sized walk needs (region_path.cpp's exhaustive
    # frontier is right for a room and useless across the Docks);
    # ward_actors.cpp is the needs/jobs/schedule/occupancy machine;
    # ward_roster.cpp is who is actually here, at the map's own authored
    # anchors. Listed AFTER tavern.cpp and compound.cpp because the population
    # extends both and spawns nobody inside the Gilded Gull.
    src/sim/path_finder.cpp
    src/sim/ward_actors.cpp
    src/sim/ward_roster.cpp
    # PHASE 15+ (LANE P): next second's route searches, on a worker thread.
    src/sim/ward_forecast.cpp
    # #79 -- THE WARD CAN BE SPOKEN TO. Not a second dialogue system: it builds
    # the flat Speaker sim/dialogue.hpp already runs a conversation from, out of
    # the owner's own name pools and the twenty-nine of the Forty the roster was
    # already standing at their authored sites. Listed AFTER ward_roster.cpp
    # because it implements that file's last bake step.
    src/sim/ward_voice.cpp
    # #80 -- WHAT A PLAYER LOOKS LIKE, IN THE WARD'S OWN VOCABULARY. Eleven of
    # WardType's sixteen values, named as ids a content file or a screen can
    # hold -- see appearance.hpp's own header on the five deliberately left
    # off. companions.cpp reads content/raws/companions/*.json (the DEVIN and
    # GABRI origin templates), checks every startingSkills id against the
    # real SkillTrack, and can write them through SkillTrack::setLevel the
    # same way any other caller does. Listed after ward_voice.cpp because
    # companions.cpp depends on SkillTrack's own definition, same as
    # attributes.cpp/chargen.cpp above.
    src/sim/appearance.cpp
    src/sim/companions.cpp
    # #92 -- THE DAGGERFALL FLOW'S CONTENT. chargen_raws.cpp reads
    # content/raws/chargen/*.json (the nine callings, the ward's ten
    # questions, the twelve biography questions) against the SAME SkillTrack,
    # FactionRegistry and NotableRegistry every other system reads, refuses
    # loudly on anything they do not know, and owns the pure quiz tally and
    # the closed chargen effect vocabulary. Listed after companions.cpp
    # because it generalizes that file's chargenPreset idea and shares its
    # dependencies.
    src/sim/chargen_raws.cpp
    # PHASE 15+ LANE C -- homelands, omens, the three registers and the custom
    # calling (chargen_origin.cpp), and the run's origin record with the
    # omen's once-a-day gift (omen.cpp). See both headers.
    src/sim/chargen_origin.cpp
    src/sim/omen.cpp
    # #81 -- THE RADIANT QUEST GENERATOR CORE. Not a second ContractBoard:
    # contract.cpp's patrons and sources are the Forty, bound to a site field
    # read once out of notables.json at load. This draws its giver and target
    # from the WHOLE live ward roster ward_roster.cpp bakes and ward_voice.cpp
    # names, and resolves where each of them is standing off docks.hpp's own
    # place table AT GENERATION TIME rather than off an authored site. Listed
    # last because it depends on ward_actors.hpp's WardPopulation, the last
    # thing this library builds.
    src/sim/radiant_quest.cpp
    src/sim/shops.cpp
    # PHASE 14 -- SAVE AND LOAD. savefile.cpp is the .granasav container (magic,
    # format version, CRC32C-sealed tagged sections, all-or-nothing decode);
    # save_codecs.cpp is the byte codec every hashed piece of state that had
    # none now has; tavern_save.cpp is the Gull's, mirroring hash_into field
    # for field. Last, because they reach into everything above.
    src/sim/savefile.cpp
    src/sim/save_codecs.cpp
    src/sim/tavern_save.cpp
    # PHASE 15 (Lane R) -- the Ring of Illusion and core act-as Persona.
    src/sim/persona.cpp
    # PHASE 15 (Lane D) -- the nine-room Outfall Dungeon.
    src/sim/dungeon.cpp
    src/sim/difficulty.cpp
    # PHASE 15+ (Lane M) -- paid passage (the one fast travel) and the local
    # map's fog of war.
    src/sim/passage.cpp
    src/sim/map_fog.cpp
    # PHASE 15+ -- the street's purses: food, coin, ale and beds for the Godot
    # cells' people, an hour at a time.
    src/sim/street_economy.cpp
)
target_include_directories(granadad-sim PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

# THE SEAM, resolved deliberately in M1: sim depends on content, and content
# never depends on sim.
#
# Before this line no built binary could load a world and tick it. The world
# hasher has to walk a World's decoded lanes, and World, Coords and the lane
# registry all live in granadad::content -- which was written standalone on
# purpose so the format reader could be developed and tested without pulling in
# SDL or a simulation.
#
# Three ways out were available: sim links content, content's world types move
# up into a third module, or a new module sits between them. This is the first,
# and the direction matters more than the choice: content still links nothing of
# ours, so `cmake -S native/content` still configures, builds and tests on its
# own exactly as its header comment promises. The arrow only ever points one
# way, and the day it points both is the day neither module can be reasoned
# about alone.
#
# PUBLIC, not PRIVATE: granadad/sim/world_hash.hpp includes
# granadad/content/world.hpp in its interface, so anything linking sim needs
# content's headers too.
find_package(Threads REQUIRED)  # PHASE 15+ (LANE P)
target_link_libraries(granadad-sim
    PUBLIC granadad-content nlohmann_json::nlohmann_json miniz::miniz
    Threads::Threads)  # PHASE 15+ (LANE P): the ward's forecast thread
target_compile_definitions(granadad-sim PRIVATE
    GRANADAD_VERSION="${PROJECT_VERSION}"
    GRANADAD_REVISION="${GRANADAD_REVISION}")
granadad_apply_determinism(granadad-sim)

# sim-core must never see SDL. Keeping the link surface honest here is cheaper
# than discovering a rendering type leaked into simulation state later.

# ---------------------------------------------------------------------------
# granadad-gate — the twin-run determinism gate.
#
# A library plus a thin executable, rather than one main.cpp, so the comparators
# and the workload are reachable from the doctest suite. A gate whose own logic
# is untested is a gate you find out about on the day it should have gone red.
# ---------------------------------------------------------------------------
add_library(granadad-gate STATIC
    src/gate/workload.cpp
    src/gate/twin_run.cpp
    src/gate/world_hash_report.cpp
)
target_include_directories(granadad-gate PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
# GRANADAD_CONTENT_DIR_DEFAULT arrives through granadad-content, which owns the
# resolver as of S2. Same runtime-first / compile-time-default contract: the
# path baked in is the build container's and does not exist on the machine the
# .exe ships to, so $GRANADAD_CONTENT_DIR and then the executable's own tree
# outrank it. See granadad/content/content_dir.hpp for both incidents that made
# that necessary.
target_link_libraries(granadad-gate PUBLIC granadad-sim)
granadad_apply_determinism(granadad-gate)

add_executable(granadad-twin-gate src/gate/main.cpp)
target_link_libraries(granadad-twin-gate PRIVATE granadad-gate)
granadad_apply_determinism(granadad-twin-gate)
granadad_static_runtime(granadad-twin-gate)

# ---------------------------------------------------------------------------
# granadad-render — the software first-person renderer. Floats are legal here.
#
# Built ALWAYS, including in the sim-only configuration the docker host check
# uses, and deliberately linked against no SDL. That is the whole design:
# rendering a frame needs a world, an art pack and a camera, and none of those
# needs a window. Because this library stands alone, `granadad --screenshot`
# opens no window, and the test suite can render the Docks and assert on the
# pixels on every build -- which is how each of the nine sprints after this one
# gets to prove visually that it still works.
# ---------------------------------------------------------------------------
add_library(granadad-render STATIC
    src/render/framebuffer.cpp
    src/render/atlas.cpp
    src/render/lamps.cpp
    src/render/lighting.cpp
    # Camera and Projection, which the 3D scene builders and the signage speak.
    src/render/scene_types.cpp
    # Every Docks building's door and every named street, as a legible
    # floating nameplate when the player is close enough to read it. See the
    # file's own header for why it shares the 3D camera's projection and asks
    # the session for a line of sight instead of reading a depth buffer.
    src/render/signage_renderer.cpp
    src/render/controls.cpp
    src/render/hud.cpp
    src/render/duel_feel.cpp
    src/render/hud_feel.cpp
    src/render/radial_view.cpp
    src/render/dialogue_view.cpp
    src/render/trade_view.cpp
    src/render/container_view.cpp
    # PANES PASS -- the terminal-panel drawing vocabulary every later UI phase
    # composes its screens out of: the +~-~- rules and alternating |/! edges,
    # the breadcrumb header, the tab row, the numbered option list with
    # inverted-fill selection, the master/detail split, aligned key/value rows
    # and the bullet hierarchy. Width-aware from the first line; NOT modular.
    # See the header, and docs/design/UI-REFERENCE-TERMINAL.md for the grammar.
    src/render/panel.cpp
    # ...and the first real surface drawn with it: the controls page, converted
    # off the conversation widget's four-page 3x4 topic grid.
    src/render/keys_page.cpp
    # Morrowind round -- the tiled Menu (Character/Map/Letters top, Journal
    # full-width bottom, all four drawn at once). See the file's own header.
    src/render/menu_view.cpp
    # PHASE 15+ (LANE J) -- THE NOTES: five full-screen tabs on Tab (SHEET,
    # PACK, GRIMOIRE, MAP, CASEBOOK), retiring the tiles. The pure view and
    # the session's half of it. See journal_view.hpp's own header.
    src/render/journal_view.cpp
    src/render/session_notes.cpp
    # Core action #13 -- THE WARD MAP: the full-screen top-down district plan
    # the M key opens, with the authored sign names decluttered onto it. See
    # the file's own header on why it is navigation, not the Chart tile.
    src/render/map_view.cpp
    # PHASE 15+ (Lane M) -- the map screen: ward + local map + the passage
    # confirm through one call, cached so a still map costs one copy a frame.
    src/render/map_screen.cpp
    src/render/capture.cpp
    # THE DEMO PASS -- the curated, self-running route through the ward: a
    # table of beats and the playhead that walks it, driving the session
    # through the same public calls a keyboard makes. See the header on why it
    # is here and not another --smoke flag.
    src/render/case_watch.cpp
    src/render/demo.cpp
    # Session is ONE class defined across these files (see session_internal.hpp);
    # the scripted --flag capture drivers live under render/scripted/.
    src/render/session.cpp
    src/render/session_casebook.cpp
    src/render/session_cases.cpp
    src/render/session_combat.cpp
    src/render/session_duel.cpp
    src/render/session_trade.cpp
    src/render/session_outfall_stage.cpp
    src/render/session_r3_play.cpp
    src/render/session_court.cpp
    src/render/session_dialogue.cpp
    src/render/session_container.cpp
    src/render/session_hud.cpp
    src/render/session_interact.cpp
    src/render/session_journal.cpp
    src/render/session_save.cpp
    src/render/save_slots.cpp
    # PHASE 15+ (Lane F): the front door -- the save browser's facts, the
    # title, the options page.
    src/render/save_facts.cpp
    src/render/session_front.cpp
    src/render/options_page.cpp
    src/render/front_page.cpp
    src/render/session_map.cpp
    src/render/session_passage.cpp
    src/render/session_menus.cpp
    src/render/session_movement.cpp
    src/render/session_panels.cpp
    src/render/session_figures.cpp
    src/render/session_step.cpp
    src/render/scripted/burgle.cpp
    src/render/scripted/case.cpp
    src/render/scripted/common.cpp
    src/render/scripted/contract.cpp
    src/render/scripted/court.cpp
    src/render/scripted/eviction.cpp
    src/render/scripted/flame.cpp
    src/render/scripted/kit.cpp
    # PHASE 9 -- the --gear line: loadouts worn through the real verbs.
    src/render/scripted/gear.cpp
    src/render/scripted/nemesis.cpp
    src/render/scripted/radiant.cpp
    src/render/scripted/roofs_skyrun.cpp
    src/render/scripted/rung.cpp
    src/render/scripted/shop.cpp
    src/render/scripted/spell.cpp
    src/render/scripted/dialogue_page.cpp
    src/render/scripted/journal.cpp
    src/render/scripted/smoke.cpp
    src/render/scripted/playthrough.cpp
    src/render/scripted/street.cpp
    src/render/scripted/threshold_petition.cpp
    src/render/scripted/trail.cpp
    src/render/scripted/voice.cpp
    src/render/step_pump.cpp
    # PHASE 15+ (LANE P): the frame clock behind --perf-log. Off by default.
    src/render/perf_log.cpp
    src/render/stb_impl.cpp
    # Task #83 -- the steps-based ease every panel's open/close and the HUD's
    # own alert row now animate through, instead of popping. See the header.
    src/render/anim.cpp
    # 3D BUILD, V LANE -- the viewmodel machine: what the player's own hands
    # are doing, stepped by Session once per movement step off the combat
    # sim's getters. Lives here (not in render3d) so a --screenshot after a
    # scripted punch photographs the same frame of the swing everywhere;
    # render3d/viewmodel.hpp draws it. See the header.
    src/render/viewmodel_machine.cpp
    # #78 -- the people, as pixels the owner drew. content/art/sprites is
    # twenty-five 16x16 actor figures in the MERCOLAS-24 palette with a tag
    # vocabulary already authored against the Java actor types; this reads the
    # ART and none of the Java code that indexed it.
    src/render/actor_sheet.cpp
    # #80 -- the origin-select and customize flow: a new game's first two
    # screens, BG3/DOS2-shaped, drawn with no Session and no world underneath
    # them -- see the file's own header on why.
    src/render/creation.cpp
    src/render/creation_page.cpp
    src/render/creation_portrait.cpp
    # PHASE 15+ LANE C -- the guided steps (name, homeland, omen, calling,
    # review) and the one seam that hands the build spec to the sim.
    src/render/creation_guided.cpp
    src/render/character_build.cpp
    # THE CASEBOOK PASS -- the investigation's own book, converted off the tiled
    # Menu's bottom strip into the master/detail frame the spec names it for.
    # This is the surface the owner's playthrough stalled on: three leads opened
    # at the Weighhouse and nothing on the screen said so. See the header.
    src/render/casebook_page.cpp
    # THE PULL PACK -- the street says where next: the followed lead's line
    # and the named-place ticks on the compass ribbon, the skill-up toast,
    # the book-change watcher. Render state only, never hashed; the marker
    # doctrine (owner ruling D8) kept by construction. See the header.
    src/render/pull.cpp
    # THE RUNG PLATE (roadmap 21b) -- a Legend rung rising gets its moment:
    # the watch that diffs the five rungs once a step (the toast's own
    # shape), the plate's text off the authored sheet, and the plate itself
    # in the terminal register, centred high. Render state, never hashed.
    src/render/rung_plate.cpp
    # JUSTICE BUILD (HEARING PAGE LANE) -- the Flame's bench as a page: the
    # paper laid, the charge off the ledger, the three rows, the priest's
    # weighing in the reference's own four-line check block, the judgment
    # badge, the sentence in numbers. Draws into the Framebuffer like every
    # other page, so the 3D overlay composites it unchanged. See the header.
    src/render/hearing_page.cpp
    # VOICE LANE (lane/voice) -- the one voice channel: a subtitle emitter
    # over events the sim already emits (a witness's memory moving, a body
    # within reach, a Closing watchman, the goodbye), read-only and draw-free,
    # stepped by Session once per movement step and drawn on the HUD's voice
    # row. See the header on the cooldowns and the honest street bound.
    src/render/street_voice.cpp
)
target_include_directories(granadad-render PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
# GRANADAD_CONTENT_DIR_DEFAULT arrives through granadad-content.
# PRIVATE granadad-audio: the wiring pass (audio_engine.hpp's own plan) put
# the event hooks in session.cpp, so render calls the CORE audio engine --
# never granadad-audio-sdl, which stays the client's alone. PRIVATE because
# session.hpp only forward-declares AudioEngine; no audio header is in
# render's interface. The determinism argument is unchanged: granadad-sim
# and the gate targets still link no audio, and nothing under src/sim can
# include it.
target_link_libraries(granadad-render
    PUBLIC granadad-sim stb::stb
    PRIVATE granadad-audio)
granadad_apply_determinism(granadad-render)

# The lamp baker. Turns a fixture's authored light_source markers into the
# sidecar the game reads, so the 27 lamps of the Docks are derived from canon
# rather than transcribed. Run by hand; its output is committed.
add_executable(granadad-bake-lamps src/tools/bake_lamps.cpp)
target_link_libraries(granadad-bake-lamps PRIVATE granadad-render)
granadad_apply_determinism(granadad-bake-lamps)
granadad_static_runtime(granadad-bake-lamps)

# ---------------------------------------------------------------------------
# granadad-audio — beds, footsteps, UI and combat sound. CLIENT-SIDE ONLY.
#
# The core library links NO SDL and NO granadad-sim, and nothing under
# src/sim/ or the gate targets links it back — that structure IS the
# determinism argument: the twin-run gate and the world hash cannot be
# affected by code they cannot reach. The one file that touches SDL
# (backend_sdl.cpp) compiles into its own wrapper library below, client
# builds only, so the sim-only docker host check builds and tests the whole
# engine headless on the null backend. stb::stb is here for stb_vorbis: the
# vendored Kenney audio is OGG end to end and SDL3 has no Vorbis decoder.
# granadad-content provides contentDir() so the sound bank resolves the same
# way every other asset does.
#
# The client links granadad-audio-sdl (below) as of the wiring pass —
# createSdlAudioEngine() in main.cpp, event hooks in session.cpp; see
# audio_engine.hpp's wiring plan, now made.
# ---------------------------------------------------------------------------
add_library(granadad-audio STATIC
    src/audio/mixer.cpp
    src/audio/decode_vorbis.cpp
    src/audio/sound_bank.cpp
    src/audio/sound_map.cpp
    src/audio/music_director.cpp
    src/audio/audio_engine.cpp
    src/audio/backend_null.cpp
)
target_include_directories(granadad-audio PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
# GRANADAD_CONTENT_DIR_DEFAULT arrives through granadad-content.
# Threads: the MusicDirector decodes a two-minute loop off the game thread
# (std::async); the mixer's mutex already wanted pthread on older glibc.
find_package(Threads REQUIRED)
target_link_libraries(granadad-audio PUBLIC granadad-content stb::stb Threads::Threads)
# THE SOUND MAP (content/raws/audio/sound_map.json) is parsed in sound_map.cpp.
target_link_libraries(granadad-audio PRIVATE nlohmann_json::nlohmann_json)
granadad_apply_determinism(granadad-audio)

# The audio smoke probe — bake_lamps' pattern: a dev tool, run by hand.
# Offline-renders a scripted couple of seconds of the Docks (harbour bed, a
# walk across three surfaces into water, a punch, a click) to a WAV, inspects
# the samples programmatically, and exits non-zero on silence or clipping.
add_executable(granadad-audio-probe src/tools/audio_probe.cpp)
target_link_libraries(granadad-audio-probe PRIVATE granadad-audio)
granadad_apply_determinism(granadad-audio-probe)
granadad_static_runtime(granadad-audio-probe)

# The content packer — the build-time half of granadad-standalone.exe. Same
# standing as the probe: a dev tool, run by the docker build. It links
# granadad-audio so the audio subset it packs IS the compiled soundPaths()
# manifest — the 2 MB the game opens, never the 1.2 GB kenney dump — and it
# cannot drift from the code because it is generated from it. The pack
# writer/extractor pair lives in granadad-content (via granadad-audio's
# PUBLIC link) so the round trip is proved in that module's own suite.
add_executable(granadad-pack-content src/tools/pack_content.cpp)
target_link_libraries(granadad-pack-content PRIVATE granadad-audio)
granadad_apply_determinism(granadad-pack-content)
granadad_static_runtime(granadad-pack-content)

add_executable(granadad-lint-dialogue src/tools/lint_dialogue.cpp)
target_link_libraries(granadad-lint-dialogue PRIVATE granadad-sim)
granadad_apply_determinism(granadad-lint-dialogue)
granadad_static_runtime(granadad-lint-dialogue)

if(GRANADAD_BUILD_CLIENT)
    # The ONLY audio target that sees SDL. The client links THIS at wiring
    # time, never granadad-audio directly.
    add_library(granadad-audio-sdl STATIC src/audio/backend_sdl.cpp)
    target_link_libraries(granadad-audio-sdl
        PUBLIC granadad-audio PRIVATE ${GRANADAD_SDL_TARGET})
    granadad_apply_determinism(granadad-audio-sdl)
endif()

# ---------------------------------------------------------------------------
# granadad-render3d-core — the 3D scene, as pure C++. Floats are legal here.
#
# 3D BUILD. Everything the 3D renderer draws comes through ONE struct, the
# SceneDescription (include/granadad/render3d/scene.hpp): meshes as plain
# vertex arrays, textures as plain RGBA bytes, instances as (mesh, transform,
# tint), a camera and a clear colour. This library BUILDS that struct as a
# pure function of Session state -- the chunk mesher, the actor instancer,
# the viewmodel state machine, the starter scene -- and hashes it (FNV-1a
# over its canonical byte image), and it never sees raylib.h. That is the
# renderer's determinism claim: a GPU frame is never hashed, the description
# is, and two sessions driven by the same script must produce identical scene
# bytes. Built and tested in the sim-only host check like everything else.
#
# Links granadad-render (PUBLIC: render::Camera, the day curve, bandSurface)
# and through it the sim -- read-only. Nothing here writes to a sim struct.
# ---------------------------------------------------------------------------
add_library(granadad-render3d-core STATIC
    # The description, its hash, and the camera adapter.
    src/render3d/scene.cpp
    # A lit ground plane and a cube: the first thing the 3D path drew, the
    # reference the frame tests render, and the worked example of how a lane
    # fills a SceneDescription.
    src/render3d/starter_scene.cpp
    # The three lanes' contracts, each shipped as a stub with the ids, the
    # coordinate mapping and the version rules fixed so the lanes can build
    # against them in parallel: chunk meshes (W), actor instances (A), the
    # viewmodel machine (V).
    src/render3d/chunk_mesher.cpp
    src/render3d/world_surfaces.cpp
    # ONE TEST, TWO READERS: which wall cells flank a door opening. The
    # placer stands the slim jamb beam on them, the mesher leaves their
    # ground-storey box out under the head. Pure over the tile bytes.
    src/render3d/door_jambs.cpp
    # The world lane: the Docks as a scene -- chunk geometries built once,
    # recoloured on the minute, instanced near the eye, the sky dome, the
    # camera from the body.
    src/render3d/world_scene.cpp
    src/render3d/room_portals.cpp  # PHASE 15+ (LANE P): the room the eye stands in
    # The Session -> SceneDescription assembly the client and the workbench share.
    src/render3d/scene_rig.cpp
    src/render3d/outfall_stage.cpp
    # PHASE 5: lighting and atmosphere as pure functions (the lamp falloff the
    # sim and the shader share, the sun, the moon, the sky, the fog).
    src/render3d/light_model.cpp
    # The S lane: the Synty building kit placed from the tile map -- the
    # catalogue (content/raws/world3d/docks-pieces.json) and the rules that
    # turn wall faces, door gaps, floors, water, lamps and a tile hash into
    # StaticInstances beside the chunks. Pure over the tile bytes; the
    # adapter draws the glTF files, or nothing where they are absent.
    src/render3d/static_pieces.cpp
    # KIT BUILD: the things on the tiles -- the room's hashed ground list
    # and its two fixtures as Item pieces off the catalogue's `items` table,
    # per frame, never written back.
    src/render3d/ground_items.cpp
    src/render3d/actor_instances.cpp
    src/render3d/actor_dress.cpp
    src/render3d/viewmodel.cpp
    src/render3d/gear_meshes.cpp
    # PHASE 6: the procedural people and the solids they and the hands are
    # built from (OBLIVION-PLAN 6.9, section 7 item 4).
    src/render3d/shapes.cpp
    src/render3d/figure.cpp
    # PHASE 9 -- what the worn rows look like on a body (gearLookOf).
    src/render3d/gear_look.cpp
)
target_include_directories(granadad-render3d-core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(granadad-render3d-core PUBLIC granadad-render)

# The material generator: writes the district's procedural surfaces as PNGs
# (content/art/oblivion/materials). Run by hand; its output is committed and a
# test pins that it still is what this program writes.
add_executable(granadad-gen-world-materials src/tools/gen_world_materials.cpp)
target_link_libraries(granadad-gen-world-materials PRIVATE granadad-render3d-core granadad-content)
granadad_apply_determinism(granadad-render3d-core)

# ---------------------------------------------------------------------------
# granadad-render3d-rl — the raylib adapter. EXACTLY ONE translation unit in
# the whole project includes raylib.h, and it is this library's one source.
#
# raylib is PRIVATE: its headers, its global-namespace names (Rectangle,
# Camera, CloseWindow...) and its PUBLIC platform defines stop here. The
# client and the tests see include/granadad/render3d/backend.hpp and nothing
# of raylib's. Built in BOTH configures -- on the Memory platform with the
# software rasterizer for the host check, on Desktop/GL 3.3 for the .exe --
# so the frame tests can draw a real 3D frame headless on every build. The
# HUD keeps drawing into its render::Framebuffer; this composites it over the
# 3D frame as a point-filtered, integer-scaled overlay texture, which is what
# keeps the eighteen pixel-exact HUD/page test files byte-identical.
# ---------------------------------------------------------------------------
add_library(granadad-render3d-rl STATIC
    src/render3d/rl/context.cpp
    src/render3d/rl/resources.cpp
    src/render3d/rl/shaders.cpp
    src/render3d/rl/models.cpp
    src/render3d/rl/pieces.cpp
    src/render3d/rl/passes.cpp
    src/render3d/rl/dress_pass.cpp
    # PHASE 15+ (LANE P): the 60 fps work -- a glb body's CPU skin with the
    # per-bone work hoisted, DrawMesh without its per-draw teardown, the placed
    # pieces worked out once a frame, and the shadow map's pieces merged per cell.
    src/render3d/rl/rig_skin.cpp
    src/render3d/rl/skin_gpu.cpp
    src/render3d/rl/room_cull.cpp
    src/render3d/rl/instanced_pieces.cpp
    src/render3d/rl/lean_draw.cpp
    src/render3d/rl/static_prep.cpp
    src/render3d/rl/shadow_batch.cpp
    src/render3d/rl/viewmodel_pass.cpp
    src/render3d/rl/capture.cpp
    src/render3d/rl/offscreen.cpp
    # PHASE 5: the shadow map the sun or the moon draws first.
    src/render3d/rl/lighting.cpp
    src/render3d/rl/input.cpp
    # PHASE 15+ (Lane F): the VIDEO tab's window mode.
    src/render3d/rl/window_mode.cpp)
target_link_libraries(granadad-render3d-rl
    PUBLIC granadad-render3d-core
    PRIVATE raylib)
granadad_apply_determinism(granadad-render3d-rl)

# ---------------------------------------------------------------------------
# client — the window. 3D BUILD: raylib owns the window, the GL context, the
# 3D pass and the composite (granadad-render3d-rl); SDL stays for the audio
# device and the gamepad, and is never initialised with VIDEO any more.
# ---------------------------------------------------------------------------
if(GRANADAD_BUILD_CLIENT)
    # PHASE 15+ (LANE P): gpu_preference.cpp asks a two-GPU laptop for its
    # fast card (the NVIDIA/AMD export symbols); without it the game ran on
    # the integrated chip at ~10 fps.
    add_executable(granadad src/client/main.cpp src/client/gpu_preference.cpp)
    # granadad-audio-sdl per audio_engine.hpp's wiring plan: the client is the
    # ONE target that reaches a real sound device. granadad-render3d-rl for
    # video; ${GRANADAD_SDL_TARGET} for the gamepad and the event queue the
    # input routing still reads (see VideoBridge in main.cpp).
    target_link_libraries(granadad
        PRIVATE granadad-render granadad-render3d-rl granadad-audio-sdl ${GRANADAD_SDL_TARGET})
    granadad_apply_determinism(granadad)
    # Console subsystem stays on — the sim prints, and we want stdout to work
    # when the game is launched from a terminal on Windows.
    granadad_static_runtime(granadad)
endif()

# ---------------------------------------------------------------------------
# the workbench (2026-10-09) -- a Unity-shaped editor over the live ward: six
# panes over one render::Session, driven through the game's own public verbs,
# in a window or headless (--script, --serve) for agent workflows. The library
# has no window in it, so the suite links it on every build; the executable
# opens its window through the same raylib backend as the game, and on the
# Memory build answers only --script and --serve. See workbench.hpp.
# ---------------------------------------------------------------------------
add_library(granadad-workbench STATIC src/workbench/workbench.cpp)
target_link_libraries(granadad-workbench PUBLIC granadad-render)
granadad_apply_determinism(granadad-workbench)
# PHASE 15+ (LANE P): it opens a window too, so it asks for the fast GPU too.
add_executable(granadad-workbench-app src/workbench/main.cpp src/client/gpu_preference.cpp)
set_target_properties(granadad-workbench-app PROPERTIES OUTPUT_NAME granadad-workbench)
target_link_libraries(granadad-workbench-app PRIVATE granadad-workbench granadad-render3d-rl)
granadad_apply_determinism(granadad-workbench-app)
granadad_static_runtime(granadad-workbench-app)

# ---------------------------------------------------------------------------
# tests
# ---------------------------------------------------------------------------
if(GRANADAD_BUILD_TESTS)
    # THE SUITE'S SOURCES, IN ONE LIST, AND THE LIST IS LOAD-BEARING.
    #
    # ctest registers ONE ENTRY PER FILE in this list — see the registration
    # block below for why, and cmake/CheckTestPartition.cmake for the check that
    # stops a file dropping out of it. Adding a .cpp to the suite means adding it
    # HERE and nowhere else: the executable and the ctest entries are both
    # generated from this variable, so the two cannot drift.
    set(GRANADAD_TEST_SOURCES
        tests/test_fixed.cpp
        tests/test_front_door.cpp  # PHASE 15+ (Lane F)
        tests/test_wrap.cpp
        tests/test_rng.cpp
        tests/test_world_hash.cpp
        tests/test_engine.cpp
        tests/test_twin_gate.cpp
        tests/test_angle.cpp
        tests/test_tile_query.cpp
        tests/test_player.cpp
        tests/test_fatigue.cpp
        tests/test_tavern.cpp
        # ACTION-COMBAT BUILD -- the swing state machine as a table, the
        # sightline raycast on-line table, the charge tiers, lethal death and
        # the corpse conventions, the murder hook, intent-by-verb, and the
        # Watch's deference to a presented Wielder.
        tests/test_combat_action.cpp
        # STANCE & ROOM BUILD -- fighting mode as a table (every raise and
        # lower rule), the one-press tap-from-hands-down, the 600-step lull at
        # its exact edge, the LOWER HANDS slot of the interact walk proved
        # against its own prompt, the FISTS UP row, and the twin-run of a
        # scripted raise/lower/re-raise on the tavern hash.
        tests/test_stance.cpp
        # WATCH & RHYTHM BUILD -- WatchCause::Violence as a table (seen
        # lethal fight -> Closing + halt + arrest; unseen -> nothing; a brawl
        # -> nothing; a presented Wielder -> never), the blow on the closing
        # watchman (Kill intent, murder), the wind-up / stagger / recoil /
        # block-stagger timings, the guard and hard bands same-roll off the
        # NPC's pending roll, stand-back, bouncers refusing steel, the rout,
        # and a scripted fight twin-run.
        tests/test_watch_rhythm.cpp
        # JUSTICE BUILD (TAG & COURT) -- the criminal tag as a table (WANTED /
        # WANTED FOR BLOOD / CONDEMNED / MAIMED, each cleared by its own road
        # and the blood only by the bench), the charge sheet written draw-free
        # off a seeded ledger, weighArraignment held to weighPetition's shape
        # (the base, the caps, the band off the arrest's ONE draw, the lines),
        # I DID IT identical under every draw, I DID NOT moving by exactly the
        # band and doubled below it, a witnessed murder never SPARED, the rope
        # tier only where ruled, the hand sparable at the fine's line, mercy
        # once, the v5 codec round trip, an arrest with paper opening a
        # hearing with NO clock jump while the door's search stays the shipped
        # fast path, the plea as a stepped input, a scripted arrest-and-plea
        # twin-run, and the two player-end paths asserted apart both ways.
        tests/test_court.cpp
        # JUSTICE BUILD (HEARING PAGE LANE): the hearing page pixel-exact and
        # word-exact, the register grammar on keyboard and pad, the rope's
        # plate and the end rows, A NEW MAN reaching the creation screen.
        tests/test_hearing_page.cpp
        tests/test_lamps.cpp
        tests/test_atlas.cpp
        tests/test_render.cpp
        tests/test_tavern_render.cpp
        tests/test_social.cpp
        # Attribute/skill allocation mechanics: the Daggerfall-inspired
        # Primary/Major/Minor skill sheet and the attribute bonus-point pool,
        # proved against the real content/raws/skills/skills.json SkillTrack
        # rather than a rival list.
        tests/test_chargen.cpp
        tests/test_chargen_raws.cpp
        tests/test_dialogue.cpp
        tests/test_faction.cpp
        tests/test_spellforge.cpp
        tests/test_questline.cpp
        tests/test_step_pump.cpp
        tests/test_controls.cpp
        # PANES PASS -- the frame primitives and the composition rules: the
        # cell grid against the font's own, the span splits, the |/! alternation
        # through interior dividers, the option list re-columning by width, the
        # common value column, panes holding their height, and the controls page
        # composed at every window size the game runs at.
        tests/test_panel.cpp
        # UI-EA-SPEC -- the word diet, pinned: the census's own token rule
        # (whitespace-delimited, alphanumeric-bearing, keycap sentinels count
        # zero) run over each dieted page's at-rest model, each surface held
        # under its ceiling so a stray sentence cannot creep back in unseen.
        tests/test_word_diet.cpp
        # Task #83 -- the steps-based ease every panel's open/close and the
        # HUD's own alert row animate through.
        tests/test_anim.cpp
        # S5 -- the roofs, and the trade that runs on them.
        tests/test_roofrun.cpp
        tests/test_crime.cpp
        # S6 -- the goods, the radiant work over them, and the law that takes
        # both away.
        tests/test_contract.cpp
        # S7 -- the compounds: the roll, the courtyard farms, the leasehold,
        # and the soak that proves the ward feeds itself.
        tests/test_compound.cpp
        # S8 -- the nemesis: the man who put the player down, the rung he
        # climbed for it, the house he founded, the charge he took on the roll,
        # and the rematch that takes none of it back.
        tests/test_nemesis.cpp
        # S9 -- being unseen and getting in: the integer light field, the notice
        # rule every clause of which can go red on its own, and a lock whose
        # pins are a pure function of the seed.
        tests/test_stealth.cpp
        tests/test_lockpick.cpp
        # S10 -- the bloodletter trail and the long game. The leads, the two
        # dead ends, the coordinates checked against the baked world rather
        # than against a comment, and the five tracks the ward remembers you by.
        tests/test_casebook.cpp
        # THE DEMO PASS -- the scripted route: its shape, the ground under
        # every coordinate in it, that it finishes by its own hand, and that
        # two runs of it end in the same place at the same second.
        tests/test_demo.cpp
        # #82 -- the bloodletter trail's own leads, read as the letters
        # somebody actually wrote: that the file loads, that every `lead`
        # it names is a real casebook.json lead, and that the Wielder's own
        # closing dispatch never claims a discovery only the unbuilt
        # undercellar delve would have made.
        tests/test_letters.cpp
        # COURIER CASE -- THE QUIET TENANT, the owner's second authored case.
        # The raws' own invariants (zero starts, one close, reachable-from-the-
        # courier's-first-lead rather than from a start flag, sites standable in
        # the baked Docks, the handed sheet cross-referenced to its lead), and
        # the errand driven end to end through the same verbs a keypress makes,
        # twice, ending in byte-identical books -- the twin-run discipline the
        # sim's blood oath keeps, applied to a session-scripted case.
        tests/test_mission_sheet.cpp
        tests/test_case_line.cpp
        # EVICTION -- the owner's third authored case. The raws' own invariants
        # (zero starts, TWO closes for participate/disrupt, the four
        # investigation leads reachable from the hire and the two closes from
        # their scripted beats, sites standable in the baked Docks, the gate on
        # C2's own ground, the lease agreement rendered in the roll's
        # vocabulary and never as a dwelling-lease), and both paths driven end
        # to end through the same verbs a keypress makes, twice, to
        # byte-identical books -- with the open-hand hire gate proved to refuse
        # below its bar and pass at it.
        tests/test_eviction.cpp
        tests/test_eviction_line.cpp
        # CASE WATCH -- the errand made watchable: the recorded drive is the
        # harness's own route (twice, to the op), the replay reproduces the
        # drive's end state exactly with zero extra simulation steps, and the
        # planned runtime sits in the demo's neighbourhood.
        tests/test_case_watch.cpp
        # FAST TRAVEL -- the ward map's second commit verb. The cost math
        # (route length at the shipped walking pace, in integers), each
        # refusal predicate (carrying the courier's man, the Watch closing,
        # the wait page's own safe-spot list), a travel taken advancing the
        # clock by exactly its restated minutes, and two identical travels
        # ending byte-identical -- the twin-run discipline the sim's blood
        # oath keeps, applied to a session-scripted feature.
        tests/test_travel.cpp
        tests/test_firstrun.cpp
        # The pause menu ESC opens when nothing else has already claimed the
        # keyboard -- RESUME, SETTINGS and a QUIT that asks twice, replacing
        # the unconfirmed `running = false` that key carried since #77.
        tests/test_pause.cpp
        # SPELLS BUILD -- the Grimoire page and the quick bar it loads: the
        # bind/select/equip round-trip that closes VERIFICATION GAP #77 and
        # gives S13's equipSpellAt its callers.
        tests/test_grimoire.cpp
        # The character sheet: the five Legend tracks, the four skills this
        # build actually levels, and what the ward and the purse currently
        # say -- reached from the same read-only reference-list surface the
        # casebook and the keys page already prove, and drawn from counters
        # that were being computed and thrown away every frame before it.
        tests/test_character.cpp
        # KIT BUILD -- the item record: the raws load and every hand item's
        # span is its class's, the Kit's codec by id and its hash coverage,
        # the load budget and the slowdown, THE EVICTOR through the Kit, a
        # quick slot that is a spell OR an item, TAKE / DROP / WEAR through
        # the room, THEIRS as a witnessed lift, the corpse search list, and
        # defence v1's flat DR floored at one.
        tests/test_kit.cpp
        # KIT BUILD, the screen half -- the crosshair naming a thing on the
        # ground with THEIRS before the press, a named lead outranking it,
        # the corpse's SEARCH list on the Grimoire widget, the load slowing
        # the legs at the one movement seam, the hands row naming the item.
        tests/test_kit_page.cpp
        # PHASE 9 -- the off-hand and hands slots, grips, the loadout's own
        # codec, the Kit's v3 image, the comparison record.
        tests/test_gear.cpp
        # PHASE 10 -- shops_extra.json, hashed ShopLedger + day restock + SH v1
        # codec, barter/heat pricing, extended item haggle, two-column trade UI.
        tests/test_shops.cpp
        # PHASE 11 -- Simple Spells: spells_core.json, canon BOLT cost & R1
        # vitality floor, LIGHT (Gull + street sight), binary MORALE (Calm /
        # Frenzy + B1 fight classification), SP v1 / WM v1 codecs, conditional
        # baseline folds, and twin-Session determinism across sim + 3D scenes.
        tests/test_spells_phase11.cpp
        # PHASE 12a -- Morrowind-style keyword dialogue: TopicCatalog, inline
        # {id|surface} markers, 5-tier precedence, LearnedTopics + TD v1 codec,
        # conditional LT12 hash fold, and content linter.
        tests/test_dialogue_topics.cpp
        # PHASE 12b (OBLIVION-PLAN section 8.6 Layout): conversation page,
        # widow-free keyword-safe wrap across every authored reply, inline
        # keyword cursor, NEW mark lifecycle, and history scrolling.
        tests/test_dialogue_page.cpp
        # PHASE 13 (OBLIVION-PLAN section 8.6): the journal log (answers kept
        # word for word, refusals too, EL v1 codec, conditional EL13 fold)
        # and the topic index built from a scripted conversation.
        tests/test_journal_index.cpp
        # PHASE 13: the journal index page over the casebook -- the link back
        # (in reach: their page through interact(); out of reach: the ward
        # map on where they were met), keyboard and pad routing, every row
        # keyed on both.
        tests/test_journal_page.cpp
        # PHASE 14 -- SAVE AND LOAD. The container: round trip, golden bytes for
        # a one-section file, and every refusal (flipped CRC, cut short, newer
        # format, a tag twice) -- plus every new codec's round trip, version
        # bump and atomicity.
        tests/test_savefile.cpp
        # PHASE 14 -- THE PROOF. Run the Gull T ticks, save, load onto a fresh
        # room: same hash, and the same hash for every tick after. At more
        # than one T, one of them mid-brawl.
        tests/test_save_tavern.cpp
        # #82 -- THE DISTRICT MAP. Daggerfall's own travel map, scaled to one
        # district: known ground, open leads (each with a bearing and a range
        # from where the player is standing) and who among the named will
        # actually talk -- all three read off the same Casebook state the
        # casebook itself reads, growing by the identical act (hearing a
        # lead), on the same read-only reference-list surface the keys page
        # and the character sheet already prove.
        tests/test_map.cpp
        # Core action #13 -- THE WARD MAP. The plan's cell classification
        # against the real baked Docks, the palette derived from the atlas's
        # own tones, and the label declutter proved deterministic, overlap-
        # free, and -- the acceptance sentence -- able to place the Mission
        # of the Flame from the authored spawn.
        tests/test_map_view.cpp
        # THE CASEBOOK PASS -- the book as the master/detail frame, the moment
        # leads open, and the route from a lead to where it is. The defect
        # these cases exist for is the one the owner's own playthrough found:
        # three leads opened at the Weighhouse and nothing on the frame said
        # so. See the file header.
        tests/test_casebook_page.cpp
        # DISTRICT PHASE D -- THE THRESHOLD MOMENT. Crossing into a named place
        # announces it, once, on a plate over the compass ribbon: the edge that
        # fires it (and the four ways it must NOT fire -- a spawn, a seam
        # between two rects of one road, a band change on the same street, a
        # body standing still), the stand-down every other overlay obeys, and
        # the geometry asserted in pixels, because this HUD's two shipped
        # collisions were both found in a PNG by a person.
        tests/test_place_plate.cpp
        # UI-EA (LANE HUD) -- THE LAW OF EARNED TEXT. The at-rest street HUD's
        # word budget pinned by counting tokens (the census's own law), each
        # reference row's wake edge and 2.5s sleep, the rest state a fresh
        # session actually settles into, and the Q-hold tutor toast's
        # two-showings-then-retired life. The diet cannot regress silently.
        tests/test_hud_diet.cpp
        tests/test_hud_lane_h.cpp
        # THE PULL PACK -- the followed lead is provably outside every hash
        # (tavern and world byte-identical with and without one), the ribbon
        # line reads the page's own bearing, the toast fires on a real level
        # and queues behind itself, the watcher announces the two silent
        # hears and a stage, the shelf fronts a book, the strip is pinned at
        # 320x180 and 1920x1080, and the doctrine holds (never a person,
        # never a clue, nothing on the plan).
        tests/test_pull.cpp
        # THE RUNG PLATE -- the watch seeds silently and reports a rise per
        # track (never a fall), every legend.* key resolves for every track
        # and rung and draws whole at 320x180, the plate holds and sleeps,
        # queues behind itself, outranks the toast, is dismissed by a page
        # and by a bouncer's warning and waits behind them, moves neither
        # the room's nor the ward's digest, stays out of the reticle's fence
        # at three sizes, and --rung= lands its two beats on all five tracks.
        tests/test_rung_plate.cpp
        # And every scripted line the demo advertises, accepted -- see the file
        # header for the sprint --skyrun spent landing 2 of 9 beats with nothing
        # in the suite to notice.
        tests/test_scripted_lines.cpp
        # And every word the player can read: that the 4x6 font can draw all of
        # it, and that none of it is a diagnostic identifier that reached the
        # screen because a sentence was wanted and an enum name was to hand.
        tests/test_copy.cpp
        # #78 -- THE WARD, AND WHETHER IT IS ACTUALLY ALIVE. The roll, the
        # per-type counts, the Java build's own behavioural bars (serf
        # starvation under 5%, no guard pile-ups, exact per-kind conservation),
        # the off-shift branch, and a small set of expectations each naming a
        # place, an hour and a reason.
        tests/test_ward_actors.cpp
        tests/test_workbench.cpp
        # #79 -- AND WHETHER THE WARD CAN BE SPOKEN TO. Who the roster is
        # standing at the owner's authored sites, that the name over a
        # conversation came out of the owner's pools, that three trades do not
        # say the same sentence, that a starving body says so, and that a cat is
        # not offered the vanished clerk.
        tests/test_ward_voice.cpp
        # #80 -- AND WHETHER ANYBODY LIVES ON THE ROOFS. The climb verb, the
        # roof-slum tenants canon puts on a deck, the Skyrunners in their own
        # territory, and above all the round trip: a bed you can climb TO and
        # not FROM is a tenant standing there until it starves, and nothing
        # about a frame or a census would say so.
        tests/test_ward_roofs.cpp
        # #80 -- AND WHETHER ANYTHING EATS THE RATS. The prey range that makes
        # the hunt cheap, the scrap clamp without which no predator was ever
        # hungry enough to hunt at all, the chase budget the Java build spent a
        # sprint arriving at, and a soak that watches the mouse count actually
        # fall and come back.
        tests/test_ward_hunt.cpp
        # PHASE 14 (OBLIVION-PLAN section 8.7) -- THE WARD, SAVED. The people
        # and the compound roll round-trip byte for byte, a newer version or
        # another world is refused without touching anything, and the proof:
        # save, load, run on == run on straight, at 01:00 and at eight.
        tests/test_population_save.cpp
        # PHASE 15+ (LANE P): the ward's forecast thread changes no result.
        tests/test_ward_forecast.cpp
        tests/test_ward_save.cpp
        # STREET PANIC BUILD (feel/build, 9a) -- AND WHETHER THE STREET RUNS
        # FROM A KNIFE. The alarm against the three-clause witness rule,
        # computed independently (same band, in range, line of sight); the
        # walled, the other-band, the far and the Watch all untouched; the
        # panic lasting as long as its severity says and no longer; the
        # frightened alone paying the panic rate; and the population's
        # twin-run byte-identical after an alarm -- the one declared
        # population baseline move of the Oblivion-feel program.
        tests/test_street_panic.cpp
        # VOICE LANE (lane/voice) -- AND WHETHER THE STREET SPEAKS. Every
        # authored row against the register and the diction rule, the chain
        # falling the right way, the pick pure and the emitter moving neither
        # hash, LEAVE carrying a goodbye and the walk-off throwing one after
        # you, the hold for the talk, the worded reaction never a number, the
        # pass cooldown, and the six --voice endings landing every beat.
        tests/test_street_voice.cpp
        # STREET SENSES leg (b) -- A BODY TO HIT. The street's ray is the
        # Gull's ray (the same integer projection, computed independently);
        # a struck docker goes down and gets up; a struck sailor swings back
        # and a struck serf routs; a street blow scatters the crowd; a street
        # kill is murder with the witnesses counted, through the client's
        # own attack path; the population twin-runs byte-identical under it.
        tests/test_street_bodies.cpp
        # STREET SENSES leg (c) -- THE WATCH ON THE BEATS GETS EYES. A
        # watchman who sees a blow closes on it and arrests at reach through
        # the Gull's own seam; steel alone is a demand with a grace, and only
        # an ignored one becomes an offence, never an arrest by itself; a
        # presented Wielder is never given cause and standing one down stands
        # every closing watchman down; the population twin-runs
        # byte-identical under all three.
        tests/test_street_watch.cpp
        # #80 -- THE ORIGIN-SELECT AND CUSTOMIZE FLOW. Three cards, a name
        # field, and a real sim::Chargen sheet hosted rather than reinvented
        # -- see creation.hpp's own header on why this reuses
        # render::drawDialogue instead of a new widget.
        tests/test_creation.cpp
        # PHASE 15+ LANE C -- the guided creation steps, the homelands and
        # omens raws, the three gifts in the sim, the BORN save section.
        tests/test_creation_guided.cpp
        tests/test_omen.cpp
        # #80 -- THE FIXED SHEETS. content/raws/companions/devin.json and
        # gabri.json proved against the real SkillTrack and, independently,
        # against a from-the-doc reimplementation of PROGRESSION-SPEC.md
        # section 5's attribute formula -- see companions.hpp's own header.
        tests/test_companions.cpp
        # #81 -- THE RADIANT QUEST GENERATOR CORE. That a malformed or
        # nonexistent-body template is refused at load exactly like a
        # contract's patron/source; that the same day of the same world
        # offers the same board and a different day does not; and that every
        # generated brief substitutes a real WardIdentity name and a place
        # read off the actor's own live tile, with no token left unfilled.
        tests/test_radiant_quest.cpp
        # #81 -- THE ANTI-REPETITION CHECK. Hundreds of days of boards,
        # bucketed by template and by the giver's own faction, proving the
        # generator does not collapse into the same sentence with one noun
        # swapped: mostly-distinct briefs, no single brief dominating, and
        # more than one body ever drawn into the giver or target slot.
        tests/test_radiant_variety.cpp
        # #85 -- THE CONSOLIDATED CONTROL SCHEME. Interact resolved by stance
        # and by what is faced (talk/pickpocket, examine/take, rest, pick-a-
        # lock), proved as the actual feature rather than only "the action
        # fires" -- see the file's own header.
        tests/test_interact_context.cpp
        # #85 -- Vertical's own orchestration (climb, then a drop, then an
        # ordinary jump) and the Menu router's page cycle, kept apart from
        # Pause.
        tests/test_vertical_menu.cpp
        # The tiled Menu's own drawing, converted to the terminal register:
        # the one-frame/four-pane layout, the pane-derived page size (the
        # ship note's "ten rows into a forty-row pane" defect, pinned dead),
        # the nine-key window's printed digits staying truthful to Session's
        # direct-select, letter paging clamped to the pane, and the empty
        # states surviving the reframe. Pure layout + framebuffer cases; the
        # Menu's Session behaviour stays in test_vertical_menu.cpp above.
        tests/test_menu_view.cpp
        # PHASE 15+ (LANE J) -- the notes: the strip, the layout, the mouse's
        # inverse of the draw, the sort and the filters, the pause, and the
        # Esc grammar, driven through the session's real calls.
        tests/test_notes.cpp
        # The Docks signage pass: the generated 83-sign table matches the
        # survey's own count, docks::kPlaces wins the priority order over a
        # sign's own tmx name where both exist, and a label actually draws
        # in view and stops drawing behind you or past the legibility
        # radius.
        tests/test_signage.cpp
        # The audio engine, headless on the null backend: mixer math (pan
        # law, bus gains, soft clip, voice reaping), the procedural harbour
        # layers, bed crossfades proved monotone, the footstep cadence gate
        # and the 22-row material->surface table pinned against
        # render::materialIds(), the manifest checked file-by-file against
        # the vendored Kenney tree wherever it exists, and graceful silence
        # where it does not.
        tests/test_audio_engine.cpp
        # THE SOUND MAP (Phase 15+): content/raws/audio/sound_map.json parses,
        # names every SoundId, every committed Little Robot file it names is
        # on disk (and every committed file is named), the tier fallback,
        # the per-event tuning, "with", the outfall's wet step and cave bed,
        # and the hot swap proved headless.
        tests/test_sound_map.cpp
        # 3D BUILD -- THE SCENE DESCRIPTION AS THE THING THAT GETS HASHED.
        # Identical state hashes identically, any byte moved is a different
        # hash, the frame convention every lane builds against (north -Z,
        # east +X, up +Y), the mesh id spaces that keep the lanes apart, and
        # the viewmodel machine's integer clock. No raylib, no window, no
        # licensed asset: the starter scene is procedural.
        tests/test_scene3d.cpp
        # 3D BUILD -- THE 3D FRAME, ASSERTED ON ITS PIXELS, HEADLESS. A real
        # frame of a lit plane and a cube drawn through raylib's software
        # rasterizer inside the test suite -- no window, no GPU, no display
        # server -- with the pixels checked: non-trivial, the sky where the
        # sky is, the ground where the ground is, the lit face brighter than
        # the shaded one, and the same description drawn twice byte-identical.
        # Under a GPU build (the .exe's own test binary) the frame cases skip
        # rather than open a window; the overlay-alpha cases run everywhere.
        tests/test_render3d.cpp
        tests/test_world_surfaces.cpp
        tests/test_world_geometry.cpp
        # PHASE 3 -- THE SAME FRAME AGAINST COMMITTED GOLDEN IMAGES, by a stated
        # tolerance (tests/support/golden.hpp): the starter scene, the Docks at
        # noon and at night, and TRUE pitch looking up and down.
        tests/test_golden.cpp
        # PHASE 5 -- LIGHTING AND ATMOSPHERE: the lamp curve the shader and the
        # simulation share, the sun and the moon from the clock, the sky, the fog,
        # the lit description, and the lit frames against goldens.
        tests/test_light_model.cpp
        # 3D BUILD -- THE WORLD LANE. The chunk mesher over the real Docks:
        # the mesh is a deterministic function of the tile map (built twice,
        # same bytes, same scene hash), a wall cell emits its four sides and
        # a floor in a street emits none, shared faces between neighbours
        # are dropped, the light recolours without moving a vertex, and the
        # world scene instances only the chunks near the eye. Procedural
        # atlas: no art tree required.
        tests/test_chunk_mesher.cpp
        # 3D BUILD -- THE VIEWMODEL + HUD LANE. The player's own hands follow
        # the combat sim's state through Session (charge, hard hold, the
        # swing at the resolved tier, the guard, the cast, the flinch), the
        # posed parts are described and hashed, the terminal HUD composites
        # over the 3D frame BYTE-IDENTICALLY where it is opaque (llvmpipe), the
        # raised fists draw over the Docks and in front of a wall the body
        # stands against, and the washes are overlay pixels. Placeholder
        # arms: no licensed glb required.
        tests/test_viewmodel.cpp
        # PHASE 6 -- THE PEOPLE: the look, the figure, the clips, and that the
        # animation is a pure function of sim integers.
        tests/test_figure.cpp
        # PHASE 9 -- the look off the Kit's worn rows, and its hash.
        tests/test_gear_look.cpp
        # R3-BODIES -- the dress over the licensed rigs: the crowd's by id,
        # the cast's by hand, the dyes, the garment layers, the hash.
        tests/test_actor_dress.cpp
        # WEATHER, RENDER-ONLY (roadmap D15). The four skies as a pure
        # function of (seed, day, clock): the shipped seed's first days pinned
        # period by period and swept for four hundred, the clear sky proved
        # the old sky byte for byte at every minute, a session pinned to fog,
        # overcast or wind stepping to the clear run's tavern and population
        # digests while its frame moves, two sessions under one fog drawing
        # one frame, the veil in the description and in the headless frame twice
        # over, the summary's weather= field, and the wind bed's one-way wire.
        tests/test_weather.cpp
        # PHASE 14 -- THE SESSION, SAVED AND LOADED. A live session written to
        # a .granasav, a fresh one built from the bytes, the hashes equal on
        # the spot and still equal after both run on; the refusals; the slot
        # folder; the title and the SAVE / LOAD lists and their questions.
        tests/test_save_session.cpp
        # PHASE 15 -- THE SETTINGS ROWS AND THE DOOR. VOLUME, EFFECTS, MUSIC
        # and DAY through the controls file and back, the clamps, the row
        # indices with the bindings after the new sliders, the step-to-bus
        # table, the day length as a clock scale (only a non-default one moves
        # the hash), and the Gull's door heard on a headless engine.
        tests/test_settings.cpp
        # LAYOUT PASS (P15+) -- TEXT SIZE: one whole step, never past the
        # 320x180 page, and every page whole at LARGE (the TextProbe audit).
        tests/test_text_size.cpp
        tests/test_plate_rail.cpp
        tests/test_sign_space.cpp
        tests/test_layout_audit.cpp
        tests/test_sign_anchor.cpp
        tests/test_talk_view.cpp
        tests/test_eye_clear.cpp
        # PHASE 15 (Lane A) -- THE ENDING AND THE REOPENED OUTFALL. Epilogue
        # variants, credits, continue / new game, SESS v2/v1 saves, and the
        # Drowned Hold reopening the Outfall grate.
        tests/test_epilogue.cpp
        # PHASE 15 (Lane R) -- THE RING OF ILLUSION AND CORE ACT-AS. GuiseTable,
        # judgeAct truth table, Persona hash/save isolation, Watch frisk/warrant/
        # watchKin, Flame pierce & out-of-character breaks, street parting/reverence.
        tests/test_persona.cpp
        # PHASE 15 (Lane D) -- THE OUTFALL DUNGEON. Baked nine-room world, BFS
        # reachability across both dry lit levels, Thin Fellow + Tam Sedge's skin +
        # sleeve_knife, Merle + ring_of_illusion + ending close, save/load, canon.
        tests/test_dungeon.cpp
        # PHASE 15 (Lane C) -- SCRIPTED PLAYTHROUGH AND BAND-18 Z-AWARE WALK.
        tests/test_playthrough.cpp
        # PHASE 15 (F2) -- THE FIGHT UNDER THE WARD AND THE RING ON THE STREET.
        # Facing decides the blow, the bosses and the Old Stone hit back, steel
        # can't finish the Thin Fellow and the Flame can, the fight rides the
        # save, and a watchman lifting a purse in front of the street breaks
        # the ring (a priest still sees through it).
        tests/test_dungeon_fight.cpp
        # PHASE 15 (F1) -- REACHABLE, ORDERED, PERSISTENT. The real body walks
        # the grate to the Parlour to Merle and out with no placement anywhere,
        # level 1's roof, the lift lock, the close in the Parlour, the ward kept
        # across the round trip, SESS v1 + optional sections, a real P14 save.
        tests/test_outfall_walk.cpp
        # PHASE 15 (G3) -- THE FIGHT, PLAYED FAIR. A fresh MC's own hit points,
        # no top-ups, from the stair's foot through the Old Stone, the Parlour
        # and Merle; the ember only on a worn or broken Thin Fellow; the death
        # ceremony under the ward; the fight holding still under a page; the
        # rest spots; the save at the moment after the ember.
        tests/test_outfall_fight.cpp
        tests/test_duel_feel.cpp
        # PHASE 15+ (Lane M) -- paid passage (fares, hours, every refusal, the
        # trip itself), the local map's fog of war, and the cached map screen.
        tests/test_passage.cpp
        tests/test_street_economy.cpp
        tests/test_map_fog.cpp
        tests/test_map_screen.cpp
        # PHASE 15+ (LANE T) -- TALK AND TRADE. The haggle slider's reach,
        # ground and deeds with the coin-loop guard; the conversation's
        # service row; the barter and container pages' hit-tests.
        tests/test_talk_trade.cpp
        # PHASE 15+ (LANE P) -- the frame clock's arithmetic: min, 1% low,
        # average, and a Scope that costs nothing with no log active.
        tests/test_perf_log.cpp
        tests/test_r3_play.cpp
        # PHASE 15+ (AUDIT 1) -- the dial in a real fight under the ward (the
        # dungeon's tell, the Thin Fellow's duel), and the container and
        # barter pages driven through the Session.
        tests/test_dial_fight.cpp
        tests/test_container_barter.cpp
    )

    add_executable(granadad-tests tests/test_main.cpp ${GRANADAD_TEST_SOURCES})
    target_compile_definitions(granadad-tests PRIVATE
        GRANADAD_GOLDEN_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/golden")
    target_link_libraries(granadad-tests
        PRIVATE granadad-gate granadad-render granadad-render3d-rl granadad-audio
                granadad-workbench doctest::doctest)

    # GRANADAD_CONTENT_DIR_DEFAULT and _CRT_SECURE_NO_WARNINGS arrive through
    # granadad-gate's PUBLIC compile definitions. tests/test_world_hash.cpp
    # loads the real baked worlds and compares the C++ hash against what a JVM
    # produced from the same files, so it needs the content directory —
    # resolved through granadad/content/content_dir.hpp, which is the ONE
    # implementation of the runtime-env-first, compile-time-default-second
    # order the docker build actually proves.

    granadad_apply_determinism(granadad-tests)
    granadad_static_runtime(granadad-tests)

    # ONE ctest ENTRY PER TEST FILE. Not per case, and not one for the binary.
    #
    # WHAT THIS REPLACED AND WHY. Until #81 this was doctest_discover_tests(),
    # which registers every TEST_CASE as its own ctest entry — and ctest runs an
    # entry by LAUNCHING THE BINARY AGAIN with --test-case=. Four hundred and
    # sixty-three cases meant four hundred and sixty-three processes, each of
    # which re-did from scratch every expensive thing the suite has: reading the
    # baked world, parsing the raws, baking a six-hundred-body ward.
    #
    # That is not a startup cost you can shrug at. It is the reason a
    # file-static fixture DID NOT WORK: tests/test_ward_hunt.cpp measured it and
    # wrote it down — five cases reading one ten-hour soak paid for that soak
    # five times, 307 + 270 + 262 + 260 seconds, and the answer at the time was
    # to fold five named claims into one case to stop paying for it. That is a
    # test suite being deformed by its runner.
    #
    # A file is the unit because it is the unit a fixture can be shared inside.
    # tests/support/ward_fixture.hpp loads the district ONCE per process and
    # bakes a ward ONCE per hour; the cases in a file share both, and no case in
    # one file can see anything another file did. Crash isolation is kept at file
    # granularity: a segfault in test_render.cpp takes down that entry and
    # nothing else.
    #
    # THE FLOOR MOVED WITH IT, and got stronger rather than weaker. It used to
    # count ctest ENTRIES; it now counts DOCTEST CASES, read out of the binary
    # itself with --list-test-cases (see docker/build.Dockerfile). An entry count
    # can be inflated by registering entries; a case count cannot.
    #
    # AND THE PARTITION IS CHECKED. A per-file entry whose filter matches
    # nothing is a file that silently stops running — doctest exits 0 having run
    # no cases. granadad-test-partition-is-complete below adds up the per-file
    # counts and requires them to equal the binary's own total, so a case can
    # neither vanish nor be counted twice.
    #
    # The CMAKE_CROSSCOMPILING guard is kept for the reason recorded in
    # content/CMakeLists.txt: nothing here can run a Windows .exe on the Linux
    # build host. Cross builds register the single-binary entry, which is what
    # scripts/verify-windows.ps1 runs natively anyway.
    if(NOT CMAKE_CROSSCOMPILING)
        foreach(granadad_test_src IN LISTS GRANADAD_TEST_SOURCES)
            get_filename_component(granadad_test_file "${granadad_test_src}" NAME)
            # --order-by=file, so the order cases run in is the order they are
            # written in and is the same on every machine. A shared fixture and
            # an unstated order together are how you get a flake nobody can
            # reproduce, and this build cannot afford one.
            add_test(NAME "suite: ${granadad_test_file}"
                     COMMAND granadad-tests
                             "--source-file=*${granadad_test_file}"
                             --order-by=file)
        endforeach()
        # Pipe-separated, not semicolon-separated: a semicolon inside a -D value
        # is a CMake list separator and would arrive as N arguments instead of
        # one. The script splits on the pipe.
        string(REPLACE ";" "|" GRANADAD_TEST_SOURCES_PIPED "${GRANADAD_TEST_SOURCES}")
        add_test(NAME granadad-test-partition-is-complete
                 COMMAND ${CMAKE_COMMAND}
                         "-DGRANADAD_TEST_EXE=$<TARGET_FILE:granadad-tests>"
                         "-DGRANADAD_TEST_SOURCES=${GRANADAD_TEST_SOURCES_PIPED}"
                         -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckTestPartition.cmake")
    else()
        add_test(NAME granadad-tests COMMAND granadad-tests)
    endif()

    # THE GPU ONLY DRAWS: no readback outside render3d/rl/capture.cpp, by
    # grep (cmake/CheckNoGpuReadback.cmake). Runs on every build, cross
    # included -- it reads source files, not a binary.
    add_test(NAME granadad-no-gpu-readback
             COMMAND ${CMAKE_COMMAND}
                     "-DGRANADAD_NATIVE_DIR=${CMAKE_CURRENT_SOURCE_DIR}"
                     -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckNoGpuReadback.cmake")

    # The twin-run gate as a ctest entry. It is the only check in this build that
    # can catch nondeterminism rather than incorrectness, and a gate that is not
    # wired into `ctest` is a gate somebody has to remember to run.
    #
    # Cross builds skip it for the same reason as above: the .exe does not run
    # here. scripts/verify-windows.ps1 runs it natively on the other side.
    if(NOT CMAKE_CROSSCOMPILING)
        add_test(NAME granadad-lint-dialogue
                 COMMAND granadad-lint-dialogue "${GRANADAD_CONTENT_DIR}")
        add_test(NAME granadad-twin-run-gate COMMAND granadad-twin-gate)
        add_test(NAME granadad-world-hash-fingerprint
            COMMAND granadad-twin-gate --fingerprint
                    "${CMAKE_CURRENT_BINARY_DIR}/world-hash.txt")
        # S2: the same gate, over the district, with the Gilded Gull registered
        # and its movement clock driven. This is the only check in the build
        # that can catch NONDETERMINISM in the tavern rather than incorrectness
        # — fourteen actors, breadth-first routes, drink orders and a door
        # policy, run twice from one seed and required to agree bit for bit.
        #
        # A separate entry rather than a change to the default workload, so the
        # published cross-toolchain report stays frozen: it is compared byte for
        # byte between Linux and Windows, and a sprint that changed its contents
        # would be a sprint that regenerated the thing the comparison rests on.
        add_test(NAME granadad-twin-run-gate-tavern
            COMMAND granadad-twin-gate --tavern --ticks 900)
        # S7: the same gate over the ward's compounds -- 122 households, five
        # courtyards, the roll, the bonds and the priest's hearings, run twice
        # from one seed and required to agree bit for bit.
        #
        # 90,000 TICKS AND NOT 900, and the number is load-bearing. A day is
        # the ward's unit: at 86,400 ticks to the day a shorter run would tick
        # a system that had not yet done a day's work and would compare an
        # untouched roll twice, which is a green that proves nothing. This
        # crosses one day boundary and the twin run therefore compares a ward
        # that has grown, eaten, bought and been paid.
        add_test(NAME granadad-twin-run-gate-ward
            COMMAND granadad-twin-gate --ward --ticks 90000)
        # S7: THE BALANCE BAR, ENFORCED BY THE BUILD. Two years of the
        # compounds, and the run exits non-zero if the ward starves past
        # kStarvationBarPermille (the Java build's own 5%) OR if it drowns in
        # surplus with nothing scarce in it. A balance claim nobody can fail is
        # a balance claim nobody has made.
        add_test(NAME granadad-ward-soak COMMAND granadad-twin-gate --ward-soak 730)
        # #78: THE SAME GATE OVER THE DISTRICT'S OWN PEOPLE, and this is the
        # real determinism test of the port.
        #
        # The tavern's fourteen and the compound roll are both small and both
        # mostly bookkeeping. The population is six hundred and seventy-eight
        # bodies running a bounded A* with per-actor jitter, an open-addressing
        # occupancy index with backward-shift deletion, a shove that draws
        # against a named stream, and a policy stack whose ties are broken by
        # position. Every one of those is a place where an iteration order or a
        # hash bucket could leak into state, and none of them can be caught by
        # anything except running the whole thing twice and comparing.
        #
        # STARTED AT FOUR IN THE AFTERNOON AND RUN FOR SIX HOURS OF WARD TIME,
        # which is the number that matters. A run inside one shift compares a
        # district that stood at the same posts throughout; this one crosses the
        # end of the day trades at six, the night roster coming on at six, the
        # ward going home, eating, and the thieves' window opening at ten.
        # 7,200 TICKS, WHICH IS TWO HOURS OF WARD TIME, and the number is a
        # trade the gate has to make out loud. The Docker host check compiles
        # -DCMAKE_BUILD_TYPE=Debug, and this runs six hundred and seventy-eight
        # bodies TWICE; a whole day here would be minutes of every build, which
        # is how a gate stops being a gate somebody runs. Two hours starting at
        # four in the afternoon still crosses the thing that matters: the day
        # trades end at six, the night roster comes on at six, and the ward
        # walks home in between.
        add_test(NAME granadad-twin-run-gate-population
            COMMAND granadad-twin-gate --population --population-hour 16 --ticks 7200)
        # PHASE 15+ (A5): the same population run with the forecast worker on.
        # Same hash as the plain one (the baseline doesn't move), and it fails
        # if the forecast's memo answered no search at all.
        add_test(NAME granadad-twin-run-gate-population-forecast
            COMMAND granadad-twin-gate --population --population-hour 16 --ticks 7200 --forecast)
        # RADIANT BUILD: the taproom AND the district's people on one engine,
        # wired together the way the client wires them (Tavern::attachPeople),
        # which is the ONLY live twin run in the build whose radiant board is
        # populated and moving -- the driver takes an errand off it every six
        # simulated minutes, and both runs must agree bit for bit about a
        # board that was generated off six hundred live bodies. 900 ticks,
        # the tavern entry's own number: the population's determinism has its
        # own two-hour entry above; this one exists to compare radiant STATE,
        # posted at attach and moved by the driver, not to re-prove the crowd.
        add_test(NAME granadad-twin-run-gate-radiant
            COMMAND granadad-twin-gate --tavern --population --population-hour 16 --ticks 900)

        # PHASE 14 -- THE SAVE-LOAD GATE. Run A straight; run B the same run
        # cut at t=2000, every registered system written into one .granasav
        # (the Gull, the roll, the people, the synthetic five), a FRESH engine
        # built, restore_tick, every section read in, carried on to 2400 --
        # and the two held to each other on the combined hash AND every byte
        # of the report. Everything on at once (--tavern --ward --population)
        # so nothing rides through unsaved, at four hours of the day: 01:00
        # with the ward asleep, 08:00 going to work, 16:00 the baseline's
        # hour, 22:00 the night trade. The save lands at t=2000, inside the
        # street assault's window (1800-2160), so a fight mid-swing crosses
        # the gap too.
        foreach(granadad_save_hour 1 8 16 22)
            add_test(NAME granadad-twin-run-gate-save-load-h${granadad_save_hour}
                COMMAND granadad-twin-gate --tavern --ward --population
                        --population-hour ${granadad_save_hour} --ticks 2400 --save-at 2000)
        endforeach()
        # And two longer ones. The population baseline's own run -- 7200
        # ticks from 16:00, two hours of the district -- cut in half at t=3600,
        # so the number the baseline is taken from is also proved to survive
        # a save. And a save that CROSSES MIDNIGHT: the Gull opens at 19:00,
        # so t=17940 is 23:59 and the run carries on to 00:10 -- the day
        # number rolls on the far side of the load.
        add_test(NAME granadad-twin-run-gate-save-load-population-7200
            COMMAND granadad-twin-gate --population --population-hour 16 --ticks 7200 --save-at 3600)
        add_test(NAME granadad-twin-run-gate-save-load-midnight
            COMMAND granadad-twin-gate --tavern --ward --ticks 18600 --save-at 17940)
    endif()
endif()

# ---------------------------------------------------------------------------
# granadad-godot -- the sim as a Godot extension (godot/bin/granadad_sim).
#
# OFF by default and outside every other target: the docker gate never sees it.
# godot/tools/build_sim.ps1 turns it on. It needs one header that is Godot's,
# not ours, so it isn't in the tree: `godot --headless
# --dump-gdextension-interface` writes it, and GRANADAD_GODOT_HEADER_DIR says
# where it landed. Links granadad-sim and nothing that draws.
# ---------------------------------------------------------------------------
if(GRANADAD_BUILD_GODOT)
    set(GRANADAD_GODOT_HEADER_DIR "" CACHE PATH
        "The directory `godot --dump-gdextension-interface` wrote gdextension_interface.h into")
    if(NOT EXISTS "${GRANADAD_GODOT_HEADER_DIR}/gdextension_interface.h")
        message(FATAL_ERROR
            "GRANADAD_BUILD_GODOT needs GRANADAD_GODOT_HEADER_DIR to hold gdextension_interface.h "
            "(run godot --headless --dump-gdextension-interface in it)")
    endif()
    add_library(granadad-godot SHARED godot/granadad_gdext.cpp)
    target_include_directories(granadad-godot PRIVATE "${GRANADAD_GODOT_HEADER_DIR}")
    target_link_libraries(granadad-godot PRIVATE granadad-sim)
    set_target_properties(granadad-godot PROPERTIES OUTPUT_NAME granadad_sim PREFIX "")
    if(MINGW)
        # One file to drop beside the project: no libc++ or libunwind DLL to
        # carry along with it.
        target_link_options(granadad-godot PRIVATE -static)
    endif()
endif()

# ---------------------------------------------------------------------------
# install — this is what the docker build harvests into dist/
# ---------------------------------------------------------------------------
if(GRANADAD_BUILD_CLIENT)
    install(TARGETS granadad RUNTIME DESTINATION .)
    # If SDL ended up shared (it should not — we ask for static) carry the DLL.
    if(TARGET SDL3::SDL3-shared)
        install(FILES $<TARGET_FILE:SDL3::SDL3-shared> DESTINATION .)
    endif()
endif()
if(GRANADAD_BUILD_TESTS)
    install(TARGETS granadad-tests RUNTIME DESTINATION .)
    # Shipped so the format reader can be tested on the toolchain that actually
    # ships it. Before #75 this binary was compiled, linked and thrown away,
    # which meant the cross-platform determinism claim rested on one platform.
    install(TARGETS granadad-content-tests RUNTIME DESTINATION .)
endif()

# The twin-run gate ships whether or not tests are built: it is not a test, it
# is the determinism proof, and its --fingerprint report is the sim-side half of
# the cross-toolchain comparison scripts/verify-windows.ps1 completes.
install(TARGETS granadad-twin-gate RUNTIME DESTINATION .)
# The workbench beside the game in dist/, so the owner's Windows build carries it.
install(TARGETS granadad-workbench-app RUNTIME DESTINATION .)

# The lamp baker ships for one reason: content/maps/src is not in the build
# context, so the only place the bake can actually be RE-DERIVED from the
# authored Tiled source is on the machine that has the repo. Shipping it means
# `granadad-bake-lamps.exe content/maps/src/docks_surface.tmx <out>` and a diff
# is the whole verification, rather than a claim about a file nobody can
# regenerate.
install(TARGETS granadad-bake-lamps RUNTIME DESTINATION .)

# The audio probe ships for the same reason the lamp baker does: the docker
# context has no Kenney audio, so the only machine that can render the REAL
# sound bank to an inspectable WAV is the one with the repo.
install(TARGETS granadad-audio-probe RUNTIME DESTINATION .)

# The content packer ships so that PACKAGING NEVER NEEDS A BUILD. The owner
# directive behind it: producing granadad-standalone.exe must not depend on
# compiling the game or running its test cycle. With this tool in dist/ (and
# granadad-base-stripped.exe beside it, published by docker/build.Dockerfile),
# scripts/package-standalone.ps1 re-packs a content tweak on the host in
# seconds: run the packer over content/, concatenate onto the stripped base,
# done. The docker build still packs its own standalone every green run --
# that is the CI proof of the mechanism -- but it is no longer the only path.
install(TARGETS granadad-pack-content RUNTIME DESTINATION .)
install(TARGETS granadad-lint-dialogue RUNTIME DESTINATION .)
