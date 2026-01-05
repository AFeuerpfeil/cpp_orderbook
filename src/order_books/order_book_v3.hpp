#ifndef LOB_V3_H
#define LOB_V3_H

#include <iostream>
#include <map>
#include <unordered_map>
#include <vector>

#include "../order.hpp"
#include "order_book_snapshot.hpp"

class OrderBook_v3 {
   private:
    static const int32_t NULL_IDX = -1;

    struct OrderNode {
        double time;
        long long id;
        long long size;
        long long price;
        int direction;

        // Intrusive Links (Indices in the pool)
        int32_t next = NULL_IDX;
        int32_t prev = NULL_IDX;
    };

    // A "Level" is stored as a pointer to the head/tail of a list in the pool
    struct PriceLevelHead {
        int32_t head = NULL_IDX;
        int32_t tail = NULL_IDX;
    };

    // Pre-allocated memory for all orders.
    std::vector<OrderNode> pool;
    int32_t free_head = 0;  // Start of the "free list"

    std::map<long long, PriceLevelHead, std::greater<long long>> bids;
    std::map<long long, PriceLevelHead> asks;

    // Maps OrderID -> Index in the pool
    std::unordered_map<long long, int32_t> order_lookup;

   public:
    OrderBook_v3(size_t pool_size = 4000000) {
        pool.resize(pool_size);

        // Initialize the "Free List"
        // Node 0 points to 1, 1 to 2, etc.
        for (size_t i = 0; i < pool_size - 1; ++i) {
            pool[i].next = i + 1;
        }
        pool[pool_size - 1].next = NULL_IDX;  // End of free list
        free_head = 0;
    }

   public:
   private:

    int32_t alloc_node() {
        if (free_head == NULL_IDX) {
            // Should not happen in practice if pool is sized large enough
            size_t old_size = pool.size();
            pool.resize(old_size * 2);
            for (size_t i = old_size; i < pool.size() - 1; ++i) {
                pool[i].next = i + 1;
            }
            pool.back().next = NULL_IDX;
            free_head = old_size;
            std::cerr << "WARNING: Pool resized to " << pool.size()
                      << std::endl;
        }

        int32_t idx = free_head;
        free_head = pool[idx].next;

        // Clear links for safety
        pool[idx].next = NULL_IDX;
        pool[idx].prev = NULL_IDX;
        return idx;
    }

    void free_node(int32_t idx) {
        pool[idx].next = free_head;
        free_head = idx;
    }

    void push_back(PriceLevelHead &level, int32_t idx) {
        if (level.head == NULL_IDX) {
            level.head = idx;
            level.tail = idx;
            pool[idx].prev = NULL_IDX;
            pool[idx].next = NULL_IDX;
        } else {
            pool[level.tail].next = idx;
            pool[idx].prev = level.tail;
            pool[idx].next = NULL_IDX;
            level.tail = idx;
        }
    }

    void remove(PriceLevelHead &level, int32_t idx) {
        int32_t p = pool[idx].prev;
        int32_t n = pool[idx].next;

        if (p != NULL_IDX)
            pool[p].next = n;
        else
            level.head = n;

        if (n != NULL_IDX)
            pool[n].prev = p;
        else
            level.tail = p;

        free_node(idx);
    }

