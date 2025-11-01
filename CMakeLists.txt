cmake_minimum_required(VERSION 3.12)
project(DatabaseServer VERSION 1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Include Crow (use absolute path)
include_directories(/home/harsh/Crow/include)

# Include your project headers
include_directories(include)

# Find all source files
file(GLOB SOURCES "src/*.cpp")

# Add executable
add_executable(dbserver ${SOURCES})

# Link threading library
find_package(Threads REQUIRED)
target_link_libraries(dbserver PRIVATE Threads::Threads)

# Add executable for test_db
add_executable(test_db tests/test_db.cpp src/Database.cpp src/BTree.cpp src/Parser.cpp src/WAL.cpp)
target_link_libraries(test_db PRIVATE Threads::Threads)