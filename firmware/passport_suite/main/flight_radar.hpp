#pragma once
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace passport {
namespace flight {

constexpr unsigned kMax = 12;
constexpr float kEarthKm = 6371.0088f;

enum class Status : uint8_t { Takeoff, Enroute, Arrived };

struct Item {
    char callsign[10]{};
    char type[8]{};
    char squawk[5]{};  // Mode A, e.g. "4531"
    uint16_t alt_m{};  // 0 when unknown / on ground
    uint16_t speed_kmh{};
    uint16_t dist_km{};
    uint16_t bearing{};
    Status status{Status::Enroute};
    bool ground{};
};

// Common Chinese / regional airline prefixes from the callsign (ICAO telephony).
inline const char* airlineName(const char* callsign) {
    if (!callsign || strlen(callsign) < 2) return "";
    struct Row { const char* code; const char* name; };
    static constexpr Row kRows[]{
        {"CCA", "中国国航"}, {"CES", "东方航空"}, {"CSN", "南方航空"}, {"CHH", "海南航空"},
        {"CXA", "厦门航空"}, {"CDG", "山东航空"}, {"CQH", "春秋航空"}, {"CBJ", "首都航空"},
        {"CSC", "四川航空"}, {"CKK", "中国货运"}, {"CAO", "中国货运"}, {"CJK", "金鹏航空"},
        {"CSH", "上海航空"}, {"CDC", "中国联合"}, {"CUA", "中国联合"}, {"CGZ", "多彩贵州"},
        {"CGN", "长龙航空"}, {"LKE", "祥鹏航空"}, {"EPA", "东海航空"}, {"JYH", "九元航空"},
        {"UEA", "成都航空"}, {"GCR", "天津航空"}, {"HBH", "河北航空"}, {"OTC", "山东航空"},
        {"UAL", "美联航"}, {"AAL", "美国航空"}, {"DAL", "达美航空"}, {"CPA", "国泰航空"},
        {"ANA", "全日空"}, {"JAL", "日航"}, {"KAL", "大韩航空"},
        {"AAR", "韩亚航空"}, {"SIA", "新航"}, {"THA", "泰国航空"}, {"QFA", "澳洲航空"},
        {"BAW", "英航"}, {"AFR", "法航"}, {"DLH", "汉莎"}, {"UAE", "阿联酋航"},
        {"QTR", "卡航"}, {"ETD", "阿提哈德"}, {"HVN", "越南航"}, {"MAS", "马航"},
    };
    for (const auto& r : kRows) {
        const size_t n = strlen(r.code);
        if (!strncmp(callsign, r.code, n) && (callsign[n] == 0 || (callsign[n] >= '0' && callsign[n] <= '9')))
            return r.name;
    }
    return "";
}

struct View {
    char center[24]{};
    Item rows[kMax]{};
    uint8_t count{};
};

inline float deg2rad(float d) { return d * (3.14159265f / 180.f); }
inline float norm360(float d) {
    while (d < 0) d += 360.f;
    while (d >= 360.f) d -= 360.f;
    return d;
}

inline float distanceKm(float lat1, float lon1, float lat2, float lon2) {
    const float dlat = deg2rad(lat2 - lat1), dlon = deg2rad(lon2 - lon1);
    const float a = std::sin(dlat / 2) * std::sin(dlat / 2) +
                    std::cos(deg2rad(lat1)) * std::cos(deg2rad(lat2)) *
                        std::sin(dlon / 2) * std::sin(dlon / 2);
    return kEarthKm * 2.f * std::atan2(std::sqrt(a), std::sqrt(1.f - a));
}

inline float bearingDeg(float lat1, float lon1, float lat2, float lon2) {
    const float phi1 = deg2rad(lat1), phi2 = deg2rad(lat2), lambda = deg2rad(lon2 - lon1);
    const float y = std::sin(lambda) * std::cos(phi2);
    const float x = std::cos(phi1) * std::sin(phi2) - std::sin(phi1) * std::cos(phi2) * std::cos(lambda);
    return norm360(std::atan2(y, x) * 180.f / 3.14159265f);
}

inline Status classify(const Item& f) {
    if (f.ground) return f.speed_kmh > 50 ? Status::Takeoff : Status::Arrived;
    if (f.alt_m && f.alt_m < 2500 && f.speed_kmh > 80) return Status::Takeoff;
    return Status::Enroute;
}

inline const char* statusText(Status s) {
    switch (s) {
    case Status::Takeoff: return "起飞";
    case Status::Arrived: return "到达";
    default: return "巡航";
    }
}

inline void insert(Item* rows, uint8_t& count, const Item& candidate) {
    size_t pos = count;
    for (uint8_t i = 0; i < count; ++i) {
        if (candidate.dist_km < rows[i].dist_km) {
            pos = i;
            break;
        }
    }
    if (pos >= kMax) return;
    if (count < kMax) ++count;
    for (size_t i = count - 1; i > pos; --i) rows[i] = rows[i - 1];
    rows[pos] = candidate;
}

}  // namespace flight
}  // namespace passport
