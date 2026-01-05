#ifndef LOB_V2_H
#define LOB_V2_H

#include <fstream>
#include <iostream>
#include <list>
#include <map>
#include <sstream>
#include <unordered_map>
#include <vector>

#include "../order.hpp"
#include "order_book_snapshot.hpp"

class OrderBook_v2 {
   private:
    // Bids: Descending (Highest price is first)
    std::map<long long, std::vector<LazyOrder>, std::greater<long long>> bids;

    // Asks: Ascending (Lowest price is first)
    std::map<long long, std::vector<LazyOrder>> asks;

    struct OrderLocation {
        long long price;
        int direction;
        size_t index;
    };
    std::unordered_map<long long, OrderLocation> order_lookup;

    // Cleanup thresholds
    const size_t CLEANUP_THRESHOLD = 100;
    const double DIRTY_RATIO = 0.5;

    void cleanup_price_level(std::vector<LazyOrder> &orders, long long price,
                             int direction) {
        
        size_t inactive_count = 0;
        for (const auto &o : orders) {
            if (!o.active) inactive_count++;
        }

        if (inactive_count >= CLEANUP_THRESHOLD &&
            (double)inactive_count / orders.size() >= DIRTY_RATIO) {
            // Move the active orders to the left of the vector and resize,
            // updating the order_lookup indices for each moved order.
            std::vector<LazyOrder> cleaned_orders;
            cleaned_orders.reserve(orders.size() - inactive_count);
            for (const auto &o : orders) {
                if (o.active) {
                    cleaned_orders.push_back(o);
                    // update lookup to point to new index
                    order_lookup[o.id] = {price, direction,
                                          cleaned_orders.size() - 1};
                }
            }
            orders.swap(cleaned_orders);
        }
    }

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
                    std::vector<LazyOrder> &level_orders = it->second;
                    for (size_t i = 0; i < level_orders.size(); ++i) {
                        LazyOrder &resting_order = level_orders[i];

                        if (!resting_order.active) continue;

                        if (resting_order.size <= remaining_qty) {
                            remaining_qty -= resting_order.size;
                            resting_order.active = false;
                            order_lookup.erase(resting_order.id);
                        } else {
                            resting_order.size -= remaining_qty;
                            remaining_qty = 0;
                            break;
                        }
                    }

                    // Clean up dead orders if needed
                    bool all_dead = true;
                    for (const auto &o : level_orders) {
                        if (o.active) {
                            all_dead = false;
                            break;
                        }
                    }

                    if (all_dead) {
                        it = asks.erase(it);
                    } else {
                        cleanup_price_level(it->second, it->first, -1);
                        ++it;
                    }
                }

                if (remaining_qty > 0) {
                    LazyOrder new_order = {time,  id,        remaining_qty,
                                           price, direction, true};
                    bids[price].push_back(new_order);

                    order_lookup[id] = {price, direction,
                                        bids[price].size() - 1};
                }

            } else if (direction == -1) {  // Sell order
                auto it = bids.begin();
                while (it != bids.end() && remaining_qty > 0) {
                    long long best_bid_price = it->first;

                    if (price > best_bid_price) break;

                    // Match against orders in this price level (FIFO)
                    std::vector<LazyOrder> &level_orders = it->second;
                    for (size_t i = 0; i < level_orders.size(); ++i) {
                        LazyOrder &resting_order = level_orders[i];

                        if (!resting_order.active) continue;

                        if (resting_order.size <= remaining_qty) {
                            remaining_qty -= resting_order.size;
                            resting_order.active = false;
                            order_lookup.erase(resting_order.id);
                        } else {
                            resting_order.size -= remaining_qty;
                            remaining_qty = 0;
                            break;
                        }
                    }

                    bool all_dead = true;
                    for (const auto &o : level_orders) {
                        if (o.active) {
                            all_dead = false;
                            break;
                        }
                    }

                    if (all_dead) {
                        it = bids.erase(it);
                    } else {
                        cleanup_price_level(it->second, it->first, 1);
                        ++it;
                    }
                }

                // If volume remains, add to ASKS
                if (remaining_qty > 0) {
                    LazyOrder new_order = {time, id, remaining_qty, price, 
                                           direction, true};
                    asks[price].push_back(new_order);
                    order_lookup[id] = {price, direction,
                                        asks[price].size() - 1};
                }
            }
        }

        // --- TYPE 2/3: CANCEL ---
        else if (type == 2 || type == 3) {
            auto loc_it = order_lookup.find(id);

            // Only process if the order actually exists in the lob.
            if (loc_it != order_lookup.end()) {
                OrderLocation &loc = loc_it->second;

                std::vector<LazyOrder> *orders_ptr = nullptr;
                if (loc.direction == 1) {
                    orders_ptr = &bids[loc.price];
                } else {
                    orders_ptr = &asks[loc.price];
                }
                LazyOrder &order = (*orders_ptr)[loc.index];

                if (type == 3) {
                    order.active = false;
                    order_lookup.erase(id);
                    cleanup_price_level(*orders_ptr, loc.price, loc.direction);
                } else if (type == 2) {
                    order.size -= size;
                    if (order.size <= 0) {
                        order.active = false;
                        order_lookup.erase(id);
                        cleanup_price_level(*orders_ptr, loc.price,
                                            loc.direction);
                    }
                }
            }
        }
    }

    // 4. Output the final order book into a csv
    // ---------------------------------------------------------
    // Convert entire orderbook into an OrderBookSnapshot (full depth)
    OrderBookSnapshot get_snapshot() {
        OrderBookSnapshot snap;

        // Asks (ascending)
        for (const auto &level : asks) {
            std::vector<Order> lvl;
            lvl.reserve(level.second.size());
            for (const auto &o : level.second) {
                if (!o.active) continue;
                Order so;
                so.timestamp = o.time;
                so.id = o.id;
                so.size = o.size;
                so.price = o.price;
                so.direction = o.direction;
                lvl.push_back(so);
            }
            if (lvl.empty()) continue;
            snap.asks.push_back(std::move(lvl));
            snap.ask_prices.push_back(level.first);
        }

        // Bids (descending)
        for (const auto &level : bids) {
            std::vector<Order> lvl;
            lvl.reserve(level.second.size());
            for (const auto &o : level.second) {
                if (!o.active) continue;
                Order so;
                so.timestamp = o.time;
                so.id = o.id;
                so.size = o.size;
                so.price = o.price;
                so.direction = o.direction;
                lvl.push_back(so);
            }
            if (lvl.empty()) continue;
            snap.bids.push_back(std::move(lvl));
            snap.bid_prices.push_back(level.first);
        }

        return snap;
    }
};

#endif
