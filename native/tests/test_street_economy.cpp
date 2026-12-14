// PHASE 15+ -- THE STREET'S PURSES (sim/street_economy.hpp).
//
// The rule an hour at a time on a small street of my own, then the real raws
// for a month with the ledger checked every day: every purse and till is what
// was minted less what was sunk, or the loop's making or losing money it can't
// account for.
#include <doctest/doctest.h>

#include <fstream>
#include <sstream>
#include <string>

#include "granadad/content/content_dir.hpp"
#include "granadad/sim/street_economy.hpp"
#include "granadad/sim/world_hash.hpp"

namespace sim = granadad::sim;
namespace content = granadad::content;

namespace {

constexpr const char* kSmall = R"({
  "jobs": [
    {"id": "maritime", "wage": 2, "from": 6, "to": 14, "drinks": true, "bed": "lodging"},
    {"id": "serf", "wage": 1, "from": 7, "to": 17},
    {"id": "trade", "wage": 2, "from": 8, "to": 20},
    {"id": "clergy", "wage": 1, "from": 7, "to": 19},
    {"id": "wastrel", "wage": 0, "from": 9, "to": 9, "begs": true, "bed": "rough"},
    {"id": "bad", "wage": "lots"}
  ],
  "houses": [
    {"id": "oven", "name": "the Oven", "keeper": "crumb", "kind": "meal", "price": 2, "daily": 6, "cost": 1},
    {"id": "pot", "name": "the pot", "keeper": "maell", "kind": "meal", "price": 0, "daily": 4, "cost": 1},
    {"id": "tap", "name": "the tap", "keeper": "venn", "kind": "ale", "price": 3, "daily": 10, "cost": 1},
    {"id": "beds", "name": "upstairs", "keeper": "venn", "kind": "beds", "price": 4, "daily": 2},
    {"id": "cots", "name": "the cots", "keeper": "maell", "kind": "beds", "price": 0, "daily": 1},
    {"id": "nowhere", "kind": "brothel", "price": 1, "daily": 1}
  ]
})";

[[nodiscard]] sim::StreetEconomy small() {
    sim::StreetEconomy street;
    REQUIRE(street.load(kSmall));
    return street;
}

[[nodiscard]] std::uint64_t hashOf(const sim::StreetEconomy& street) {
    sim::HashSink sink(0x5354524545ull);
    street.hashInto(sink);
    return sink.finished();
}

[[nodiscard]] std::string slurp(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

}  // namespace

TEST_CASE("the street's raws: a bad row goes, the rest stand") {
    sim::StreetEconomy street = small();
    CHECK(street.jobs().size() == 5);
    CHECK(street.jobIndex("bad") == -1);
    CHECK(street.houses().size() == 5);
    CHECK(street.houseIndex("nowhere") == -1);
    CHECK(street.houses()[0].left == 6);
    sim::StreetEconomy none;
    CHECK_FALSE(none.load("not json"));
    CHECK_FALSE(none.load(R"({"jobs": []})"));
    CHECK_FALSE(none.loaded());
}

TEST_CASE("joining: once a key, and what they walked in with is counted in") {
    sim::StreetEconomy street = small();
    const std::int32_t jo = street.join("docks/sailor_1", "maritime", 10, "");
    CHECK(jo == 0);
    CHECK(street.join("docks/sailor_1", "serf", 99, "") == jo);
    CHECK(street.bodies()[0].coin == 10);
    CHECK(street.ledger().minted == 10);
    CHECK(street.join("", "serf", 1, "") == -1);
    CHECK(street.bodies()[static_cast<std::size_t>(street.join("x", "dancing master", 0, ""))].job == -1);
    const std::int32_t venn = street.join("venn", "trade", 300, "venn");
    CHECK(street.keeperOf(street.houseIndex("tap")) == venn);
    CHECK(street.keeperOf(street.houseIndex("beds")) == venn);
    CHECK(street.keeperOf(street.houseIndex("oven")) == -1);
    CHECK(street.keepsAny(venn));
    CHECK_FALSE(street.keepsAny(jo));
}

