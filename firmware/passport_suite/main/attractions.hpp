#pragma once
#include <cstdint>
#include <cstring>

namespace passport {
namespace attractions {

// 固件屏幕小，列表只留最近/最近的若干条；后端已经按距离/时间排好并截断。
// Keep this View small: it sits in Model::PageData union and Model must stay <= 10 KiB.
constexpr unsigned kMaxPois = 8;
constexpr unsigned kMaxCards = 8;

// 一条景点（来自 /nearby 或 /search）。
struct Poi {
    char id[24]{};      // 高德 POI id，生成卡片时用
    char name[28]{};    // 景区名
    char city[16]{};    // 城市
    char address[40]{};
    uint16_t dist_m{};  // 距离（米），0 表示未知
};

// 一张已收藏的纪念卡（来自 /cards）。
struct Card {
    uint32_t id{};       // 卡片 id，打卡用
    char poi_id[24]{};
    char name[28]{};
    char city[16]{};
    char address[40]{};
    uint32_t card_no{};  // 景区内收藏序号（6 位）
    uint16_t checkins{}; // 该景区全站打卡人数
    bool checked_in{};
};

enum class Tab : uint8_t { Nearby, Cards };

struct View {
    Tab tab{Tab::Nearby};
    char member_no[16]{};
    char device_id[13]{};   // 本机 WiFi MAC，无冒号大写 12 位（对外展示的硬件身份）
    Poi pois[kMaxPois]{};
    uint8_t poi_count{};
    Card cards[kMaxCards]{};
    uint8_t card_count{};
    uint8_t poi_index{};   // 当前选中的景点
    uint8_t card_index{};  // 当前选中的卡片
};

// 详情区一行标题 + 若干信息，供 UI 直接取用。
inline const char* tabName(Tab tab) {
    return tab == Tab::Cards ? "我的卡牌" : "附近景点";
}

inline void resetPois(View& v) {
    v.poi_count = 0;
    v.poi_index = 0;
}

inline void resetCards(View& v) {
    v.card_count = 0;
    v.card_index = 0;
}

// 把后端返回的字符串安全拷进定长字段（按 UTF-8 边界截断）。
template <size_t N>
inline void setField(char (&to)[N], const char* from) {
    if (!from) { to[0] = 0; return; }
    size_t n = strlen(from);
    if (n >= N) n = N - 1;
    while (n && (static_cast<unsigned char>(from[n]) & 0xc0) == 0x80) --n;
    memcpy(to, from, n);
    to[n] = 0;
}

}  // namespace attractions
}  // namespace passport
