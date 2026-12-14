#include "granadad/sim/omen.hpp"

#include <utility>

#include "granadad/sim/save_bytes.hpp"

namespace granadad::sim {

std::string_view omenId(Omen omen) noexcept {
    switch (omen) {
        case Omen::Eclipse:
            return "eclipse";
        case Omen::OfferingNight:
            return "offering_night";
        case Omen::Almighty:
            return "almighty";
        case Omen::None:
            break;
    }
    return {};
}

std::optional<Omen> omenFromId(std::string_view id) noexcept {
    for (std::size_t i = 1; i < kOmenCount; ++i) {
        const auto omen = static_cast<Omen>(i);
        if (omenId(omen) == id) {
            return omen;
        }
    }
    return std::nullopt;
}

bool OmenGift::spend(Omen omen, std::int32_t day) noexcept {
    if (omen != omen_ || !readyOn(day)) {
        return false;
    }
    lastDay_ = day;
    ++uses_;
    return true;
}

void PlayerOrigin::bestow(std::string homelandId, Omen omen) {
    homelandId_ = std::move(homelandId);
    gift_ = OmenGift(omen);
}

void PlayerOrigin::hashInto(HashSink& sink) const {
    sink.put_int(static_cast<std::uint32_t>(homelandId_.size()));
    for (const char c : homelandId_) {
        sink.put_byte(static_cast<std::uint32_t>(static_cast<unsigned char>(c)));
    }
    sink.put_byte(static_cast<std::uint32_t>(gift_.omen_));
    sink.put_int(static_cast<std::uint32_t>(gift_.lastDay_));
    sink.put_int(static_cast<std::uint32_t>(gift_.uses_));
}

namespace {
constexpr std::uint8_t kOriginVersion = 1;
}  // namespace

void PlayerOrigin::encodeSave(std::vector<std::uint8_t>& out) const {
    savebytes::putHead(out, 'B', 'N', kOriginVersion);
    savebytes::putStr(out, homelandId_);
    savebytes::putU8(out, static_cast<std::uint32_t>(gift_.omen_));
    savebytes::putI32(out, gift_.lastDay_);
    savebytes::putI32(out, gift_.uses_);
}

bool PlayerOrigin::decodeSave(std::span<const std::uint8_t> in) {
    savebytes::Reader r(in);
    if (!r.head('B', 'N', kOriginVersion)) {
        return false;
    }
    std::string homeland = r.str();
    const std::uint8_t omen = r.u8();
    const std::int32_t lastDay = r.i32();
    const std::int32_t uses = r.i32();
    if (!r.done() || omen >= kOmenCount || lastDay < -1 || uses < 0) {
        return false;
    }
    homelandId_ = std::move(homeland);
    gift_.omen_ = static_cast<Omen>(omen);
    gift_.lastDay_ = lastDay;
    gift_.uses_ = uses;
    return true;
}

}  // namespace granadad::sim
