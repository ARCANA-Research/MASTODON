cmake_minimum_required( VERSION 3.18)

set(CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

project(
   	top 
    VERSION 1.0
    LANGUAGES CXX)

set(TOP_HEADERS binary_storage.h controller.h data.h decoder.h fetcher.h instr.h node.h sst_enable_flag.h )
set(TOP_SRC binary_storage.cpp fetcher.cpp instr.cpp)
set(DM ../data_movement)
set(MIDDLE ../middle-racer)
set(UTIL ../../util)

set(CMAKE_BINARY_DIR ${CMAKE_SOURCE_DIR}/bin)
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR})

#Final Exec.
add_library(top SHARED ${TOP_SRC} ${TOP_HEADERS} )

include_directories(${DM})
include_directories(${MIDDLE})
include_directories(${UTIL})
if(NOT NOSST)
include_directories(${SST_INCLUDE_DIRS})
include_directories(${SST_ELEMENTS_HOME})
else()
endif()