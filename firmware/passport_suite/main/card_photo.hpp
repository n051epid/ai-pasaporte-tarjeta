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

#ifdef PASSPORT_DEVICE
static const esp_partition_t* cardMappedPart = region();
static const uint8_t* cardMapped = nullptr;
static esp_partition_mmap_handle_t cardMapping{};
static bool cardMappedOk = false;
static uint32_t cardLoadedRevision = UINT32_MAX;
static lv_image_dsc_t cardDsc{};
#endif

// 退出/取消时解除 mmap，并把描述符清空，避免 LVGL 继续持有旧像素地址。
inline void release() {
#ifdef PASSPORT_DEVICE
    if (cardMappedOk) { esp_partition_munmap(cardMapping); cardMappedOk = false; }
    cardMapped = nullptr;
    cardDsc = lv_image_dsc_t{};
    cardLoadedRevision = UINT32_MAX;
#endif
}

// UI：按 revision 变化重新映射分区，返回可直接 lv_image_set_src 的描述符。
// 写入期间或尚无有效数据时返回 nullptr。
inline const lv_image_dsc_t* image() {
#ifdef PASSPORT_DEVICE
    const auto current = revision.load();
    if (current != cardLoadedRevision || !cardMappedOk) {
        if (cardMappedOk) { esp_partition_munmap(cardMapping); cardMappedOk = false; cardMapped = nullptr; }
        cardLoadedRevision = current;
        if (!busy.load() && cardMappedPart &&
            esp_partition_mmap(cardMappedPart, 0, kImageBytes, ESP_PARTITION_MMAP_DATA,
                               reinterpret_cast<const void**>(&cardMapped), &cardMapping) == ESP_OK) {
            cardMappedOk = true;
            cardDsc.header.magic = LV_IMAGE_HEADER_MAGIC;
            cardDsc.header.cf = LV_COLOR_FORMAT_RGB565;
            cardDsc.header.flags = 0;
            cardDsc.header.w = kW;
            cardDsc.header.h = kH;
            cardDsc.header.stride = kW * 2;
            cardDsc.header.reserved_2 = 0;
            cardDsc.data = cardMapped;
            cardDsc.data_size = kImageBytes;
        }
    }
    return cardMappedOk ? &cardDsc : nullptr;
#else
    return nullptr;
#endif
}

}  // namespace card_photo
}  // namespace passport
