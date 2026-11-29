#pragma once

#include <cstddef>
#include <cstdint>

// LVGL's decoded ARGB8888 buffer stores bytes in BGRA order. Convert to
// RGB565A8 (RGB565 color plane followed by a one-byte alpha plane) so the
// emoji keeps transparency and can sit on light/warm/dark themes alike.
// The source may have row padding; the destination is tightly packed and the
// color plane uses width*2 as stride, matching LVGL's RGB565A8 layout.
inline void BgraToRgb565A8(const uint8_t* source, size_t source_stride,
                           size_t width, size_t height, uint8_t* destination) {
    uint8_t* alpha_plane = destination + width * 2 * height;
    for (size_t y = 0; y < height; ++y) {
        const uint8_t* row = source + y * source_stride;
        uint8_t* color_row = destination + y * width * 2;
        for (size_t x = 0; x < width; ++x) {
            const uint8_t* pixel = row + x * 4;
            // BGRA source; keep straight (non-premultiplied) color and alpha.
            const uint16_t rgb565 = static_cast<uint16_t>(
                ((pixel[2] >> 3) << 11) | ((pixel[1] >> 2) << 5) | (pixel[0] >> 3));
            color_row[x * 2] = static_cast<uint8_t>(rgb565);
            color_row[x * 2 + 1] = static_cast<uint8_t>(rgb565 >> 8);
            alpha_plane[y * width + x] = pixel[3];
        }
    }
}

// Legacy helper retained for callers that explicitly want an opaque black
// background. Emoji rendering should use BgraToRgb565A8 instead.
inline void BgraOnBlackToRgb565(const uint8_t* source, size_t source_stride,
                              size_t width, size_t height, uint8_t* destination) {
    for (size_t y = 0; y < height; ++y) {
        const uint8_t* row = source + y * source_stride;
        for (size_t x = 0; x < width; ++x) {
            const uint8_t* pixel = row + x * 4;
            const uint32_t alpha = pixel[3];
            const uint32_t red = (pixel[2] * alpha + 127) / 255;
            const uint32_t green = (pixel[1] * alpha + 127) / 255;
            const uint32_t blue = (pixel[0] * alpha + 127) / 255;
            const uint16_t rgb565 = static_cast<uint16_t>(
                ((red >> 3) << 11) | ((green >> 2) << 5) | (blue >> 3));
            *destination++ = static_cast<uint8_t>(rgb565);
            *destination++ = static_cast<uint8_t>(rgb565 >> 8);
        }
    }
}
