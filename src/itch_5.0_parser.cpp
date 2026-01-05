// (empty)
#include "itch_5.0_parser.hpp"

#include <cstddef>
#include <cstring>

static uint64_t read_be_uint64(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v = (v << 8) | p[i];
    return v;
}

static uint32_t read_be_uint32(const uint8_t *p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v = (v << 8) | p[i];
    return v;
}

static uint64_t read_be_uint48(const uint8_t *p) {
    uint64_t v = 0;
    for (int i = 0; i < 6; ++i) v = (v << 8) | p[i];
    return v;
}

std::vector<Event> parse_itch_bytes(const std::vector<uint8_t> &buf) {
    std::vector<Event> out;
    const size_t MSG_LEN = 24;  // 1 + 6 + 8 + 1 + 4 + 4
    size_t i = 0;
    while (i + MSG_LEN <= buf.size()) {
        const uint8_t *p = buf.data() + i;
        char mtype = static_cast<char>(p[0]);
        const uint8_t *body = p + 1;

        uint64_t ts_us = read_be_uint48(body);          // 6 bytes
        uint64_t order_ref = read_be_uint64(body + 6);  // 8 bytes
        uint8_t side = *(body + 14);                    // 1 byte
        uint32_t shares = read_be_uint32(body + 15);
        uint32_t price = read_be_uint32(body + 19);

        Event e;
        e.time = static_cast<double>(ts_us) / 1e6;  // seconds
        e.id = static_cast<long long>(order_ref);
        e.size = static_cast<long long>(shares);
        e.price = static_cast<long long>(price);
        e.direction = (side == 1 ? 1 : -1);

        switch (mtype) {
            case 'A':
                e.type = 1;
                break;  // add
            case 'X':
                e.type = 2;
                break;  // cancel
            case 'D':
                e.type = 3;
                break;  // delete
            case 'E':
                e.type = 4;
                break;  // exec
            case 'M':
                e.type = 5;
                break;  // misc
            default:
                e.type = 0;
                break;
        }

        out.push_back(e);
        i += MSG_LEN;
    }
    return out;
}
