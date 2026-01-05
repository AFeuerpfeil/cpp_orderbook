#ifndef READ_CSV_H
#define READ_CSV_H

#include <string>
#include <vector>

#include "event.hpp"

std::vector<Event> read_csv(const std::string& filename);

#endif
