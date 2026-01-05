#include <chrono>
#include <cstring>
#include <iostream>
#include <string>
#include <sstream>
#include <iomanip>
#include <vector>
#include <numeric>
#include <cmath>
#include <algorithm>

#include "event.hpp"
#include "order_books/order_book_v1.hpp"
#include "order_books/order_book_v2.hpp"
#include "order_books/order_book_v3.hpp"
#include "read_csv.hpp"

double compute_mean(const std::vector<double>& v) {
    if (v.empty()) return 0.0;
    double s = std::accumulate(v.begin(), v.end(), 0.0);
    return s / static_cast<double>(v.size());
}

double compute_stderr(const std::vector<double>& v) {
    if (v.size() <= 1) return 0.0;
    double m = compute_mean(v);
    double accum = 0.0;
    for (double x : v) accum += (x - m) * (x - m);
    double var = accum / static_cast<double>(v.size() - 1);
    return std::sqrt(var / static_cast<double>(v.size()));
}

std::string format_with_stderr(double mean, double se, const std::string& unit) {
    if (mean == 0.0 && se == 0.0) return std::string("(0 +- 0)*1e+0 ") + unit;

    // prefer scaling by the mean so the mean prints as x.y (one digit before decimal)
    double ref_mean = std::abs(mean);
    double ref_err = std::abs(se);
    long exp;
    if (ref_mean > 0.0) {
        exp = static_cast<long>(std::floor(std::log10(ref_mean)));
    } else if (ref_err > 0.0) {
        exp = static_cast<long>(std::floor(std::log10(ref_err)));
    } else {
        exp = 0;
    }

    double scale = std::pow(10.0, exp);
    double mm = mean / scale;
    double ms = se / scale;

    // determine decimals so that the stderr (`ms`) is shown with `sig_err` significant digits
    int sig_err = 2; // show two significant digits of the error (e.g. 0.00ab)
    int decimals = 0;
    if (std::abs(ms) > 0.0) {
        long exp_ms = static_cast<long>(std::floor(std::log10(std::abs(ms))));
        decimals = std::max(0, sig_err - 1 - static_cast<int>(exp_ms));
    } else {
        // if ms == 0, show a small number of decimals
        decimals = sig_err;
    }

    std::ostringstream oss;
    oss.setf(std::ios::fixed);
    oss << std::setprecision(decimals);
    oss << "(" << mm << " +- " << ms << ")*1e";
    if (exp >= 0) oss << "+" << exp;
    else oss << exp;
    oss << " " << unit;
    return oss.str();
}

template <typename LOB_Type>
void process_events(const std::vector<Event>& events, const int verbosity = 1, const int repetitions = 10) {
    std::vector<double> throughputs;
    std::vector<double> p99s;
    throughputs.reserve(repetitions);
    p99s.reserve(repetitions);

    for (int rep = 0; rep < repetitions; ++rep) {
        LOB_Type lob;

        auto t1 = std::chrono::high_resolution_clock::now();
        // Process orders
        for (const auto& e : events) {
            lob.process_event(e.time, e.type, e.id, e.size, e.price, e.direction);
        }
        auto t2 = std::chrono::high_resolution_clock::now();
        std::chrono::duration<double> dt = t2 - t1;
        throughputs.push_back(events.size() / dt.count());

        // compute p99 for this repetition
        LOB_Type lob2;
        std::vector<double> durations;
        durations.reserve(events.size());

        for (const auto& e : events) {
            auto t1e = std::chrono::high_resolution_clock::now();
            lob2.process_event(e.time, e.type, e.id, e.size, e.price, e.direction);
            auto t2e = std::chrono::high_resolution_clock::now();
            std::chrono::duration<double> dte = t2e - t1e;
            durations.push_back(dte.count());
        }

        if (durations.empty()) {
            p99s.push_back(0.0);
        } else {
            std::vector<double> sorted = durations;
            std::sort(sorted.begin(), sorted.end());
            size_t idx = static_cast<size_t>(std::ceil(0.99 * sorted.size())) - 1;
            if (idx >= sorted.size()) idx = sorted.size() - 1;
            double p99 = sorted[idx] * 1.0E+9;
            p99s.push_back(p99);
        }
    }

    double mean_throughput{compute_mean(throughputs)};
    double se_throughput{compute_stderr(throughputs)};
    double mean_p99{compute_mean(p99s)};
    double se_p99{compute_stderr(p99s)};

    if (verbosity > 0) {
        std::cout << "Throughput: " << format_with_stderr(mean_throughput, se_throughput, "orders/sec\n");
        std::cout << "p99 per-event processing time: " << format_with_stderr(mean_p99, se_p99, "ns") << std::endl;
    }
}

int main(int argc, char* argv[]) {
    std::string input_file;
    std::string output_file{""};
    int version{1};
    int verbosity{1};
    int repetitions{10};

    // Parsing arguments
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-i") == 0 && i + 1 < argc)
            input_file = argv[++i];
        else if (std::strcmp(argv[i], "-o") == 0 && i + 1 < argc)
            output_file = argv[++i];
        else if (std::strcmp(argv[i], "--version") == 0 && i + 1 < argc)
            version = std::stoi(argv[++i]);
        else if (std::strcmp(argv[i], "--verbosity") == 0 && i + 1 < argc)
            verbosity = std::stoi(argv[++i]);
        else if (std::strcmp(argv[i], "--repetitions") == 0 && i + 1 < argc)
            repetitions = std::stoi(argv[++i]);       
    }

    if (input_file.empty()) {
        std::cerr << "Usage: " << argv[0]
                  << " -i <input.csv> [-o <output.csv>] [--version <v>] "
                     "[--verbosity <level>]" "[--repetitions <n>]"
                  << std::endl;
        return 1;
    }

    std::vector<Event> events {read_csv(input_file)};

    if (version == 1) {
        std::cout << "Running Version 1..." << std::endl;
        process_events<OrderBook_v1>(events, verbosity, repetitions);
    } else if (version == 2) {
        std::cout << "Running Version 2..." << std::endl;
        process_events<OrderBook_v2>(events, verbosity, repetitions);
    } else if (version == 3) {
        std::cout << "Running Version 3..." << std::endl;
        process_events<OrderBook_v3>(events, verbosity, repetitions);
    } else {
        std::cerr << "Unknown version: " << version << std::endl;
        return 1;
    }

    return 0;
}
