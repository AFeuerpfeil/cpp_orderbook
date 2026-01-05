include(FetchContent)

# 1. Fetch GoogleTest
FetchContent_Declare(
  googletest
  URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
)
# For Windows: Prevent overriding the parent project's compiler/linker settings
set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(googletest)

# 2. Define Test Executable
add_executable(unit_tests test_cpp_orderbook.cpp test_generated_events.cpp test_itch_parser.cpp)

# 3. Link GoogleTest and your library (link against the library target)
target_link_libraries(unit_tests PRIVATE gtest_main Cpp_OrderBook)

# 4. Register with CTest
include(GoogleTest)
gtest_discover_tests(unit_tests)
