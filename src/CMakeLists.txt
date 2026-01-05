# Build a reusable library for the project and an executable that links it.

# Library target used by the tests and the executable
add_library(Cpp_OrderBook
	read_csv.cpp
	itch_5.0_parser.cpp
	# add other implementation .cpp files here when needed
)

target_include_directories(Cpp_OrderBook PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

# Main executable
add_executable(cpp_orderbook main.cpp)
target_link_libraries(cpp_orderbook PRIVATE Cpp_OrderBook)

# Generator executable to create large event CSVs
add_executable(generate_events generate_events.cpp)
target_link_libraries(generate_events PRIVATE Cpp_OrderBook)
