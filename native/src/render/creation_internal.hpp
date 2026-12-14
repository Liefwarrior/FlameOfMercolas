#pragma once

// The creation flow's page vocabulary, shared between creation.cpp (the doors,
// the roster, the quiz, the past, the quick starts' sheet) and
// creation_guided.cpp (Phase 15+ lane C: name, homeland, omen, the custom
// calling, review). Private to those two files -- not an include path anyone
// else reaches -- so a colour or a foot's wording has ONE definition and the
// guided steps cannot drift from the screens beside them.

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

#include "granadad/render/actor_sheet.hpp"
#include "granadad/render/controls.hpp"
#include "granadad/render/panel.hpp"
#include "granadad/sim/attributes.hpp"
#include "granadad/sim/chargen_raws.hpp"

namespace granadad::render::creation_detail {

/// "THE MUDLARK" -> "MUDLARK".
[[nodiscard]] std::string meterName(const std::string& axisName);
[[nodiscard]] Rgb axisAccent(sim::ChargenAxis axis) noexcept;
[[nodiscard]] Rgb attributeAccent(sim::AttributeId attribute) noexcept;
[[nodiscard]] std::string signed32(std::int32_t value);
[[nodiscard]] PanelOption navOf(std::string_view key, std::string_view label);
[[nodiscard]] std::vector<PanelOption> navFeet(InputDevice dev, std::string_view backVerb,
                                               std::string_view confirmVerb,
                                               std::string_view digits);
[[nodiscard]] std::string confirmVerbOf(InputDevice dev, std::string_view verb);

/// The ward's actor art, loaded once per content dir for the life of the
/// process -- every CreationFlow (and every test's) shares the one decode.
[[nodiscard]] const ActorSheet& creationActors(const std::filesystem::path& contentDir);

/// "Eighteen, apprentice..." -> "EIGHTEEN, APPRENTICE...": the font's register.
[[nodiscard]] std::string upperAscii(std::string_view text);

/// The opening sentences of `text` that fit in `maxChars`, whole -- at least
/// the first, however long.
[[nodiscard]] std::string leadSentences(std::string_view text, std::size_t maxChars);

}  // namespace granadad::render::creation_detail
