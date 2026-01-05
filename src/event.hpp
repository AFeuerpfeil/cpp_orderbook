#ifndef EVENT_H
#define EVENT_H

struct Event {
    double time;
    int type;
    long long id;
    long long size;
    long long price;
    int direction;
};

#endif
