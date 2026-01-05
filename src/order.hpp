#ifndef ORDER_H
#define ORDER_H

#include <cmath>

struct Order {
    double timestamp;
    long long id;
    long long size;  // Remaining size
    long long price;
    int direction;  // 1 = Buy, -1 = Sell
};

inline bool operator==(Order const &a, Order const &b) {
    const double EPS = 1e-8;
    if (std::fabs(a.timestamp - b.timestamp) > EPS) return false;
    return a.id == b.id && a.size == b.size && a.price == b.price &&
           a.direction == b.direction;
}

// Order with flag for lazy deletion (used in version 2)
struct LazyOrder {
    double time;
    long long id;
    long long size;
    long long price;
    int direction;
    bool active = true;
};

#endif
