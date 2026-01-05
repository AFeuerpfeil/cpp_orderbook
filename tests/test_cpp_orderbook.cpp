#include <gtest/gtest.h>

#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <unordered_set>
#include <vector>

#include "../src/order_books/order_book_v1.hpp"
#include "../src/order_books/order_book_v2.hpp"
#include "../src/order_books/order_book_v3.hpp"

// Run the same tests against multiple OrderBook implementations
template <typename T>
class OrderBookTest : public ::testing::Test {};

using Implementations =
    ::testing::Types<OrderBook_v1, OrderBook_v2, OrderBook_v3>;

TYPED_TEST_SUITE(OrderBookTest, Implementations);

#include "test_helpers.hpp"

// 1. Three bids then one sell with several size scenarios
TYPED_TEST(OrderBookTest, ThreeBids_SellSmallerThanLargest) {
    OrderBookSnapshot snap_comparison;
    snap_comparison.bids = {{Order{0.1, 1, 40, 100, 1}},
                            {Order{0.2, 2, 50, 90, 1}},
                            {Order{0.3, 3, 25, 80, 1}}};
    snap_comparison.asks = {};
    snap_comparison.ask_prices = {};
    snap_comparison.bid_prices = {100, 90, 80};

    TypeParam ob;
    // three bids: id 1,2,3
    ob.process_event(0.1, 1, 1, 100, 100, 1);
    ob.process_event(0.2, 1, 2, 50, 90, 1);
    ob.process_event(0.3, 1, 3, 25, 80, 1);

    // sell smaller than largest bid (60 < 100)
    ob.process_event(0.4, 1, 4, 60, 80, -1);

    OrderBookSnapshot snap;
    snap = ob.get_snapshot();
    check_snapshots(snap, snap_comparison);
}

TYPED_TEST(OrderBookTest, ThreeBids_SellSameAsLargest) {
    OrderBookSnapshot snap_comparison;
    snap_comparison.bids = {{Order{0.2, 2, 50, 90, 1}},
                            {Order{0.3, 3, 25, 80, 1}}};
    snap_comparison.asks = {{Order{0.35, 4, 89, 150, -1}}};
    snap_comparison.ask_prices = {150};
    snap_comparison.bid_prices = {90, 80};

    TypeParam ob;
    ob.process_event(0.1, 1, 1, 100, 100, 1);
    ob.process_event(0.2, 1, 2, 50, 90, 1);
    ob.process_event(0.3, 1, 3, 25, 80, 1);
    ob.process_event(0.35, 1, 4, 89, 150, -1);

    // sell same size as largest (100)
    ob.process_event(0.4, 1, 5, 100, 80, -1);

    OrderBookSnapshot snap;
    snap = ob.get_snapshot();
    check_snapshots(snap, snap_comparison);
}

TYPED_TEST(OrderBookTest, ThreeBids_SellLargerThanTwo) {
    OrderBookSnapshot snap_comparison;
    snap_comparison.bids = {{Order{0.3, 3, 15, 80, 1}}};
    snap_comparison.asks = {};
    snap_comparison.ask_prices = {};
    snap_comparison.bid_prices = {80};
    TypeParam ob;
    ob.process_event(0.1, 1, 1, 100, 100, 1);
    ob.process_event(0.2, 1, 2, 50, 90, 1);
    ob.process_event(0.3, 1, 3, 25, 80, 1);

    // sell larger than two largest combined (e.g., 160 > 100+50)
    ob.process_event(0.4, 1, 6, 160, 80, -1);
    OrderBookSnapshot snap;
    snap = ob.get_snapshot();
    check_snapshots(snap, snap_comparison);
}