TEST_CASE("a sailor's day ashore: work, a meal, a pint, a bed, and Venn's till at dawn") {
    sim::StreetEconomy street = small();
    const std::int32_t venn = street.join("venn", "trade", 20, "venn");
    street.join("crumb", "trade", 10, "crumb");
    const std::int32_t jo = street.join("jo", "maritime", 0, "");
    const auto& body = street.bodies()[static_cast<std::size_t>(jo)];
    const auto& tap = street.houses()[static_cast<std::size_t>(street.houseIndex("tap"))];
    const auto& oven = street.houses()[static_cast<std::size_t>(street.houseIndex("oven"))];

    street.hour(6);   // dawn: the houses opened full, so nobody's bought anything in yet -- and the shift starts
    CHECK(tap.left == 10);
    CHECK(oven.left == 6);
    CHECK(street.bodies()[static_cast<std::size_t>(venn)].coin == 20);
    CHECK(body.doing == sim::StreetDoing::Working);
    CHECK(body.coin == 2);
    street.hour(7);   // a meal hour, and sixty-two in the belly: off the oven, not the pot, and the hour with it
    CHECK(body.doing == sim::StreetDoing::Eating);
    CHECK(body.where == street.houseIndex("oven"));
    CHECK(body.coin == 0);
    CHECK(body.belly == sim::kStreetMax);
    street.hours(8, 5);
    street.hour(13);
    CHECK(body.doing == sim::StreetDoing::Working);
    street.hours(14, 3);   // knocked off at two, dry, but it's not evening
    CHECK(body.doing == sim::StreetDoing::Idle);
    CHECK(body.dry == 66);
    street.hour(17);
    CHECK(body.doing == sim::StreetDoing::Drinking);
    CHECK(body.dry == 0);
    CHECK(tap.till == 3);
    street.hours(18, 4);
    street.hour(22);
    CHECK(body.doing == sim::StreetDoing::Abed);
    CHECK(body.where == street.houseIndex("beds"));
    CHECK(body.coin == 14 - 2 - 3 - 2 - 4);   // supper at seven off the oven too
    street.hours(23, 7);
    const std::int32_t before = street.bodies()[static_cast<std::size_t>(venn)].coin;
    const std::int32_t tilled = tap.till + street.houses()[static_cast<std::size_t>(street.houseIndex("beds"))].till;
    CHECK(tilled == 7);
    street.hour(6);   // Venn sweeps both tills and buys in the one pint that went
    CHECK(street.bodies()[static_cast<std::size_t>(venn)].coin == before + tilled - 1);
    CHECK(tap.left == 10);
    CHECK(tap.till == 0);
    CHECK(street.held() == street.ledger().minted - street.ledger().sunk);
}

TEST_CASE("no coin, no bed: a cot if there's one, then the quay") {
    sim::StreetEconomy street = small();
    for (int i = 0; i < 4; ++i) {
        street.join("sailor" + std::to_string(i), "maritime", i < 2 ? 10 : 0, "");
    }
    street.hour(22);
    CHECK(street.bodies()[0].where == street.houseIndex("beds"));
    CHECK(street.bodies()[1].where == street.houseIndex("beds"));
    CHECK(street.bodies()[2].where == street.houseIndex("cots"));
    CHECK(street.bodies()[3].doing == sim::StreetDoing::Rough);
    CHECK(street.ledger().rough == 1);
    const std::int32_t tired = street.bodies()[2].tired;
    street.join("late", "serf", 0, "");
    street.hour(23);   // in bed is in bed: nobody's put out of theirs
    CHECK(street.bodies()[2].where == street.houseIndex("cots"));
    CHECK(street.bodies()[2].tired <= tired);
    CHECK(street.bodies()[4].doing == sim::StreetDoing::Abed);
}

