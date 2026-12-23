// Where a site's field is. Up to c0b48cb517ec every field sits in the site itself, so its place is one offset.
// 778e4f870e24 moved the account, the station's order, the rain and the mission's records into objects of their own,
// with a pointer to each in the site: Via(pointer's offset, field's offset) keeps both in the same 32 bits.
#pragma once
#include <cstdint>
#include <cstdio>
namespace site_field {
constexpr std::uint32_t kVia = 0x80000000u;
// pointer: a multiple of 8 below 0x40000; field: below 0x2000
constexpr std::uint32_t Via(std::uint32_t pointer, std::uint32_t field) { return kVia | (pointer / 8) << 13 | field; }
constexpr std::uint32_t Pointer(std::uint32_t f) { return (f & ~kVia) >> 13 << 3; }
constexpr std::uint32_t Field(std::uint32_t f) { return f & 0x1FFF; }
// the field's address, 0 while its object is not there. Reads the site: call it inside __try
inline std::uintptr_t Where(std::uintptr_t site, std::uint32_t f) {
    if (!(f & kVia)) return site + f;
    const std::uintptr_t p = *(const std::uintptr_t*)(site + Pointer(f));
    return p < 0x10000 || p > 0x7FFFFFFF0000ull || p % 8 ? 0 : p + Field(f);
}
// for the log: 0x145D0, or 0xE058->0x68
struct Text {
    char s[32];
    explicit Text(std::uint32_t f) {
        if (f & kVia) snprintf(s, sizeof s, "0x%X->0x%X", Pointer(f), Field(f)); else snprintf(s, sizeof s, "0x%X", f);
    }
};
static_assert(Pointer(Via(0x3FFF8, 0x1FFF)) == 0x3FFF8 && Field(Via(0x3FFF8, 0x1FFF)) == 0x1FFF);
}
