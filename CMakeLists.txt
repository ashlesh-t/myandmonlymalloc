
cmake_minimum_required(VERSION 3.10)
project(myandonlymalloc C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} -Wall -Wextra -ggdb")

# Include directories
include_directories(include)

# Core library source files
set(LIB_SRC 
    src/arena.c 
    src/bins.c 
    src/pages.c 
    src/locks.c
)

# Find Threads (pthreads)
find_package(Threads REQUIRED)

# Main executable
add_executable(heap main.c ${LIB_SRC})
target_link_libraries(heap PRIVATE Threads::Threads)

# Test executable
add_executable(test_coalesce tests/test_coalesce.c ${LIB_SRC})
target_link_libraries(test_coalesce PRIVATE Threads::Threads)

# Enable testing
enable_testing()
add_test(NAME CoalesceTests COMMAND test_coalesce)
