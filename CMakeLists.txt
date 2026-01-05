cmake_minimum_required(VERSION 3.14)
project(cpp_orderbook)

set(CMAKE_CXX_STANDARD 17)

# 1. Enable CTest
include(CTest)

# 2. Add main source
add_subdirectory(src)

# 3. Add tests only if testing is enabled
if(BUILD_TESTING)
  add_subdirectory(tests)
endif()
