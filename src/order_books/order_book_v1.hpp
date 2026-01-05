#ifndef LOB_V1_H
#define LOB_V1_H

#include <algorithm>
#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <unordered_map>
#include <vector>

#include "../order.hpp"
#include "order_book_snapshot.hpp"

class OrderBook_v1 {
   private:
    // Each price is mapped to a list of orders at that price level, which
    // preserves FIFO order matching within the same price level.
    // Bids: Descending (Highest price is first)
    std::map<long long, std::list<Order>, std::greater<long long>> bids;

    // Asks: Ascending (Lowest price is first)
    std::map<long long, std::list<Order>> asks;

    // Maps OrderID -> Iterator to the order
    struct OrderLocation {
        long long price;
        int direction;
        std::list<Order>::iterator it;
    };
    std::unordered_map<long long, OrderLocation> order_lookup;

   public:
    // Order matching
    void process_event(double time, int type, long long id, long long size,
                       long long price, int direction) {
        // --- TYPE 1: SUBMISSION ---
        if (type == 1) {
            long long remaining_qty = size;

            if (direction == 1) {  // Buy order
                auto it = asks.begin();
                while (it != asks.end() && remaining_qty > 0) {
                    long long best_ask_price = it->first;

                    if (price < best_ask_price) break;

                    // Match against orders in this price level (FIFO)
                    std::list<Order> &level_orders = it->second;
                    while (!level_orders.empty() && remaining_qty > 0) {
                        Order &resting_order = level_orders.front();

                        if (resting_order.size <= remaining_qty) {
                            // Resting order fully filled
                            remaining_qty -= resting_order.size;
                            // Remove from lookup and list
                            order_lookup.erase(resting_order.id);
                            level_orders.pop_front();
                        } else {
                            // Resting order partially filled
                            resting_order.size -= remaining_qty;
                            remaining_qty = 0;
                        }
                    }

                    if (level_orders.empty()) {
                        it = asks.erase(it);
                    } else {
                        ++it;
                    }
                }

                if (remaining_qty > 0) {
                    Order new_order = {time, id, remaining_qty, price,
                                       direction};
                    bids[price].push_back(new_order);

                    order_lookup[id] = {price, direction,
                                        std::prev(bids[price].end())};
                }

            } else if (direction == -1) {  // Sell order
                auto it = bids.begin();
                while (it != bids.end() && remaining_qty > 0) {
                    long long best_bid_price = it->first;

                    if (price > best_bid_price) break;

                    // Match against orders in this price level (FIFO)
                    std::list<Order> &level_orders = it->second;
                    while (!level_orders.empty() && remaining_qty > 0) {
                        Order &resting_order = level_orders.front();

                        if (resting_order.size <= remaining_qty) {
                            // Resting order fully filled
                            remaining_qty -= resting_order.size;
                            order_lookup.erase(resting_order.id);
                            level_orders.pop_front();
                        } else {
                            // Resting order partially filled
                            resting_order.size -= remaining_qty;
                            remaining_qty = 0;
                        }
                    }

                    if (level_orders.empty()) {
                        it = bids.erase(it);
                    } else {
                        ++it;
                    }
                }

                if (remaining_qty > 0) {
                    Order new_order = {time, id, remaining_qty, price,
                                       direction};
                    asks[price].push_back(new_order);
                    order_lookup[id] = {price, direction,
                                        std::prev(asks[price].end())};
                }
            }
        }

        // --- TYPE 2/3: CANCEL ---
        else if (type == 2 || type == 3) {
            auto loc_it = order_lookup.find(id);

            // Only process if the order actually exists
            if (loc_it != order_lookup.end()) {
                OrderLocation &loc = loc_it->second;
                Order &order = *loc.it;

                if (type == 3) {
                    if (loc.direction == 1) {
                        bids[loc.price].erase(loc.it);
                        if (bids[loc.price].empty()) bids.erase(loc.price);
                    } else {
                        asks[loc.price].erase(loc.it);
                        if (asks[loc.price].empty()) asks.erase(loc.price);
                    }
                    order_lookup.erase(id);
                } else if (type == 2) {
                    order.size -= size;

                    if (order.size <= 0) {
                        if (loc.direction == 1) {
                            bids[loc.price].erase(loc.it);
                            if (bids[loc.price].empty()) bids.erase(loc.price);
                        } else {
                            asks[loc.price].erase(loc.it);
                            if (asks[loc.price].empty()) asks.erase(loc.price);
                        }
                        order_lookup.erase(id);
                    }
                }
            }
        }
    }

    OrderBookSnapshot get_snapshot() const {
        OrderBookSnapshot snap;

        for (const auto &level : asks) {
            std::vector<Order> lvl;
            lvl.reserve(level.second.size());
            for (const auto &o : level.second) {
                lvl.push_back(o);
            }
            if (lvl.empty()) continue;
            snap.asks.push_back(std::move(lvl));
            snap.ask_prices.push_back(level.first);
        }

        for (const auto &level : bids) {
            std::vector<Order> lvl;
            lvl.reserve(level.second.size());
            for (const auto &o : level.second) {
                lvl.push_back(o);
            }
            if (lvl.empty()) continue;
            snap.bids.push_back(std::move(lvl));
            snap.bid_prices.push_back(level.first);
        }

        return snap;
    }
};

#endif
