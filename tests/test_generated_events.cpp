#include <gtest/gtest.h>

#include <iostream>

#include "../src/generate_events.hpp"
#include "../src/order_books/order_book_v1.hpp"
#include "../src/order_books/order_book_v2.hpp"
#include "../src/order_books/order_book_v3.hpp"
#include "test_helpers.hpp"

template <typename T>
class GenerateEventsTest : public ::testing::Test {};

using Implementations =
    ::testing::Types<OrderBook_v1, OrderBook_v2, OrderBook_v3>;
TYPED_TEST_SUITE(GenerateEventsTest, Implementations);

template <typename T>
class GenerateEventsEdgeCaseTest : public ::testing::Test {};
TYPED_TEST_SUITE(GenerateEventsEdgeCaseTest, Implementations);

TYPED_TEST(GenerateEventsTest, MatchesV1Reference) {
    const long long N = 10'000;
    const unsigned SEED = 123'456;

    auto events = generate_events(N, SEED);

    // Reference built with explicit v1 implementation
    OrderBook_v1 ref_ob;
    for (const auto &e : events)
        ref_ob.process_event(e.time, e.type, e.id, e.size, e.price,
                             e.direction);
    auto ref_snap = ref_ob.get_snapshot();

    // Test the current TypeParam implementation
    TypeParam ob;
    for (const auto &e : events)
        ob.process_event(e.time, e.type, e.id, e.size, e.price, e.direction);
    auto snap = ob.get_snapshot();

    check_snapshots(ref_snap, snap);
}

TYPED_TEST(GenerateEventsEdgeCaseTest, MatchesV1Reference) {
    const long long N = 10'000;
    const unsigned SEED = 152'456;

    auto events = generate_events_edge_cases(N, SEED);

    // Reference built with explicit v1 implementation
    OrderBook_v1 ref_ob;
    for (const auto &e : events)
        ref_ob.process_event(e.time, e.type, e.id, e.size, e.price,
                             e.direction);
    auto ref_snap = ref_ob.get_snapshot();

    // Test the current TypeParam implementation
    TypeParam ob;
    for (const auto &e : events)
        ob.process_event(e.time, e.type, e.id, e.size, e.price, e.direction);
    auto snap = ob.get_snapshot();

    check_snapshots(ref_snap, snap);
}
