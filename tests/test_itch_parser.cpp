#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "../src/itch_5.0_parser.hpp"

static void push_be_uint48(std::vector<uint8_t> &b, uint64_t v) {
    for (int i = 5; i >= 0; --i)
        b.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
}

static void push_be_uint64(std::vector<uint8_t> &b, uint64_t v) {
    for (int i = 7; i >= 0; --i)
        b.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
}

static void push_be_uint32(std::vector<uint8_t> &b, uint32_t v) {
    for (int i = 3; i >= 0; --i)
        b.push_back(static_cast<uint8_t>((v >> (8 * i)) & 0xFF));
}

static std::vector<uint8_t> make_message(char mtype, uint64_t ts_us,
                                         uint64_t order_ref, uint8_t side,
                                         uint32_t shares, uint32_t price) {
    std::vector<uint8_t> buf;
    buf.push_back(static_cast<uint8_t>(mtype));
    push_be_uint48(buf, ts_us);
    push_be_uint64(buf, order_ref);
    buf.push_back(side);
    push_be_uint32(buf, shares);
    push_be_uint32(buf, price);
    return buf;
}

TEST(ITCHParser, SingleAdd) {
    uint64_t ts_us = static_cast<uint64_t>(34200ULL * 1000000ULL);
    auto msg = make_message('A', ts_us, 12345ULL, 1, 100u, 1000000u);
    std::vector<uint8_t> buf = msg;
    auto events = parse_itch_bytes(buf);
    ASSERT_EQ(events.size(), 1u);
    auto &e = events[0];
    EXPECT_DOUBLE_EQ(e.time, 34200.0);
    EXPECT_EQ(e.type, 1);
    EXPECT_EQ(e.id, 12345);
    EXPECT_EQ(e.size, 100);
    EXPECT_EQ(e.price, 1000000);
    EXPECT_EQ(e.direction, 1);
}

TEST(ITCHParser, MultipleMessages) {
    uint64_t ts_us = static_cast<uint64_t>(34201ULL * 1000000ULL);
    std::vector<uint8_t> buf;
    auto m1 = make_message('A', ts_us, 1ULL, 1, 10u, 999000u);
    auto m2 = make_message('X', ts_us + 1000, 1ULL, 1, 5u, 999000u);
    auto m3 = make_message('E', ts_us + 2000, 1ULL, 1, 5u, 999000u);
    buf.insert(buf.end(), m1.begin(), m1.end());
    buf.insert(buf.end(), m2.begin(), m2.end());
    buf.insert(buf.end(), m3.begin(), m3.end());

    auto events = parse_itch_bytes(buf);
    ASSERT_EQ(events.size(), 3u);
    EXPECT_EQ(events[0].type, 1);
    EXPECT_EQ(events[1].type, 2);
    EXPECT_EQ(events[2].type, 4);
}
