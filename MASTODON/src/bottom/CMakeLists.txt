cmake_minimum_required( VERSION 3.18)

set(CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED True)

project(
   	bottom 
    VERSION 1.0
    LANGUAGES CXX)

set(BOTTOM_HEADERS DRAM_ambit_rowclone.h MultiTech_NMP.h ReRAM_felix.h ReRAM_ideal.h ReRAM_magic.h ReRAM_oscar.h column.h recipe_table.h)
set(BOTTOM_SRC column.cpp)

set(CMAKE_BINARY_DIR ${CMAKE_SOURCE_DIR}/bin)
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR})

#Final Exec.
add_library(bottom SHARED ${BOTTOM_SRC} ${BOTTOM_HEADERS})