TEST_CASE("hunger: the pot's for whoever can't buy, a beggar begs off the richest, starving doesn't work") {
    sim::StreetEconomy street = small();
    const std::int32_t rich = street.join("rich", "trade", 40, "");
    const std::int32_t poor = street.join("poor", "serf", 0, "");
    const std::int32_t mud = street.join("mud", "wastrel", 0, "");
    street.join("bell", "serf", 6, "");
    auto& bodies = street.bodies();
    // Everybody hungry at nine: the rich buy, the poor get the pot, then it's out.
    sim::StreetEconomy s2 = street;
    s2.hour(6);
    for (int i = 0; i < 8; ++i) {
        s2.hour(7 + i);
    }
    CHECK(s2.ledger().meals >= 3);
    CHECK(s2.bodies()[static_cast<std::size_t>(poor)].belly > 0);
    (void)bodies;

    // No pot and an oven they can't pay at: the wastrel begs.
    sim::StreetEconomy s3;
    REQUIRE(s3.load(R"({"jobs": [{"id": "trade", "wage": 2, "from": 8, "to": 20},
        {"id": "wastrel", "from": 9, "to": 9, "begs": true, "bed": "rough"}],
        "houses": [{"id": "oven", "kind": "meal", "price": 2, "daily": 9}]})"));
    const std::int32_t r3 = s3.join("rich", "trade", 40, "");
    const std::int32_t m3 = s3.join("mud", "wastrel", 0, "");
    for (int day = 0; day < 3; ++day) {
        s3.hours(6, 16);
        s3.hours(22, 8);
    }
    CHECK(s3.ledger().begged > 0);
    CHECK(s3.bodies()[static_cast<std::size_t>(m3)].coin + s3.bodies()[static_cast<std::size_t>(r3)].coin +
              s3.held() - s3.bodies()[static_cast<std::size_t>(m3)].coin -
              s3.bodies()[static_cast<std::size_t>(r3)].coin ==
          s3.ledger().minted - s3.ledger().sunk);
    (void)rich;
    (void)mud;

    // A body under the starving line doesn't go to work, however hungry it isn't.
    sim::StreetEconomy s4;
    REQUIRE(s4.load(R"({"jobs": [{"id": "serf", "wage": 1, "from": 0, "to": 23}], "houses": []})"));
    const std::int32_t gaunt = s4.join("gaunt", "serf", 0, "");
    s4.hours(6, 13);   // seventy belly to eighteen, earning
    const std::int32_t earned = s4.bodies()[static_cast<std::size_t>(gaunt)].coin;
    CHECK(earned == 13);
    s4.hours(19, 3);   // to six
    CHECK(s4.bodies()[static_cast<std::size_t>(gaunt)].belly < sim::kStreetStarvingAt);
    CHECK(s4.ledger().hungry > 0);
    const std::int32_t before = s4.bodies()[static_cast<std::size_t>(gaunt)].coin;
    s4.hour(6);   // asleep through the night at home -- and a working day with nothing in him
    s4.hour(7);
    CHECK(s4.bodies()[static_cast<std::size_t>(gaunt)].coin == before);
    CHECK(s4.bodies()[static_cast<std::size_t>(gaunt)].doing == sim::StreetDoing::Hungry);
}

TEST_CASE("a broke keeper cooks less: the Mission's pot is what Maell can pay for") {
    sim::StreetEconomy street = small();
    // Maell with no alms coming in and one coin to his name, which buys him
    // nothing at the oven.
    const std::int32_t maell = street.join("maell", "hermit", 1, "maell");
    for (int i = 0; i < 4; ++i) {
        street.join("poor" + std::to_string(i), "out of work", 0, "");
    }
    // The oven's keeper's never walked in: it's open all the same, but nobody
    // here can pay at it. By two they're under thirty-five and the pot feeds
    // all four.
    street.hours(6, 9);
    const auto& pot = street.houses()[static_cast<std::size_t>(street.houseIndex("pot"))];
    CHECK(pot.left == 0);
    CHECK(street.bodies()[1].doing == sim::StreetDoing::Eating);
    street.hours(15, 15);
    street.hour(6);   // one bowl is all he can buy in, and it's gone the hour it's made
    std::int32_t fed = 0;
    for (const sim::StreetBody& b : street.bodies()) {
        fed += b.doing == sim::StreetDoing::Eating && b.where == street.houseIndex("pot") ? 1 : 0;
    }
    CHECK(fed == 1);
    CHECK(pot.left == 0);
    CHECK(street.bodies()[static_cast<std::size_t>(maell)].coin == 0);
    CHECK(street.houses()[static_cast<std::size_t>(street.houseIndex("cots"))].left == 1);
    CHECK(street.held() == street.ledger().minted - street.ledger().sunk);
}

