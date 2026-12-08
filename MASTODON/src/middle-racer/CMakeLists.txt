cmake_minimum_required( VERSION 3.18)

set(CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

project(
   	middle
    VERSION 1.0
    LANGUAGES CXX)

set(MIDDLE_HEADERS bit_pipeline.h cluster.h racer_decoder.h racer_uop.h tile.h uop_queue.h)
set(MIDDLE_SRC bit_pipeline.cpp cluster.cpp racer_decoder.cpp racer_uop.cpp tile.cpp uop_queue.cpp)
set(BOTTOM ../bottom)
set(TOP ../top)
set(DM ../data_movement)
set(UTIL ../../util)

set(CMAKE_BINARY_DIR ${CMAKE_SOURCE_DIR}/bin)
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR})

#Final Exec.
add_library(middle SHARED ${MIDDLE_SRC} ${MIDDLE_HEADERS})

find_package(PugiXML REQUIRED)
include_directories(${BOTTOM})
include_directories(${TOP})
include_directories(${DM})
include_directories(${UTIL})
if(NOT NOSST)
include_directories(${SST_INCLUDE_DIRS})
include_directories(${SST_ELEMENTS_HOME})
else()
endif()