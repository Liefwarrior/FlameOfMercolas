#include "internal.hpp"

// PHASE 15+ (LANE P). THE ROOM'S CULL. Indoors the world scene names the room
// the eye stands in and its openings (scene.hpp SceneRoom, room_portals.cpp);
// a placed piece outside the room's box is drawn only when it touches the cone
// from the eye through one of the openings -- every sight line out of the room
// runs through one. Built once a frame, read per piece by drawStatic.

namespace granadad::render3d {

using namespace rl;

namespace {

[[nodiscard]] Vector3 v3(const Vec3& v) noexcept {
    return Vector3{v.x, v.y, v.z};
}

}  // namespace

void Backend::Impl::prepareRoomCull(const SceneDescription& sc) {
    RoomCull& room = roomCull;
    room.live = false;
    room.planes.clear();
    if (!sc.room.active) {
        return;
    }
    const Vector3 eye = v3(sc.camera.position);
    for (const ScenePortal& portal : sc.room.portals) {
        Vector3 p[4];
        for (int i = 0; i < 4; ++i) {
            p[i] = v3(portal.corner[i]);
        }
        // The eye in the opening's own plane sees along it every way: no cull.
        const Vector3 facing = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(p[1], p[0]),
                                                                    Vector3Subtract(p[3], p[0])));
        if (std::fabs(Vector3DotProduct(facing, Vector3Subtract(eye, p[0]))) < 0.05F) {
            room.planes.clear();
            return;
        }
        const Vector3 middle = Vector3Scale(Vector3Add(Vector3Add(p[0], p[1]), Vector3Add(p[2], p[3])), 0.25F);
        for (int i = 0; i < 4; ++i) {
            Vector3 n = Vector3CrossProduct(Vector3Subtract(p[i], eye), Vector3Subtract(p[(i + 1) % 4], eye));
            const float length = Vector3Length(n);
            if (length < 1e-6F) {
                room.planes.clear();
                return;
            }
            n = Vector3Scale(n, 1.0F / length);
            if (Vector3DotProduct(n, Vector3Subtract(middle, eye)) < 0.0F) {
                n = Vector3Negate(n);
            }
            room.planes.push_back(n.x);
            room.planes.push_back(n.y);
            room.planes.push_back(n.z);
            room.planes.push_back(-Vector3DotProduct(n, eye));
        }
    }
    room.lo = v3(sc.room.lo);
    room.hi = v3(sc.room.hi);
    room.live = true;
}

bool Backend::Impl::roomSees(const Vector3& c, float radius) const noexcept {
    const RoomCull& room = roomCull;
    const float dx = std::max({room.lo.x - c.x, 0.0F, c.x - room.hi.x});
    const float dy = std::max({room.lo.y - c.y, 0.0F, c.y - room.hi.y});
    const float dz = std::max({room.lo.z - c.z, 0.0F, c.z - room.hi.z});
    if (dx * dx + dy * dy + dz * dz <= radius * radius) {
        return true;
    }
    const std::size_t count = room.planes.size();
    for (std::size_t at = 0; at < count; at += 16) {
        bool inside = true;
        for (std::size_t k = at; inside && k < at + 16; k += 4) {
            inside = room.planes[k] * c.x + room.planes[k + 1] * c.y + room.planes[k + 2] * c.z +
                         room.planes[k + 3] >=
                     -radius;
        }
        if (inside) {
            return true;
        }
    }
    return false;
}

}  // namespace granadad::render3d
