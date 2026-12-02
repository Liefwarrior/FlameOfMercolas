#pragma once

// GEAR MESHES -- the one model of each held thing, wherever it is drawn: in
// the player's hands (viewmodel.cpp), on a figure's hand or arm (figure.cpp)
// and lying on the ground (the gear pitch). ONE MODEL PER ITEM: the maul is
// the same sooty sledge in the fist, on a bouncer's shoulder and on the
// cobbles; the round shield the same oak, iron rim and boss.
//
// UNITS AND AXES, for every function here. Real-world metres (a tile is a
// metre: the eye stands 1.65 up). A WEAPON: the middle of its grip at the
// origin, its business end (the blade's point, the head) up +Y, its edge --
// the blade's edge, the axe's bit, the hammer's striking face -- forward
// toward -Z, its flats to +-X. A SHIELD: its centre at the origin, the face
// it is held by (planks, grip bar, straps) toward +Z, the outer face and the
// boss toward -Z, its top up +Y; the hand closes on kGearShieldGrip.
//
// Everything is written THROUGH a shapes::Builder: its `xf` places the
// thing (a hand's frame, a bone's rest place, the ground) and, when the
// builder is rigged, every vertex added is weighted to its `bone`. Vertex
// colours only, no textures; normals are filled when the mesh is put
// (SceneDescription::putMesh). Pure functions of their arguments; the
// circle and the curves are literal tables, so the vertices are the same
// bytes on every machine.

#include <cstdint>
#include <string_view>

#include "granadad/render3d/gear_look.hpp"
#include "granadad/render3d/scene.hpp"
#include "granadad/render3d/shapes.hpp"

namespace granadad::render3d {

/// The held things with a model of their own. Append-only.
enum class GearWeapon : std::uint8_t {
    None = 0,
    Club,         // the cudgel: a studded wooden club
    Dagger,       // the knife and the dagger
    Sword,        // a straight cross-hilted blade (an Edged hand with no row)
    Cutlass,      // the docks' curved, single-edged blade, cup guard and bow
    Hatchet,      // a short haft to a cleaver head
    Mace,         // a wrapped grip to a six-flanged iron head
    Maul,         // two hands: a long haft to a sooty sledge head
    BoardingAxe,  // two hands: a long haft to a bearded blade and a back spike
};
inline constexpr std::size_t kGearWeaponCount = 9;

/// The weapon an item's render key names ("cudgel", "knife", "dagger",
/// "sword", "cutlass", "hatchet", "mace", "maul", "boarding_axe"), else None.
[[nodiscard]] GearWeapon gearWeaponOfModel(std::string_view model) noexcept;
/// The weapon a figure's prop draws as (GearProp): None for a prop with no
/// model here (the bottle, the boat hook), the Evictor the club.
[[nodiscard]] GearWeapon gearWeaponOfProp(GearProp prop) noexcept;
/// The middle of a weapon's business end from its grip, along +Y (a blade's
/// point, a head's middle), metres.
[[nodiscard]] float gearWeaponReach(GearWeapon weapon) noexcept;

/// Writes the weapon through `b` (nothing for None).
void pushGearWeapon(shapes::Builder& b, GearWeapon weapon);

/// Where the hand closes on a shield, in the shield's frame: the middle of
/// the grip bar, behind the boss.
inline constexpr Vec3 kGearShieldGrip{0.0F, 0.0F, 0.034F};
/// A shield's radius: the round shield 0.27, the buckler 0.15.
[[nodiscard]] float gearShieldRadius(GearShield shield) noexcept;
/// Writes the shield through `b` (nothing for None): round, twenty sides.
/// The round shield is oak planks with their seams, a dark iron rim, a domed
/// iron boss; on its inner face two leather straps across the planks and the
/// grip bar over the hollow behind the boss. The buckler is all iron with a
/// boss.
void pushGearShield(shapes::Builder& b, GearShield shield);

}  // namespace granadad::render3d
