#pragma once
// 打卡成功后胸牌全屏显示的纪念卡缩略图。
//
// 数据由 native 任务（HTTPS 下载）写入，UI 任务读取显示，二者同进程不同任务，
// 因此用一块静态缓冲 + 原子状态传递，避免走 JSON（二进制不适合）或堆（ESP32-C3
// 无 PSRAM，堆紧张）。缓冲是全局静态的，不占堆、不产生碎片。
//
// 图片是 LVGL 9 的 I4 索引色内存图像：12B header + 16×4B 调色板 + 120×160/2 索引，
// 共 9676B。LVGL 的 bin decoder 对 LV_IMAGE_SRC_VARIABLE 直接把 data 前 64B 当调色板，
// 其后当 4bit 索引，无需解码器（LV_USE_PNG/JPEG 均为 0）。
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include "lvgl.h"

namespace passport {
namespace card_photo {

constexpr int kW = 120, kH = 160;
constexpr size_t kPaletteBytes = 16 * 4;             // 16 个 lv_color32_t
constexpr size_t kIndexBytes = (kW / 2) * kH;        // 9600
constexpr size_t kDataBytes = kPaletteBytes + kIndexBytes;
constexpr size_t kTotalBytes = 12 + kDataBytes;      // 9676

// 状态：0 空闲；1 native 已写好待显示；2 UI 正在全屏显示。
enum class State : uint8_t { Idle = 0, Pending = 1, Showing = 2 };
inline std::atomic<uint8_t> state{static_cast<uint8_t>(State::Idle)};

// LVGL 图片描述符 + 数据缓冲，静态分配。
inline lv_image_dsc_t dsc{};
inline uint8_t data[kDataBytes]{};

// 校验一段下载的二进制是否是预期的 I4 图，并拷进静态缓冲。
// 返回 true 且置 state=Pending 表示可以从 UI 显示。
inline bool accept(const uint8_t* src, size_t len) {
    if (!src || len != kTotalBytes) return false;
    const uint8_t magic = src[0];
    const uint8_t cf = src[1];
    const uint16_t w = static_cast<uint16_t>(src[3] | (src[4] << 8));
    const uint16_t h = static_cast<uint16_t>(src[5] | (src[6] << 8));
    const uint16_t stride = static_cast<uint16_t>(src[7] | (src[8] << 8));
    if (magic != 0x19 || cf != 0x09 || w != kW || h != kH || stride != kW / 2) return false;
    // 防止显示期间被 native 覆盖：只有在 Idle 时接收。
    uint8_t expected = static_cast<uint8_t>(State::Idle);
    if (!state.compare_exchange_strong(expected, static_cast<uint8_t>(State::Pending))) return false;
    memcpy(data, src + 12, kDataBytes);

    dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc.header.cf = LV_COLOR_FORMAT_I4;
    dsc.header.flags = 0;
    dsc.header.w = kW;
    dsc.header.h = kH;
    dsc.header.stride = kW / 2;
    dsc.header.reserved_2 = 0;
    dsc.data = data;
    dsc.data_size = kDataBytes;
    return true;
}

// UI: 取出待显示的图片。返回 true 表示有新的 pending（调用方应显示并标记 showing）。
inline bool takePending() {
    uint8_t expected = static_cast<uint8_t>(State::Pending);
    return state.compare_exchange_strong(expected, static_cast<uint8_t>(State::Showing));
}

// 任意键关闭：从 Showing 回到 Idle。
inline bool dismiss() {
    uint8_t expected = static_cast<uint8_t>(State::Showing);
    return state.compare_exchange_strong(expected, static_cast<uint8_t>(State::Idle));
}

inline void cancelPending() {
    uint8_t expected = static_cast<uint8_t>(State::Pending);
    state.compare_exchange_strong(expected, static_cast<uint8_t>(State::Idle));
}

inline bool showing() { return state.load() == static_cast<uint8_t>(State::Showing); }

}  // namespace card_photo
}  // namespace passport
