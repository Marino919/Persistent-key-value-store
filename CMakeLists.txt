cmake_minimum_required(VERSION 3.16)
project(Persistent_key_value_store C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(SANITIZE "Build with AddressSanitizer and UBSan" ON)

# The store itself: every .c file in src/
file(GLOB KV_SOURCES CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/src/*.c")

add_library(kvstore STATIC ${KV_SOURCES}
        src/command_processor.c
        src/optimize_log.c
        src/endian.c)
target_include_directories(kvstore PUBLIC "${CMAKE_SOURCE_DIR}/include")
target_compile_options(kvstore PUBLIC -Wall -Wextra -Wpedantic -g -Werror=incompatible-pointer-types)

if(SANITIZE)
    target_compile_options(kvstore PUBLIC -fsanitize=address,undefined)
    target_link_options(kvstore PUBLIC -fsanitize=address,undefined)
endif()

# The terminal app
add_executable(kv main.c
        include/kv_basic.h
        include/command_processor.h
        include/optimize_log.h
        include/endian.h
        src/endian.c
        include/log_command.h
        src/log_command.c
        include/crc32.h
        src/crc32.c
        include/server_helpers.h
        src/server_helpers.c
)
target_link_libraries(kv PRIVATE kvstore)

# The random stress test (only built once stress.c exists)
if(EXISTS "${CMAKE_SOURCE_DIR}/stress.c")
    add_executable(stress stress.c
            stress.c
            include/crc32.h
            src/crc32.c)
    target_link_libraries(stress PRIVATE kvstore)
endif()