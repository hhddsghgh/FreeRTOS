cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME sensor)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for ASM and C languages
enable_language(C ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

file(GLOB USER_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/user/Src/*.c"
)

set(FREERTOS_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Source/croutine.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Source/event_groups.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Source/list.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Source/queue.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Source/stream_buffer.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Source/tasks.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Source/timers.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Portable/GCC/ARM_CM3/port.c
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Portable/MemMang/heap_4.c
)

target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    ${USER_SOURCES}
    ${FREERTOS_SOURCES}
)

target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/user
    ${CMAKE_CURRENT_SOURCE_DIR}/user/Inc
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/include
    ${CMAKE_CURRENT_SOURCE_DIR}/RTOS/Portable/GCC/ARM_CM3
)

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)

# CMake resolves the compiler to its absolute path, while the toolchain file
# intentionally keeps the auxiliary tool names generic. Derive objcopy from
# the compiler location so builds work even when arm-none-eabi-objcopy is not
# on the process PATH.
get_filename_component(ARM_TOOLCHAIN_BIN_DIR "${CMAKE_C_COMPILER}" DIRECTORY)
if(WIN32)
    set(ARM_OBJCOPY "${ARM_TOOLCHAIN_BIN_DIR}/arm-none-eabi-objcopy.exe")
else()
    set(ARM_OBJCOPY "${ARM_TOOLCHAIN_BIN_DIR}/arm-none-eabi-objcopy")
endif()

add_custom_command(TARGET ${CMAKE_PROJECT_NAME} POST_BUILD
    COMMAND "${ARM_OBJCOPY}" -O ihex $<TARGET_FILE:${CMAKE_PROJECT_NAME}> ${CMAKE_PROJECT_NAME}.hex
    COMMENT "Generating HEX file"
)