TYPED_TEST(OrderBookTest, ThreeBids_SellLargerThanAll) {
    OrderBookSnapshot snap_comparison;
    snap_comparison.bids = {};
    snap_comparison.asks = {{Order{0.4, 7, 25, 80, -1}}};
    snap_comparison.ask_prices = {80};
    snap_comparison.bid_prices = {};

    TypeParam ob;
    ob.process_event(0.1, 1, 1, 100, 100, 1);
    ob.process_event(0.2, 1, 2, 50, 90, 1);
    ob.process_event(0.3, 1, 3, 25, 80, 1);

    // sell larger than all (e.g., 200 > 175)
    ob.process_event(0.4, 1, 7, 200, 80, -1);
    auto snap = ob.get_snapshot();
    check_snapshots(snap, snap_comparison);
}

// 2. One bid, one sell (no match), then cancels: invalid, partial sell cancel,
// full bid cancel
TYPED_TEST(OrderBookTest, OneBidOneSell_Cancels) {
    TypeParam ob;
    // bid at price 100
    ob.process_event(0.1, 1, 10, 100, 100, 1);
    // sell at price 110 -> no match
    ob.process_event(0.2, 1, 11, 100, 110, -1);

    OrderBookSnapshot expected1;
    expected1.bids = {{Order{0.1, 10, 100, 100, 1}}};
    expected1.asks = {{Order{0.2, 11, 100, 110, -1}}};
    expected1.bid_prices = {100};
    expected1.ask_prices = {110};

    auto snap1 = ob.get_snapshot();
    check_snapshots(snap1, expected1);

    // a) invalid cancel (id 9999) -> no change
    ob.process_event(0.3, 2, 9999, 10, 0, 0);
    auto snap2 = ob.get_snapshot();
    check_snapshots(snap2, expected1);

    // b) partial cancel of sell order (reduce ask by 30)
    ob.process_event(0.4, 2, 11, 30, 0, 0);
    OrderBookSnapshot expected3 = expected1;
    expected3.asks = {{Order{0.2, 11, 70, 110, -1}}};
    auto snap3 = ob.get_snapshot();
    check_snapshots(snap3, expected3);

    // c) full cancel of bid order (type 3 delete)
    ob.process_event(0.5, 3, 10, 0, 0, 0);
    OrderBookSnapshot expected4 = expected3;
    expected4.bids = {};
    expected4.bid_prices = {};
    auto snap4 = ob.get_snapshot();
    check_snapshots(snap4, expected4);
}

// Randomized test: run a sequence of random submits and cancels to ensure
// stability
TYPED_TEST(OrderBookTest, TestValidSnapshot) {
    TypeParam ob;
    std::mt19937_64 rng(123456);
    std::uniform_int_distribution<int> dir_dist(0, 1);
    std::uniform_int_distribution<int> price_dist(50, 150);
    std::uniform_int_distribution<int> size_dist(1, 100);
    std::uniform_real_distribution<double> time_dist(0.0, 1000.0);

    std::vector<long long> ids;
    long long next_id = 1000;

    for (int i = 0; i < 200; ++i) {
        int op =
            (i % 10 == 0) ? 2 : 1;  // mostly submissions, occasional cancels
        if (op == 1) {
            int dir = dir_dist(rng) ? 1 : -1;
            long long price = price_dist(rng);
            long long size = size_dist(rng);
            ob.process_event(time_dist(rng), 1, next_id, size, price, dir);
            ids.push_back(next_id);
            ++next_id;
        } else {
            // cancel or delete a random id (maybe invalid)
            long long id =
                ids.empty() ? next_id + 999 : ids[rng() % ids.size()];
            int cancel_type = (i % 20 == 0) ? 3 : 2;
            long long csize = size_dist(rng);
            ob.process_event(time_dist(rng), cancel_type, id, csize, 0, 0);
        }
    }

    auto snap = ob.get_snapshot();
    // basic sanity: snapshot vectors align in size
    ASSERT_EQ(snap.ask_prices.size(), snap.asks.size());
    ASSERT_EQ(snap.bid_prices.size(), snap.bids.size());
    // Test that the largest bid price is smaller than the smallest ask (no
    // crossing)
    if (!snap.bid_prices.empty() && !snap.ask_prices.empty()) {
        ASSERT_LT(snap.bid_prices.front(), snap.ask_prices.front());
    }
}
