// Simple C++ generator for LOBSTER-style CSV orders (msg types 1-5)
// Orders are not guaranteed to be consistent or realistic.
// Usage: ./generate_orders <out.csv> <n> [seed]

#include "generate_events.hpp"

#include <bits/stdc++.h>

#include <event.hpp>
#include <vector>

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <out.csv> <n> [seed]"
                  << std::endl;
        return 1;
    }

    std::string outpath = argv[1];
    long long n = std::stoll(argv[2]);
    unsigned seed = (argc >= 4) ? std::stoul(argv[3]) : 42;

    std::vector<Event> events = generate_events(n, seed);
    write_events_to_csv(outpath, events);

    std::cout << "Generated " << events.size() << " events to " << outpath
              << std::endl;
    return 0;
}
