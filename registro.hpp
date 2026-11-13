#ifndef REGISTRO_HPP
#define REGISTRO_HPP

#include <cstdint>

#pragma pack(push, 1)
struct Record {
    uint64_t ts_us;
    uint32_t src;
    uint32_t dst;
    uint16_t sport;
    uint16_t dport;
    uint16_t len;
    uint8_t  proto;
    uint8_t  flags;
};
#pragma pack(pop)

static_assert(sizeof(Record) == 24, "El registro debe ocupar exactamente 24 bytes");

#endif
