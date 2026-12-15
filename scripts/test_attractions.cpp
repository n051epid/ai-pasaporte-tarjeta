// 景点卡牌 host check:
// c++ -std=c++20 -Wall -Wextra -Werror -Ifirmware/passport_suite/main scripts/test_attractions.cpp -o /tmp/test_attractions && /tmp/test_attractions
#include "attractions.hpp"
#include <cassert>
#include <cstdio>
using namespace passport;

int main() {
    static_assert(attractions::kMaxPois == 8 && attractions::kMaxCards == 8);
    static_assert(sizeof(attractions::View) < 2000, "View must stay small for Model::PageData");

    attractions::View v{};
    assert(v.tab == attractions::Tab::Nearby);
    assert(!strcmp(attractions::tabName(v.tab), "附近景点"));
    assert(!strcmp(attractions::tabName(attractions::Tab::Cards), "我的卡牌"));

    // setField truncates on a UTF-8 boundary and always NUL-terminates.
    attractions::setField(v.member_no, "123456789012");
    assert(!strcmp(v.member_no, "123456789012"));
    char cjk[128];
    for (unsigned i = 0; i < 40; ++i) memcpy(cjk + i * 3, "中", 3);
    cjk[120] = 0;
    attractions::Poi p{};
    attractions::setField(p.name, cjk);
    assert(strlen(p.name) < sizeof(p.name) && strlen(p.name) % 3 == 0);
    attractions::setField(p.id, "B0FFK1TESTPOI00000001");
    attractions::setField(p.city, "北京");
    p.dist_m = 1234;
    v.pois[v.poi_count++] = p;
    assert(!strcmp(v.pois[0].city, "北京") && v.pois[0].dist_m == 1234);

    attractions::Card card{};
    card.id = 42;
    card.card_no = 7;
    card.checkins = 99;
    card.checked_in = true;
    attractions::setField(card.name, "故宫博物院");
    v.cards[v.card_count++] = card;
    assert(v.cards[0].id == 42 && v.cards[0].card_no == 7 && v.cards[0].checked_in);

    attractions::resetPois(v);
    assert(v.poi_count == 0 && v.poi_index == 0);
    attractions::resetCards(v);
    assert(v.card_count == 0 && v.card_index == 0);

    puts("ATTRACTIONS_OK");
    return 0;
}
