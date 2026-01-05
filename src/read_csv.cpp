#include "read_csv.hpp"

#include <cstdio>
#include <iostream>
#include <string>
#include <vector>

#include "event.hpp"

std::vector<Event> read_csv(const std::string& filename) {
    std::vector<Event> events;

    FILE* file = std::fopen(filename.c_str(), "r");
    if (!file) {
        std::cerr << "Error: Could not open " << filename << std::endl;
        return events;
    }

    if (!file) {
        std::cerr << "Error: Could not open " << filename << std::endl;
        return events;
    }

    Event e;
    // fscanf returns the number of fields successfully assigned.
    // The format string matches the CSV structure:
    // double,int,long,long,long,int
    while (std::fscanf(file, "%lf,%d,%lld,%lld,%lld,%d\n", &e.time, &e.type,
                       &e.id, &e.size, &e.price, &e.direction) == 6) {
        /* Keep only orders of Type 1-3.
        4 & 5 are matches, which we calculate ourselves.
        7 is halt, which we ignore for simplicity. */
        if (e.type == 1 || e.type == 2 || e.type == 3) {
            events.push_back(e);
        }
    }

    std::fclose(file);
    return events;
}