TEST_CASE("a hand in the coat and coin across a counter keep the ledger straight") {
    sim::StreetEconomy street = small();
    const std::int32_t mark = street.join("mark", "serf", 5, "");
    CHECK(street.take(mark, 3) == 3);
    CHECK(street.take(mark, 9) == 2);
    CHECK(street.take(mark, 1) == 0);
    CHECK(street.take(-1, 1) == 0);
    street.pay(mark, 4);
    CHECK(street.bodies()[static_cast<std::size_t>(mark)].coin == 4);
    CHECK(street.ledger().sunk == 5);
    CHECK(street.held() == street.ledger().minted - street.ledger().sunk);
}

TEST_CASE("the save: round trip, and a bad image changes nothing") {
    sim::StreetEconomy street = small();
    street.join("venn", "trade", 30, "venn");
    street.join("jo", "maritime", 3, "");
    street.join("mud", "wastrel", 0, "");
    street.hours(6, 40);
    const std::vector<std::uint8_t> image = street.encode();
    sim::StreetEconomy back = small();
    REQUIRE(back.decode(image.data(), image.size()));
    CHECK(hashOf(back) == hashOf(street));
    CHECK(back.encode() == image);
    back.hours(22, 30);
    street.hours(22, 30);
    CHECK(hashOf(back) == hashOf(street));

    const std::uint64_t was = hashOf(back);
    std::vector<std::uint8_t> bad = image;
    bad.pop_back();
    CHECK_FALSE(back.decode(bad.data(), bad.size()));
    bad = image;
    bad[0] = 'X';
    CHECK_FALSE(back.decode(bad.data(), bad.size()));
    CHECK_FALSE(back.decode(nullptr, 0));
    CHECK(hashOf(back) == was);
}

TEST_CASE("the real raws, a month of a quay: the books balance every day and somebody sleeps rough") {
    const std::string text = slurp(content::contentDir() / "raws" / "economy" / "street_economy.json");
    sim::StreetEconomy street;
    REQUIRE(street.load(text));
    CHECK(street.houseIndex("gull_beds") >= 0);
    CHECK(street.houseIndex("mission_pot") >= 0);
    street.join("venn", "trade", 300, "venn");
    street.join("crumb", "shopkeeper", 40, "crumb");
    street.join("maell", "clergy", 8, "maell");
    for (int i = 0; i < 12; ++i) {
        street.join("sailor" + std::to_string(i), "maritime", 14, "");
    }
    for (int i = 0; i < 8; ++i) {
        street.join("docker" + std::to_string(i), "dockhand", 14, "");
    }
    for (int i = 0; i < 4; ++i) {
        street.join("mud" + std::to_string(i), "wastrel", 0, "");
    }
    sim::StreetEconomy twin = street;
    for (int day = 0; day < 30; ++day) {
        street.hours(6, 24);
        CHECK(street.held() == street.ledger().minted - street.ledger().sunk);
    }
    twin.hours(6, 24 * 30);
    CHECK(hashOf(twin) == hashOf(street));
    // Twelve sailors, six Gull beds and four cots.
    CHECK(street.ledger().rough >= 30);
    CHECK(street.ledger().bedsLet > 0);
    CHECK(street.ledger().ales > 0);
    CHECK(street.ledger().begged > 0);
    // Nobody's starved to the bone: the quay feeds itself, more or less.
    std::int32_t fed = 0;
    for (const sim::StreetBody& b : street.bodies()) {
        fed += b.belly > 0 ? 1 : 0;
    }
    CHECK(fed >= 20);
}
