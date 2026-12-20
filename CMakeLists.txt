cmake_minimum_required(VERSION 3.16)
project(IT4062_Project C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -D_POSIX_C_SOURCE=200809L)

option(ENABLE_COVERAGE "Biên dịch với gcov để đo coverage" OFF)
if(ENABLE_COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

# common/: chỉ có protocol.h, server và client cùng include
include_directories(common)

# --- Server ---
find_package(Threads REQUIRED)
find_package(SQLite3 REQUIRED)
find_package(OpenSSL REQUIRED)
add_executable(server
    server/main.c
    server/net.c
    server/dispatcher.c
    server/db.c
    server/db_user.c
    server/db_booking.c
    server/account.c
    server/timeslot.c
    server/seat.c
)
target_link_libraries(server PRIVATE Threads::Threads SQLite::SQLite3 OpenSSL::Crypto)

# --- Unity (third_party/unity, MIT) ---
add_library(unity STATIC third_party/unity/unity.c)
target_include_directories(unity PUBLIC third_party/unity)

# --- Unit test ---
enable_testing()

# Thêm một test: add_unit_test(test_xxx <các file .c cần test>)
function(add_unit_test name)
    add_executable(${name} tests/unit/${name}.c ${ARGN})
    target_include_directories(${name} PRIVATE server)
    target_link_libraries(${name} PRIVATE unity Threads::Threads SQLite::SQLite3 OpenSSL::Crypto)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endfunction()

add_unit_test(test_timeslot server/timeslot.c)
add_unit_test(test_db
    server/db.c server/db_user.c server/db_booking.c
    server/seat.c server/net.c server/dispatcher.c server/account.c
)
