// The Ring of Illusion (godot/game/ring.gd): the faces it has to give, the
// one that's up, what the Watch has heard of each, and persona.hpp's one rule
// for whose name a seen act goes down under.

#include "gdext_common.hpp"

namespace granadad::gdext {
namespace {

// faces_load(json) -> how many faces the ring has to give
// `json` is content/raws/persona/guises.json, whole. A second call replaces
// the first.
void facesLoad(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.faces = sim::GuiseTable::fromJson(textArg(args, 0));
    intRet(ret, static_cast<std::int64_t>(s.faces.rows().size()));
}

// face_row(index) -> [face, fits, frisked, watch_kin, posture], or [] past the
// end. Rows come in the raws' order. `face` is persona.hpp's Guise, `fits` a
// bit for each GuiseAct the face carries, `posture` its StreetPosture.
void faceRow(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::vector<sim::GuiseRow>& rows = s.faces.rows();
    const std::int64_t at = intArg(args, 0);
    if (at < 0 || static_cast<std::size_t>(at) >= rows.size()) {
        intsOut(ret, {});
        return;
    }
    const sim::GuiseRow& row = rows[static_cast<std::size_t>(at)];
    intsRet(ret, {static_cast<std::int64_t>(row.guise), static_cast<std::int64_t>(row.fits),
                  row.frisked ? 1 : 0, row.watchKin ? 1 : 0,
                  static_cast<std::int64_t>(row.posture)});
}

// face() -> the face that's up, 0 for your own
void face(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intRet(ret, static_cast<std::int64_t>(s.persona.presented()));
}

// put_face(face) -> the face that's up after. 0 takes it down. A face the
// table doesn't hold is refused and nothing changes.
void putFace(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t want = intArg(args, 0);
    if (want >= 0 && want < static_cast<std::int64_t>(sim::kGuiseCount)) {
        const sim::Guise guise = static_cast<sim::Guise>(want);
        if (guise == sim::Guise::None || s.faces.row(guise) != nullptr) {
            s.persona.put(guise);
        }
    }
    intRet(ret, static_cast<std::int64_t>(s.persona.presented()));
}

// street_act(act, heat, witnessed, seer) -> [report, breaks, face, face_heat]
// Tavern::noteStreetAct on the persona kept here: persona.hpp's one rule
// (judgeAct), then what the room does with the answer. Reported against the
// face, `heat` goes on the face. Reported against the man with a break, the
// face is DOWN when this returns and the break is on record. Heat on the
// man's own name is the caller's to keep: there's no ledger on this side.
// `act` is a GuiseAct, `seer` a Seer, `report` an ActReport, `breaks` a
// GuiseBreak. `face` is the one that was up when it was done and `face_heat`
// what the Watch has heard of that face after.
void streetAct(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t act = intArg(args, 0);
    const std::int64_t heat = intArg(args, 1);
    const bool witnessed = intArg(args, 2) != 0;
    const std::int64_t eyes = intArg(args, 3);
    if (act < 0 || act >= static_cast<std::int64_t>(sim::kGuiseActCount)) {
        intsOut(ret, {});
        return;
    }
    const sim::Seer seer = eyes == 1   ? sim::Seer::Priest
                           : eyes == 2 ? sim::Seer::Wielder
                                       : sim::Seer::Stranger;
    const sim::Guise was = s.persona.presented();
    const sim::ActVerdict verdict =
        sim::judgeAct(was, s.faces, static_cast<sim::GuiseAct>(act), witnessed, seer);
    if (verdict.report == sim::ActReport::Guise) {
        if (heat > 0) {
            s.persona.addHeat(was, static_cast<std::int32_t>(std::min<std::int64_t>(
                                       heat, sim::kHeatMax)));
        }
    } else if (verdict.report == sim::ActReport::True &&
               verdict.breaks != sim::GuiseBreak::None) {
        s.persona.breakIllusion();
    }
    intsRet(ret, {static_cast<std::int64_t>(verdict.report),
                  static_cast<std::int64_t>(verdict.breaks), static_cast<std::int64_t>(was),
                  s.persona.heat(was)});
}

// face_heat(face) -> [heat, wanted, breaks]
// What the Watch has heard about a face, whether there's paper out on it,
// and how many times the illusion has been broken (one count, not per face).
void faceHeat(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::int64_t want = intArg(args, 0);
    const sim::Guise guise = want >= 0 && want < static_cast<std::int64_t>(sim::kGuiseCount)
                                 ? static_cast<sim::Guise>(want)
                                 : sim::Guise::None;
    intsRet(ret, {s.persona.heat(guise), s.persona.wanted(guise) ? 1 : 0, s.persona.breaks()});
}

// faces_cool(second) -> 0
// The ledger's own forgetting, on the run's clock in seconds: a point off
// every face each kHeatCoolSeconds.
void facesCool(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    s.persona.cool(intArg(args, 0));
    intRet(ret, 0);
}

// faces_keep() -> the persona's own save image, a byte to a number. [] while
// no face has ever been up, the same nothing the sim hashes.
void facesKeep(Sim& s, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    std::vector<std::uint8_t> image;
    if (s.persona.active()) {
        s.persona.encodeSave(image);
    }
    intsOut(ret, std::vector<std::int64_t>(image.begin(), image.end()));
}

// faces_take(image) -> 1 if it took
// The image faces_keep() gave, as bytes. Atomic, the sim's own decode: a bad
// one changes nothing. An empty one is a persona that's never been worn.
void facesTake(Sim& s, const GDExtensionConstTypePtr* args, GDExtensionTypePtr ret) {
    const std::string_view image = textArg(args, 0);
    if (image.empty()) {
        s.persona = sim::Persona{};
        intRet(ret, 1);
        return;
    }
    const std::span<const std::uint8_t> bytes{
        reinterpret_cast<const std::uint8_t*>(image.data()), image.size()};
    intRet(ret, s.persona.decodeSave(bytes) ? 1 : 0);
}

// street_rules() -> the Watch's numbers for the street, in the order
// godot/game/ring.gd's Rule enum names them. Add at the END.
void streetRules(Sim&, const GDExtensionConstTypePtr*, GDExtensionTypePtr ret) {
    intsRet(ret, {
                     sim::kSheatheGraceSeconds,  // 0, seconds a raised blade is given
                     sim::kSheatheOffenceHeat,   // 1, what ignoring it costs
                     sim::kWatchSightTiles,      // 2, how far a watchman sees, in tiles
                     sim::kHeatMax,              // 3, the top of the heat scale
                     sim::kWarrantAt,            // 4, heat at which there's paper out
                     sim::kWarrantLapsesAt,      // 5, and under which it lapses
                     sim::kHeatCoolSeconds,      // 6, seconds the ward takes to forget a point
                     sim::kWatchClosingSeconds,  // 7, seconds a watchman stays on you over one cause
                 });
}

[[maybe_unused]] const bool added = addMethods({
    {"faces_load", facesLoad, Type::Int, {Type::Bytes}, {"json"}},
    {"face_row", faceRow, Type::Ints, {Type::Int}, {"index"}},
    {"face", face, Type::Int, {}, {}},
    {"put_face", putFace, Type::Int, {Type::Int}, {"face"}},
    {"street_act", streetAct, Type::Ints,
     {Type::Int, Type::Int, Type::Int, Type::Int},
     {"act", "heat", "witnessed", "seer"}},
    {"face_heat", faceHeat, Type::Ints, {Type::Int}, {"face"}},
    {"faces_cool", facesCool, Type::Int, {Type::Int}, {"second"}},
    {"faces_keep", facesKeep, Type::Ints, {}, {}},
    {"faces_take", facesTake, Type::Int, {Type::Bytes}, {"image"}},
    {"street_rules", streetRules, Type::Ints, {}, {}},
});

}  // namespace
}  // namespace granadad::gdext
