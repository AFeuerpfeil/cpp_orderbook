#ifndef GENERATE_EVENTS_HPP
#define GENERATE_EVENTS_HPP

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

#include "event.hpp"

struct ActiveOrder {
    int size;
    int price;
    int side;
};

// Fast/simple generator: ignores edge cases and just creates n new order events
inline std::vector<Event> generate_events(long long n, unsigned seed) {
    std::vector<Event> events;
    events.reserve((size_t)std::max(0LL, n));

    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> dt(0.0, 0.0001);
    std::uniform_int_distribution<int> size_dist(1, 1000);
    std::uniform_int_distribution<int> price_off(-3000, 3000);
    std::uniform_int_distribution<int> side_dist(0, 1);
    std::uniform_int_distribution<int> id_dist(1, 5);

    double current_time = 34200.0;
    int next_order_id = 1;
    const int MID = 100000;

    for (long long i = 0; i < n; ++i) {
        current_time += dt(rng);
        int size = size_dist(rng);
        int side = side_dist(rng) ? 1 : -1;
        int price = MID + price_off(rng);
        int myid = id_dist(rng);
        events.push_back({current_time, 1, myid, size, price, side});
    }

    return events;
}

// Original, more detailed generator (kept for reference)
inline std::vector<Event> generate_events_edge_cases(long long n,
                                                     unsigned seed) {
    std::vector<Event> events;
    events.reserve((size_t)std::max(0LL, n));

    std::mt19937_64 rng(seed);
    std::uniform_real_distribution<double> dt(0.0, 0.05);
    std::uniform_real_distribution<double> uni01(0.0, 1.0);
    std::uniform_int_distribution<int> coin2(0, 1);

    const int MID = 100000;

    const size_t max_size = 1000;
    const size_t min_size = 0;
    const size_t max_price_offset = 20000;

    // scenario choices and weights
    const double zero_size_prob = 0.01;  // occasional zero-size orders
    const double hidden_malformed_prob = 0.03;
    const double valid_cancel_prob = 0.4;  // fraction of cancels that are valid

    // new_passive, new_aggressive, invalid_cancel, modify_existing, msg5
    std::vector<double> weights = {0.46, 0.22, 0.10, 0.18, 0.04};
    std::discrete_distribution<int> scen_dist(weights.begin(), weights.end());

    // ranges
    auto rand_int = [&](int a, int b) {
        return std::uniform_int_distribution<int>(a, b)(rng);
    };

    double current_time = 34200.0;
    int next_order_id = 1;

    std::unordered_map<int, ActiveOrder> active;  // order_id -> ActiveOrder

    Event ev;
    for (long long i = 0; i < n; ++i) {
        current_time += dt(rng);
        int scen = scen_dist(rng);

        if (scen == 0) {
            int oid = next_order_id++;
            int size = rand_int(min_size, max_size);
            if (uni01(rng) < zero_size_prob) size = 0;
            int side = coin2(rng) ? 1 : -1;
            int passive_offset = rand_int(0, max_price_offset);
            int price =
                (side == 1) ? (MID - passive_offset) : (MID + passive_offset);
            active[oid] = {size, price, side};
            ev = {current_time, 1, oid, size, price, side};
            events.push_back(ev);
        } else if (scen == 1) {
            int oid = next_order_id++;
            int size = rand_int(min_size, max_size);
            if (uni01(rng) < zero_size_prob) size = 0;
            int side = coin2(rng) ? 1 : -1;
            int aggr_offset = rand_int(0, max_price_offset);
            int price = (side == 1) ? (MID + aggr_offset) : (MID - aggr_offset);
            ev = {current_time, 1, oid, size, price, side};
            active[oid] = {size, price, side};
            events.push_back(ev);
        } else if (scen == 2) {
            if (uni01(rng) < valid_cancel_prob && !active.empty()) {
                std::vector<int> keys;
                for (auto &kv : active)
                    if (kv.second.size > 0) keys.push_back(kv.first);
                if (!keys.empty()) {
                    int idx = rand_int(0, (int)keys.size() - 1);
                    int target_oid = keys[idx];
                    ActiveOrder &t = active[target_oid];
                    bool full = (uni01(rng) < 0.5);
                    if (full) {
                        int mtype = 3;  // delete
                        ev = {current_time, mtype,   target_oid,
                              t.size,       t.price, t.side};
                        events.push_back(ev);
                        active.erase(target_oid);
                    } else {
                        int delta = rand_int(1, std::max(1, t.size));
                        if (delta >= t.size)
                            delta = t.size / 2 ? t.size / 2 : 1;
                        int mtype = 2;  // cancel
                        t.size -= delta;
                        if (t.size <= 0) active.erase(target_oid);
                        ev = {current_time, mtype,   target_oid,
                              delta,        t.price, t.side};
                        events.push_back(ev);
                    }
                } else {
                    int fake_oid = next_order_id + 5000 + rand_int(1, 100);
                    int fake_size = 100;
                    if (uni01(rng) < zero_size_prob) fake_size = 0;
                    int mtype = coin2(rng) ? 2 : 3;
                    ev = {current_time, mtype, fake_oid, fake_size, MID, 1};
                    events.push_back(ev);
                }
            } else {
                int fake_oid = next_order_id + 5000 + rand_int(1, 100);
                int fake_size = 100;
                if (uni01(rng) < zero_size_prob) fake_size = 0;
                int mtype = coin2(rng) ? 2 : 3;
                ev = {current_time, mtype, fake_oid, fake_size, MID, 1};
                events.push_back(ev);
            }
        } else if (scen == 4) {
            int oid = next_order_id++;
            int size = rand_int(10, 1000);
            if (uni01(rng) < zero_size_prob) size = 0;
            int side = coin2(rng) ? 1 : -1;
            int offset = rand_int(50, 1200);
            int price = (side == 1) ? (MID - offset) : (MID + offset);
            if (uni01(rng) < hidden_malformed_prob) {
                int choice = rand_int(0, 2);
                if (choice == 0)
                    size = 0;
                else if (choice == 1)
                    side = 0;
                else
                    price = -1;
            }
            active[oid] = {size, price, side};
            ev = {current_time, 5, oid, size, price, side};
            events.push_back(ev);
        } else {  // scen == 3 modify_existing
            std::vector<int> positive;
            positive.reserve(active.size());
            for (auto &kv : active)
                if (kv.second.size > 0) positive.push_back(kv.first);
            if (positive.empty()) {
                int oid = next_order_id++;
                int size = rand_int(10, 1000);
                if (uni01(rng) < zero_size_prob) size = 0;
                int side = coin2(rng) ? 1 : -1;
                int passive_offset = rand_int(0, 900);
                int price = (side == 1) ? (MID - passive_offset)
                                        : (MID + passive_offset);
                active[oid] = {size, price, side};
                ev = {current_time, 1, oid, size, price, side};
                events.push_back(ev);
                continue;
            }
            int idx = rand_int(0, (int)positive.size() - 1);
            int oid = positive[idx];
            ActiveOrder &ord = active[oid];

            bool is_exec = (uni01(rng) < 0.5);
            int mtype = is_exec ? 4 : (coin2(rng) ? 2 : 3);

            if (uni01(rng) < 0.5) {
                int delta = rand_int(1, std::max(1, ord.size - 1));
                if (delta >= ord.size) delta = 1;
                ord.size -= delta;
                ev = {current_time, mtype, oid, delta, ord.price, ord.side};
                events.push_back(ev);
            } else {
                if (!is_exec) mtype = 3;
                ev = {current_time, mtype, oid, ord.size, ord.price, ord.side};
                events.push_back(ev);
                active.erase(oid);
            }
        }
    }

    return events;
}

inline void write_event(std::ofstream &out, const Event &e) {
    out << e.time << "," << e.type << "," << e.id << "," << e.size << ","
        << e.price << "," << e.direction << "\n";
}

inline void write_events_to_csv(const std::string &outpath,
                                const std::vector<Event> &events) {
    std::ofstream out(outpath);
    if (!out) {
        std::cerr << "Failed to open " << outpath << " for writing\n";
        return;
    }
    out.setf(std::ios::fixed);
    out << std::setprecision(9);
    for (const auto &e : events) write_event(out, e);
    out.close();
}

#endif
