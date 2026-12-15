#pragma once
// 打卡成功后胸牌全屏显示的纪念卡，格式与身份牌照片完全一致：
// 240×320 RGB565 原始像素，写入 Flash 独立分区后 mmap，lv_image_dsc_t 零解码显示。
//
// 为什么不再用 I4 缩略图：I4 索引色在 LVGL variable-src 路径下调色板/缩放处理脆弱，
// 实测打卡后不出图；而 RGB565 + 分区 mmap 正是身份牌照片走通的路径，1:1 全屏、零堆占用。
//
// 数据流（跨 native 下载任务与 UI 任务，同进程）：
//   native: writeBegin -> writeChunk*(HTTP sink) -> writeFinish(++revision, state=Pending)
//   UI:     takePending -> image()(按 revision 变化 mmap) -> 全屏显示 -> dismiss(任意键)
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "lvgl.h"

#ifdef PASSPORT_DEVICE
#include "esp_partition.h"
#endif

namespace passport {
namespace card_photo {

constexpr int kW = 240, kH = 320;
constexpr uint32_t kImageBytes = kW * kH * 2;   // 153600
// Flash 未分配区：identity 0x630000/0x40000, model 0x670000/0x40000,
// memo 0x6B0000/0x20000, 本纪念卡从 0x6D0000 起，0x30000(192KB) 足够放 150KB 图。
constexpr uint32_t kPartAt = 0x6D0000, kPartBytes = 0x30000;

// 状态机：0 空闲；1 已写好待显示；2 UI 全屏显示中。
enum class State : uint8_t { Idle = 0, Pending = 1, Showing = 2 };
inline std::atomic<uint8_t> state{static_cast<uint8_t>(State::Idle)};
inline std::atomic<uint32_t> revision{0};   // 每次写入前后自增，UI 据此 munmap/remap
inline std::atomic<bool> busy{false};       // 写入期间 UI 不映射

// 解除 Flash 映射：任意键退出/切页后释放 mmap，下一张图会重新映射。
inline void release();

// 流式写入游标：HTTP chunk 长度不定，esp_partition_write 要求 4 字节对齐。
struct Writer {
    uint32_t offset{0};       // 已写入分区的字节数（4 对齐）
    uint8_t carry[4]{};
    uint8_t carryLen{0};
    bool overflow{false};
};

#ifdef PASSPORT_DEVICE
inline const esp_partition_t* region() {
    static const esp_partition_t* part = [] {
        const esp_partition_t* found = nullptr;
        return esp_partition_register_external(nullptr, kPartAt, kPartBytes, "cardphoto",
                   ESP_PARTITION_TYPE_DATA, static_cast<esp_partition_subtype_t>(0x41), &found) == ESP_OK
                   ? found : nullptr;
    }();
    return part && part->size >= kImageBytes ? part : nullptr;
}
#endif

// native 任务：开始写入（先让 UI 丢弃旧映射，再擦除分区）。
inline bool writeBegin() {
    if (busy.exchange(true)) return false;
    ++revision;                                   // UI 下次 image() 会解映射并重新映射
    state.store(static_cast<uint8_t>(State::Idle));
#ifdef PASSPORT_DEVICE
    const auto* part = region();
    if (!part || esp_partition_erase_range(part, 0, kPartBytes) != ESP_OK) {
        busy = false; ++revision; return false;
    }
#endif
    return true;
}

// native 任务：写入一块（sink 回调里调用），内部处理 4 字节对齐。
inline bool writeChunk(Writer& w, const void* data, size_t len) {
    if (w.overflow || !data) return !w.overflow;
    const uint8_t* p = static_cast<const uint8_t*>(data);
    if (w.offset + w.carryLen + len > kImageBytes) { w.overflow = true; return false; }
#ifdef PASSPORT_DEVICE
    const auto* part = region();
    if (!part) { w.overflow = true; return false; }
    while (w.carryLen) {
        w.carry[w.carryLen++] = *p++; --len;
        if (w.carryLen == 4) {
            if (esp_partition_write(part, w.offset, w.carry, 4) != ESP_OK) { w.overflow = true; return false; }
            w.offset += 4; w.carryLen = 0;
        }
        if (!len) break;
    }
    const size_t bulk = len & ~size_t(3);
    if (bulk) {
        if (esp_partition_write(part, w.offset, p, bulk) != ESP_OK) { w.overflow = true; return false; }
        w.offset += static_cast<uint32_t>(bulk); p += bulk; len -= bulk;
    }
    while (len) { w.carry[w.carryLen++] = *p++; --len; }
#else
    w.offset += static_cast<uint32_t>(len);
#endif
    return true;
}

// native 任务：收尾校验，发布新图（Pending）。
inline bool writeFinish(Writer& w) {
#ifdef PASSPORT_DEVICE
    if (!w.overflow && w.carryLen) {
        const auto* part = region();
        uint8_t tail[4]{};
        memcpy(tail, w.carry, w.carryLen);
        if (!part || esp_partition_write(part, w.offset, tail, 4) != ESP_OK) w.overflow = true;
        else w.offset += 4;
    }
#endif
    const bool ok = !w.overflow && w.offset == kImageBytes;
    busy = false;
    ++revision;
    if (ok) state.store(static_cast<uint8_t>(State::Pending));
    return ok;
}

// UI：取出待显示的图（Pending -> Showing）。
inline bool takePending() {
    uint8_t expected = static_cast<uint8_t>(State::Pending);
    return state.compare_exchange_strong(expected, static_cast<uint8_t>(State::Showing));
}

// 任意键关闭：Showing -> Idle，并解除映射（用户要求退出后清掉这张图）。
inline bool dismiss() {
    uint8_t expected = static_cast<uint8_t>(State::Showing);
    const bool done = state.compare_exchange_strong(expected, static_cast<uint8_t>(State::Idle));
    if (done) release();
    return done;
}

inline void cancelPending() {
    uint8_t expected = static_cast<uint8_t>(State::Pending);
    if (state.compare_exchange_strong(expected, static_cast<uint8_t>(State::Idle))) release();
}

inline bool showing() { return state.load() == static_cast<uint8_t>(State::Showing); }
inline bool writing() { return busy.load(); }

// 映射状态必须是函数内 static（首次调用才初始化），绝不能是文件作用域全局对象：
// region() 内部会调用 esp_partition_register_external，而 C++ 全局构造发生在 app_main 之前，
// 分区子系统此时尚未就绪，在那里注册分区会把 app 卡死在启动阶段（表现为主页/应用列表全无）。
// 用一个函数内静态的聚合体承载全部映射状态，既延迟初始化又让 release()/image() 共享同一份。
#ifdef PASSPORT_DEVICE
struct MappingState {
    const esp_partition_t* part;
    const uint8_t* mapped{nullptr};
    esp_partition_mmap_handle_t mapping{};
    bool mappedOk{false};
    uint32_t loadedRevision{UINT32_MAX};
    lv_image_dsc_t dsc{};
    // region() 放到构造函数里，随 mapping() 首次调用才执行；app_main 之前绝不触碰分区 API。
    MappingState() : part(region()), mapped(nullptr), mapping{}, mappedOk(false),
                     loadedRevision(UINT32_MAX), dsc{} {}
};
inline MappingState& mapping() {
    static MappingState s;   // 首次调用（UI 首次取图/按键）时才构造，此时系统已完全启动
    return s;
}
#endif

// 退出/取消时解除 mmap，并把描述符清空，避免 LVGL 继续持有旧像素地址。
inline void release() {
#ifdef PASSPORT_DEVICE
    auto& s = mapping();
    if (s.mappedOk) { esp_partition_munmap(s.mapping); s.mappedOk = false; }
    s.mapped = nullptr;
    s.dsc = lv_image_dsc_t{};
    s.loadedRevision = UINT32_MAX;
#endif
}

// UI：按 revision 变化重新映射分区，返回可直接 lv_image_set_src 的描述符。
// 写入期间或尚无有效数据时返回 nullptr。
inline const lv_image_dsc_t* image() {
#ifdef PASSPORT_DEVICE
    auto& s = mapping();
    const auto current = revision.load();
    if (current != s.loadedRevision || !s.mappedOk) {
        if (s.mappedOk) { esp_partition_munmap(s.mapping); s.mappedOk = false; s.mapped = nullptr; }
        s.loadedRevision = current;
        if (!busy.load() && s.part &&
            esp_partition_mmap(s.part, 0, kImageBytes, ESP_PARTITION_MMAP_DATA,
                               reinterpret_cast<const void**>(&s.mapped), &s.mapping) == ESP_OK) {
            s.mappedOk = true;
            s.dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            s.dsc.header.cf = LV_COLOR_FORMAT_RGB565;
            s.dsc.header.flags = 0;
            s.dsc.header.w = kW;
            s.dsc.header.h = kH;
            s.dsc.header.stride = kW * 2;
            s.dsc.header.reserved_2 = 0;
            s.dsc.data = s.mapped;
            s.dsc.data_size = kImageBytes;
        }
    }
    return s.mappedOk ? &s.dsc : nullptr;
#else
    return nullptr;
#endif
}

}  // namespace card_photo
}  // namespace passport
