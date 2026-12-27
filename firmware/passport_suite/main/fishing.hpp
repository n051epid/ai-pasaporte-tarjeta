#pragma once
// 赛博钓鱼 · 固件侧数据模型（照 attractions.hpp 范式，独立自包含）。
//
// 设计约束（与工程一致）：
//   * View 会放进 Model::PageData union，Model 必须 <= 10 KiB，所以这里一切用定长数组/定长字符串；
//   * 屏幕 240×320，列表只留最近若干条，后端已排好序并截断；
//   * 字段命名/类型与后端 /api/fishing 响应一一对应（见 api-design.html v1.1 + 海域资料库扩展）。
#include <cstdint>
#include <cstring>

namespace passport {
namespace fishing {

// 屏幕一屏只列 7 行；Model 的 10 KiB 预算也要求这里收紧（接入 suite 时实测 6/6/3/4 可过静态断言）。
constexpr unsigned kMaxPonds = 6;    // 附近鱼塘可钓目标
constexpr unsigned kMaxFish  = 6;    // 我的鱼塘展示条数
constexpr unsigned kMaxBands = 3;    // 海域水深带
constexpr unsigned kMaxBandFish = 4; // 每个水层展示鱼种

// 一条鱼（我的鱼塘 / 抛竿结果）
struct Fish {
    uint32_t id{};                    // 鱼 id，查科普用
    char species[24]{};               // fg_species.key
    char rarity[12]{};                // common|rare|epic|legend（保留原串）
    char place[40]{};                 // 来源地 "舟山渔场 · 300km 外"
};

// 附近一个可钓鱼塘
struct Pond {
    char mac[16]{};                   // 展示身份（无冒号大写 MAC）
    char nickname[24]{};
    uint32_t dist_m{};
    uint8_t fish_count{};
};

// 某水层的一种鱼（海域资料库）
struct SeaFish {
    char name[24]{};
    char rarity[12]{};
};

struct DepthBand {
    char name[28]{};                  // "浅层 20–60m"
    SeaFish fish[kMaxBandFish]{};
    uint8_t fish_count{};
};

// 鱼类科普卡片（对应 /encyclopedia 与 cast/pond 里的 science）
struct ScienceCard {
    char class_name[24]{};            // 纲
    char order_name[24]{};            // 目
    char family_name[24]{};           // 科
    char scientific_name[32]{};       // 学名
    char distribution[80]{};          // 分布
    uint16_t depth_min{}, depth_max{};
    char depth_band[24]{};            // 水深带中文
    char diet[48]{};                  // 食性
    char identification[80]{};        // 识别特征
    char thumb_path[32]{};            // 48×48 极小缩略图路径
};

// 抛竿结果
struct CastResult {
    char result[8]{};                 // hit|miss|blocked（最长 7 字节+结束符）
    char radius_tier[8]{};            // normal|far|ultra|drift（最长 6 字节+结束符）
    uint8_t energy_left{};
    bool was_lucky{};
    uint32_t wait_ms{};               // 服务端下发的"咬钩等待"时长(ms)，uint32 承载 30 分钟=1_800_000ms
    uint32_t cast_id_hash{};          // client_cast_id 的短哈希：/me 恢复时确认是同一竿，不是上一竿残留
    char species[24]{};
    char rarity[12]{};
    char place[40]{};
    ScienceCard science{};
};

enum class Tab : uint8_t { Pond, Nearby, Sea, Science };

// 页面状态（放进 Model::PageData union，控制体积）
struct View {
    Tab tab{Tab::Pond};
    char device_id[16]{};
    uint8_t energy{}, energy_max{3}, tickets{}, casts_to_lucky{};

    Fish fish[kMaxFish]{};
    uint8_t fish_count{}, fish_index{};

    Pond ponds[kMaxPonds]{};
    uint8_t pond_count{}, pond_index{};

    char area_name[28]{};             // 最近海域中文名
    char sea_name[16]{};              // 所属海
    uint32_t area_km{};               // 距海域中心距离
    DepthBand bands[kMaxBands]{};
    uint8_t band_count{}, band_index{};

    ScienceCard science{};
    CastResult last_cast{};
    bool has_cast{};

    // 咬钩等待: cast 请求返回后先进入等待态，倒计时结束后才揭示结果并响铃。
    // wait_deadline_us 是 esp_timer 的绝对截止时刻；倒计时按真实时间算，不按 tick 次数（主循环远快于 1Hz）。
    // wait_left_ms 每 tick 由 deadline 现算；为 0 且 waiting 时结果才可见。
    bool cast_waiting{};
    uint32_t wait_left_ms{};          // uint32: 30 分钟等待 > 65535ms
    // 总长复用 last_cast.wait_ms，不另存 wait_total_ms（省 4B，Model 卡在 10KiB 边缘）。
    uint64_t wait_deadline_us{};
    // 等待可恢复: /me 的 pending_cast 带回的剩余毫秒直接写进 wait_left_ms 作中转，
    // native 发 rw 时读它；不再单列 resume_wait_ms 字段（省 4B，Model 卡在 10KiB 边缘）。
    // 鱼塘防护告警: 有人往我布了防的塘里抛竿时 +1，固件响铃并在鱼塘页显示角标。
    uint8_t alerts_unread{};
    char last_actor[16]{};            // 最近一次来抛竿的设备 ID
    bool last_alert_blocked{};        // 防护是否把这一竿挡下
    char last_alert_hm[6]{};          // "HH:MM" 摘要
    // 上钩逃离: 服务端结算后的提醒（鱼已收竿 / 鱼挣脱跑了）。文案由后端生成，固件只显示。
    // kind: 0=无 1=收竿成功 2=鱼跑了；id 用于去重响铃，新抛竿会清空 kind。
    uint32_t hook_notice_id{};
    uint8_t hook_notice_kind{};
    char hook_notice[52]{};   // 约 17 个汉字；后端文案已压到 45 字节内，10KiB Model 预算所限
};

inline const char* tabName(Tab t) {
    switch (t) {
        case Tab::Nearby: return "附近鱼塘";
        case Tab::Sea:    return "海域图鉴";
        case Tab::Science:return "鱼类百科";
        default:          return "我的鱼塘";
    }
}

inline void resetFish(View& v)   { v.fish_count = 0; v.fish_index = 0; }
inline void resetPonds(View& v)  { v.pond_count = 0; v.pond_index = 0; }
inline void resetBands(View& v)  { v.band_count = 0; v.band_index = 0; }

// 稀有度序号（用于配色/图标）
inline uint8_t rarityIndex(const char* r) {
    if (!r) return 0;
    if (!strcmp(r, "rare"))   return 1;
    if (!strcmp(r, "epic"))   return 2;
    if (!strcmp(r, "legend")) return 3;
    return 0;
}

// 安全写入定长字段（按 UTF-8 边界截断），照 attractions::setField
template <size_t N>
inline void setField(char (&to)[N], const char* from) {
    if (!from) { to[0] = 0; return; }
    size_t n = strlen(from);
    if (n >= N) n = N - 1;
    while (n && (static_cast<unsigned char>(from[n]) & 0xc0) == 0x80) --n;
    memcpy(to, from, n);
    to[n] = 0;
}

}  // namespace fishing
}  // namespace passport
