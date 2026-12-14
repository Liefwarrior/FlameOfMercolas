#pragma once

// THE ONE PLACE A MADE CHARACTER IS HANDED TO THE SIM. Phase 15+ lane C.
//
// The guided creation flow (render/creation.hpp) ends in a CharacterBuildSpec;
// onCharacterCreated() applies it to a freshly built Session, once, through the
// engine's own public seams -- the sheet, the homeland's leanings, every
// effect the biography and the homeland's trait add, and the omen's gift.
//
// It is the two blocks run_client() used to carry inline (#84's sheet and
// #92's effects), moved here whole and extended, so a quick start applies
// byte-for-byte what it always did: same calls, same order, same stdout lines.
// A spec with no homeland and no omen never touches PlayerOrigin, which is
// what keeps the baselines still (sim/omen.hpp).
//
// The codebase's idiom is a returned struct and one call, not a delegate;
// "OnCharacterCreated" is the Phase 15+ spec's name for the seam, kept as the
// function's.

#include <filesystem>
#include <string>

#include "granadad/render/creation.hpp"
#include "granadad/sim/omen.hpp"

namespace granadad::render {

class Session;

/// Applies `spec` to `session`'s player. Call once, on a new game only (not a
/// load, not the title's backdrop, not the case watch).
void onCharacterCreated(Session& session, const CharacterBuildSpec& spec);

/// The line the world says when `omen`'s gift fires -- the raws' firedLine,
/// loaded once per content directory and kept. A plain fallback if the raws
/// cannot be read, so a gift never fires in silence.
[[nodiscard]] const std::string& omenFiredLine(const std::filesystem::path& contentDir,
                                               sim::Omen omen);

}  // namespace granadad::render
