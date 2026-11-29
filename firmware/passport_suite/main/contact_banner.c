#include "contact_banner.h"

enum { kContactBannerW = 216, kContactBannerH = 88, kContactBannerBytes = kContactBannerW * kContactBannerH * 2 };

extern const uint8_t _binary_contact_banner_rgb565_start[] asm("_binary_contact_banner_rgb565_start");
extern const uint8_t _binary_contact_banner_rgb565_end[] asm("_binary_contact_banner_rgb565_end");

/* Keep the end symbol so the embedded blob is not truncated by the linker. */
const uint8_t* const contact_banner_rgb565_end = _binary_contact_banner_rgb565_end;

const lv_image_dsc_t contact_banner_img = {
    .header = {
        .magic = LV_IMAGE_HEADER_MAGIC,
        .cf = LV_COLOR_FORMAT_RGB565,
        .flags = 0,
        .w = kContactBannerW,
        .h = kContactBannerH,
        .stride = kContactBannerW * 2,
        .reserved_2 = 0,
    },
    .data_size = kContactBannerBytes,
    .data = _binary_contact_banner_rgb565_start,
};
