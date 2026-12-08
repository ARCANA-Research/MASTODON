cmake_minimum_required( VERSION 3.18)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG} -gdwarf-4")

project(
   	mastodon 
    VERSION 1.0
    LANGUAGES CXX)


set(CMAKE_BINARY_DIR ${CMAKE_SOURCE_DIR}/bin)
set(EXECUTABLE_OUTPUT_PATH ${CMAKE_BINARY_DIR})
set(TOP src/top)
set(MIDDLE src/middle-racer)
set(DM src/data_movement)
set(UTIL ${CMAKE_CURRENT_SOURCE_DIR}/util)



#Add src
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/src/bottom)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/src/middle-racer)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/src/data_movement)
add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/src/top)
include_directories(${UTIL})
include_directories(${MIDDLE})
include_directories(${DM})
include_directories(${TOP})
#add sst
if(NOT NOSST)
message("SST_Enabled: Including additional directories:")
include_directories(${SST_INCLUDE_DIRS})
include_directories(${SST_ELEMENTS_HOME})
file(GLOB SST_WRAP_HEADERS ${CMAKE_CURRENT_SOURCE_DIR}/src/sst/*.h)
file(GLOB SST_WRAP_SRC ${CMAKE_CURRENT_SOURCE_DIR}/src/sst/*.cpp)
endif()

#MASTODON
target_include_directories(top PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/top/)
target_include_directories(data_mover PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/data_movement/)
target_include_directories(middle PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/middle-racer/)
target_include_directories(bottom PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src/bottom/)

#Final Exec.
if(NOT NOSST)
add_library(mastodon-sst SHARED ${SST_WRAP_SRC} ${SST_WRAP_HEADERS} ${SST_INCLUDE_DIRS} ${SST_CORE_HOME})
endif()
add_executable(mastodon main.cpp)

target_link_libraries(mastodon pugixml top data_mover middle bottom)

if(NOT NOSST)
target_link_libraries(mastodon-sst top data_mover middle bottom pugixml)
endif()

