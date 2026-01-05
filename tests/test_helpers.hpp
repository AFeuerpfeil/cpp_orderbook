#ifndef TEST_HELPERS_HPP
#define TEST_HELPERS_HPP

#include <vector>

#include "../src/order.hpp"
#include "../src/order_books/order_book_snapshot.hpp"

inline void check_snapshots(const OrderBookSnapshot& snap,
                            const OrderBookSnapshot& snap_comparison) {
    // Compare price-level metadata first
    EXPECT_EQ(snap.bid_prices, snap_comparison.bid_prices);
    EXPECT_EQ(snap.ask_prices, snap_comparison.ask_prices);
    EXPECT_EQ(snap.bids, snap_comparison.bids);
    EXPECT_EQ(snap.asks, snap_comparison.asks);
}

#endif
