// 飞行雷达 host check: c++ -std=c++20 -Wall -Wextra -Werror -Ifirmware/passport_suite/main scripts/test_flight_radar.cpp -o /tmp/test_flight_radar && /tmp/test_flight_radar
#include "flight_radar.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace passport::flight;

int main() {
    // Shanghai → roughly east of Hangzhou should be ~160–180 km and bearing ~ west-ish of NE.
    const float d = distanceKm(31.2304f, 121.4737f, 30.2741f, 120.1551f);
    assert(d > 140.f && d < 200.f);
    const float brg = bearingDeg(31.2304f, 121.4737f, 30.2741f, 120.1551f);
    assert(brg > 200.f && brg < 260.f);  // SW-ish from Shanghai to Hangzhou

    Item rows[kMax]{};
    uint8_t count = 0;
    Item a{"CCA1", "A320", "4531", 10000, 800, 50, 90, Status::Enroute, false};
    Item near{"CES2", "B738", "1200", 800, 280, 20, 180, Status::Takeoff, false};
    Item closer{"CSN3", "A333", "7000", 0, 20, 5, 10, Status::Arrived, true};
    assert(!strcmp(airlineName("CES7717"), "东方航空"));
    assert(!strcmp(airlineName("CCA1234"), "中国国航"));
    insert(rows, count, a);
    insert(rows, count, near);
    insert(rows, count, closer);
    assert(count == 3);
    assert(!strcmp(rows[0].callsign, "CSN3") && rows[0].dist_km == 5);
    assert(!strcmp(rows[1].callsign, "CES2") && rows[1].dist_km == 20);
    assert(!strcmp(rows[2].callsign, "CCA1") && rows[2].dist_km == 50);

    // Overflow keeps nearer ones.
    for (unsigned i = 0; i < 20; ++i) {
        Item x{};
        snprintf(x.callsign, sizeof(x.callsign), "X%u", i);
        x.dist_km = uint16_t(100 + i);
        insert(rows, count, x);
    }
    assert(count == kMax);
    assert(rows[0].dist_km == 5);
    assert(rows[kMax - 1].dist_km < 100 + 20);

    Item groundSlow{"GND1", "B738", "", 0, 10, 1, 0, Status::Enroute, true};
    assert(classify(groundSlow) == Status::Arrived);
    Item groundFast{"TKO1", "B738", "", 0, 80, 1, 0, Status::Enroute, true};
    assert(classify(groundFast) == Status::Takeoff);
    Item climb{"CLB1", "A320", "", 1200, 200, 10, 0, Status::Enroute, false};
    assert(classify(climb) == Status::Takeoff);
    Item cruise{"CRZ1", "A320", "", 10000, 800, 40, 0, Status::Takeoff, false};
    assert(classify(cruise) == Status::Enroute);
    assert(!strcmp(statusText(Status::Takeoff), "起飞"));
    assert(!strcmp(statusText(Status::Arrived), "到达"));
    assert(!strcmp(statusText(Status::Enroute), "巡航"));

    // Stream finder must use strlen("\"ac\":[")==6; a used==7 check never matched.
    static constexpr char kAc[] = "\"ac\":[";
    static_assert(sizeof(kAc) - 1 == 6);
    const char* sample = "{\"ac\":[{\"lat\":31.2,\"lon\":121.5,\"hex\":\"abc\",\"flight\":\"TEST1 \",\"t\":\"A320\",\"gs\":100}]}";
    assert(strstr(sample, kAc) == sample + 1);

    puts("FLIGHT_RADAR_OK");
    return 0;
}
