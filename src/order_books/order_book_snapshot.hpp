#ifndef ORDERBOOK_SNAPSHOT_HPP
#define ORDERBOOK_SNAPSHOT_HPP

#include <iomanip>
#include <iostream>
#include <vector>

#include "../order.hpp"

struct OrderBookSnapshot {
    std::vector<std::vector<Order>> asks;  // ascending prices (best first)
    std::vector<std::vector<Order>> bids;  // descending prices (best first)
    std::vector<long long> ask_prices;
    std::vector<long long> bid_prices;
};

inline void show_snapshot(const OrderBookSnapshot &snap) {
    std::cout << "Snapshot:\n";
    std::cout << "BIDS (best first) - levels=" << snap.bids.size() << "\n";
    for (size_t i = 0; i < snap.bids.size(); ++i) {
        long long price = (i < snap.bid_prices.size()) ? snap.bid_prices[i] : 0;
        std::cout << "  Level " << i << " (price=" << price << "):\n";
        for (size_t j = 0; j < snap.bids[i].size(); ++j) {
            const auto &o = snap.bids[i][j];
            std::cout << "    Order[" << j << "]: ts=" << std::fixed
                      << std::setprecision(6) << o.timestamp << ", id=" << o.id
                      << ", size=" << o.size << ", price=" << o.price
                      << ", dir=" << o.direction << "\n";
        }
    }

    std::cout << "ASKS (best first) - levels=" << snap.asks.size() << "\n";
    for (size_t i = 0; i < snap.asks.size(); ++i) {
        long long price = (i < snap.ask_prices.size()) ? snap.ask_prices[i] : 0;
        std::cout << "  Level " << i << " (price=" << price << "):\n";
        for (size_t j = 0; j < snap.asks[i].size(); ++j) {
            const auto &o = snap.asks[i][j];
            std::cout << "    Order[" << j << "]: ts=" << std::fixed
                      << std::setprecision(6) << o.timestamp << ", id=" << o.id
                      << ", size=" << o.size << ", price=" << o.price
                      << ", dir=" << o.direction << "\n";
        }
    }
}

#endif
