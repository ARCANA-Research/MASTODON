cmake_minimum_required(VERSION 3.16)

project(MASTODON-BottomStack LANGUAGES CXX)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# ============================================================
# C++ Configuration
# ============================================================

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(OpenMP REQUIRED)

# ============================================================
# Device Models (User-selectable)
# ============================================================

set(RERAM_DEVICE_MODEL "Academic_ReRAM_A"
    CACHE STRING "ReRAM model")

set(MTJ_DEVICE_MODEL "Academic_MTJ_A"
    CACHE STRING "MTJ model")

set(PCM_DEVICE_MODEL "Academic_PCM_A"
    CACHE STRING "PCM model")

# ============================================================
# MASTODON-BottomStack Library
# ============================================================

add_library(MASTODON-BottomStack STATIC

    src/array.cpp
    src/array_interface.cpp
    src/interconnect.cpp
    src/cell.cpp
    src/reconfig_sense_amp.cpp
    src/parse_config.cpp
    src/device_models/device_${RERAM_DEVICE_MODEL}.cpp
    src/device_models/device_${MTJ_DEVICE_MODEL}.cpp
    src/device_models/device_${PCM_DEVICE_MODEL}.cpp
)

target_include_directories(MASTODON-BottomStack
    PUBLIC
        ${PROJECT_SOURCE_DIR}/include
)

target_compile_definitions(MASTODON-BottomStack
    PUBLIC
        ${RERAM_DEVICE_MODEL}
        ${MTJ_DEVICE_MODEL}
        ${PCM_DEVICE_MODEL}
)

target_compile_options(MASTODON-BottomStack
	PRIVATE
	-Wall
	-Wextra
	-Wpedantic
)

target_link_libraries(MASTODON-BottomStack
    PUBLIC
        OpenMP::OpenMP_CXX
)

# ============================================================
# Experiments
# ============================================================

set(EXPERIMENTS
    minimum_MAGIC_voltage
    minimum_OSCAR_voltage
    OSCAR_NOR_energy
    dynamic_voltage_tuning
    # Add new experiments here
)

# ============================================================
# Create Executables
# ============================================================

foreach(EXPERIMENT IN LISTS EXPERIMENTS)

    add_executable(${EXPERIMENT}
        experiments/${EXPERIMENT}.cpp
    )

    target_link_libraries(${EXPERIMENT}
        PRIVATE MASTODON-BottomStack
    )

endforeach()