   public:
    void process_event(double time, int type, long long id, long long size,
                       long long price, int direction) {
        // --- TYPE 1: SUBMISSION ---
        if (type == 1) {
            long long remaining_qty = size;

            if (direction == 1) {  // Buy order
                auto it = asks.begin();
                while (it != asks.end() && remaining_qty > 0) {
                    if (price < it->first) break;

                    PriceLevelHead &level = it->second;
                    int32_t curr = level.head;

                    while (curr != NULL_IDX && remaining_qty > 0) {
                        OrderNode &resting = pool[curr];
                        int32_t next_node = resting.next;

                        if (resting.size <= remaining_qty) {
                            remaining_qty -= resting.size;
                            order_lookup.erase(resting.id);
                            remove(level, curr);
                        } else {
                            resting.size -= remaining_qty;
                            remaining_qty = 0;
                        }
                        curr = next_node;
                    }

                    if (level.head == NULL_IDX) {
                        it = asks.erase(it);
                    } else {
                        ++it;
                    }
                }

                if (remaining_qty > 0) {
                    int32_t idx = alloc_node();
                    OrderNode &node = pool[idx];
                    node = {time, id, remaining_qty, price, direction, 
                            NULL_IDX, NULL_IDX};

                    push_back(bids[price], idx);
                    order_lookup[id] = idx;
                }

            } else {  // Sell order
                auto it = bids.begin();
                while (it != bids.end() && remaining_qty > 0) {
                    if (price > it->first) break;

                    PriceLevelHead &level = it->second;
                    int32_t curr = level.head;

                    while (curr != NULL_IDX && remaining_qty > 0) {
                        OrderNode &resting = pool[curr];
                        int32_t next_node = resting.next;

                        if (resting.size <= remaining_qty) {
                            remaining_qty -= resting.size;
                            order_lookup.erase(resting.id);
                            remove(level, curr);
                        } else {
                            resting.size -= remaining_qty;
                            remaining_qty = 0;
                        }
                        curr = next_node;
                    }

                    if (level.head == NULL_IDX) {
                        it = bids.erase(it);
                    } else {
                        ++it;
                    }
                }

                if (remaining_qty > 0) {
                    int32_t idx = alloc_node();
                    OrderNode &node = pool[idx];
                    node = {time, id, remaining_qty, price, direction, 
                            NULL_IDX, NULL_IDX};

                    push_back(asks[price], idx);
                    order_lookup[id] = idx;
                }
            }
        }

        // --- TYPE 2/3: CANCEL ---
        else if (type == 2 || type == 3) {
            auto it = order_lookup.find(id);
            if (it != order_lookup.end()) {
                int32_t idx = it->second;
                OrderNode &node = pool[idx];

                if (type == 3) {
                    if (node.direction == 1) {
                        remove(bids[node.price], idx);
                        if (bids[node.price].head == NULL_IDX)
                            bids.erase(node.price);
                    } else {
                        remove(asks[node.price], idx);
                        if (asks[node.price].head == NULL_IDX)
                            asks.erase(node.price);
                    }
                    order_lookup.erase(id);
                } else if (type == 2) {
                    node.size -= size;
                    if (node.size <= 0) {
                        if (node.direction == 1) {
                            remove(bids[node.price], idx);
                            if (bids[node.price].head == NULL_IDX)
                                bids.erase(node.price);
                        } else {
                            remove(asks[node.price], idx);
                            if (asks[node.price].head == NULL_IDX)
                                asks.erase(node.price);
                        }
                        order_lookup.erase(id);
                    }
                }
            }
        }
    }

    OrderBookSnapshot get_snapshot() {
        OrderBookSnapshot snap;
        for (const auto &[price, level] : asks) {
            std::vector<Order> orders;
            int32_t curr = level.head;
            while (curr != NULL_IDX) {
                const auto &n = pool[curr];
                orders.push_back({n.time, n.id, n.size, n.price, n.direction});
                curr = n.next;
            }
            if (!orders.empty()) {
                snap.ask_prices.push_back(price);
                snap.asks.push_back(orders);
            }
        }
        for (const auto &[price, level] : bids) {
            std::vector<Order> orders;
            int32_t curr = level.head;
            while (curr != NULL_IDX) {
                const auto &n = pool[curr];
                orders.push_back({n.time, n.id, n.size, n.price, n.direction});
                curr = n.next;
            }
            if (!orders.empty()) {
                snap.bid_prices.push_back(price);
                snap.bids.push_back(orders);
            }
        }
        return snap;
    }
};

#endif
