cmake_minimum_required(VERSION 3.16)
project(SoulAndroid VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

# Platform detection
if(WIN32)
    set(SOUL_PLATFORM "Windows")
    add_definitions(-DWIN32 -D_WIN32 -D_WINDOWS)
elseif(UNIX AND NOT APPLE)
    set(SOUL_PLATFORM "Linux")
    add_definitions(-DLINUX)
elseif(APPLE)
    set(SOUL_PLATFORM "macOS")
    add_definitions(-DMACOS)
endif()

message(STATUS "Building Soul Android for ${SOUL_PLATFORM}")

# Source files
set(CORE_SOURCES
    source/core/emulation_engine.c
    source/core/graphics_engine.c
    source/core/input_handler.c
    source/core/network_manager.c
    source/core/sensor_emulator.c
    source/core/filesystem_bridge.c
    source/core/adb_integration.c
    source/core/instance_store.c
)

set(NATIVE_SOURCES
    source/native/main.c
)

# Create library
add_library(soul_core STATIC ${CORE_SOURCES})
target_include_directories(soul_core PUBLIC source/core)

# Platform-specific settings
if(WIN32)
    target_link_libraries(soul_core ws2_32 winmm)
    if(MINGW)
        target_link_libraries(soul_core -static-libgcc -static-libstdc++)
    endif()
else()
    target_link_libraries(soul_core pthread m)
endif()

# Main executable (GUI)
add_executable(soul_android ${NATIVE_SOURCES})
target_link_libraries(soul_android soul_core)

if(WIN32)
    # Windows GUI executable
    set_target_properties(soul_android PROPERTIES
        WIN32_EXECUTABLE TRUE
        OUTPUT_NAME "SoulAndroid"
    )
    target_link_libraries(soul_android comctl32 shell32)
endif()

# Console executable - with proper linking
add_executable(soul_android_cli ${NATIVE_SOURCES})
target_link_libraries(soul_android_cli soul_core)
target_compile_definitions(soul_android_cli PRIVATE CONSOLE_MODE)
set_target_properties(soul_android_cli PROPERTIES OUTPUT_NAME "soul")

if(WIN32)
    # CLI also needs these on Windows
    target_link_libraries(soul_android_cli comctl32 shell32)
endif()

# Install targets
install(TARGETS soul_android soul_android_cli
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)
