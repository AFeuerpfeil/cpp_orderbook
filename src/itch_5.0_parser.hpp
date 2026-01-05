#ifndef ITCH_5_0_PARSER_HPP
#define ITCH_5_0_PARSER_HPP

#include <cstdint>
#include <vector>

#include "event.hpp"

// Parse a simple subset of ITCH-5.0-style messages from a byte buffer.
// This parser implements a minimal, fixed-length message format used
// by unit tests in this repository (type + body). It supports the
// message types: A (add->type=1), X (cancel->type=2), D (delete->type=3),
// E (exec->type=4), M (misc->type=5).
//
// The message layout expected by this parser (all fields big-endian):
// 1 byte  : message type (ASCII)
// 6 bytes : timestamp (unsigned integer, microseconds)
// 8 bytes : order reference number (unsigned integer)
// 1 byte  : side (1 = buy, 2 = sell)
// 4 bytes : shares (unsigned integer)
// 4 bytes : price (unsigned integer in price units)
//
// Each message is therefore 24 bytes long. The parser will skip any
// trailing incomplete bytes.

std::vector<Event> parse_itch_bytes(const std::vector<uint8_t> &buf);

#endif
