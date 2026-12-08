cmake_minimum_required( VERSION 3.18)

set(CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

project(
   	data_mover 
    VERSION 1.0
    LANGUAGES CXX)

set(DATA_MOVEMENT_HEADERS data_mover.h p2p_mover.h ring_mover.h serial_mover.h addr.h)
set(DATA_MOVEMENT_SRC p2p_mover.cpp ring_mover.cpp serial_mover.cpp addr.cpp)
set(MIDDLE ../middle-racer)
set(UTIL ../../util)
set(TOP ../top)

set(CMAKE_BINARY_DIR ${CMAKE_SOURCE_DIR}/bin)
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR})

#Final Exec.
add_library(data_mover SHARED ${DATA_MOVEMENT_SRC} ${DATA_MOVEMENT_HEADERS})

find_package(PugiXML REQUIRED)
include_directories(${MIDDLE})
include_directories(${UTIL})
include_directories(${TOP})