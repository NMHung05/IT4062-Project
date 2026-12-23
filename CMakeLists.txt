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
add_library(server_core STATIC
    server/net.c
    server/timer.c
    server/watch.c
    server/waitlist.c
    server/dispatcher.c
    server/db.c
    server/db_user.c
    server/db_booking.c
    server/account.c
    server/timeslot.c
    server/seat.c
    server/booking.c
)
target_link_libraries(server_core PUBLIC Threads::Threads SQLite::SQLite3 OpenSSL::Crypto)
target_include_directories(server_core PUBLIC server)

add_executable(server server/main.c)
target_link_libraries(server PRIVATE server_core)

# --- Client ---
add_library(client_core STATIC client/conn.c)
target_include_directories(client_core PUBLIC client)

add_executable(client client/main.c)
target_link_libraries(client PRIVATE client_core)

# --- Web ---
add_executable(web web/main.c web/http.c web/session.c web/page.c server/timeslot.c)
target_include_directories(web PRIVATE server)
target_link_libraries(web PRIVATE Threads::Threads)

# --- Công cụ thử tranh chấp và chịu tải ---
add_executable(stress tools/stress.c)
target_link_libraries(stress PRIVATE Threads::Threads)

# --- Unity (third_party/unity, MIT) ---
add_library(unity STATIC third_party/unity/unity.c)
target_include_directories(unity PUBLIC third_party/unity)

# --- Unit test ---
enable_testing()

# Thêm một test: add_unit_test(test_xxx)
function(add_unit_test name)
    add_executable(${name} tests/unit/${name}.c)
    target_link_libraries(${name} PRIVATE server_core client_core unity)
    add_test(NAME ${name} COMMAND ${name} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
endfunction()

add_unit_test(test_timeslot)
add_unit_test(test_db)
add_unit_test(test_account)
add_unit_test(test_seat)
add_unit_test(test_booking)
add_unit_test(test_watch)
add_unit_test(test_waitlist)
add_unit_test(test_conn)

# --- Integration test: chạy server thật trong thư mục build, với DB riêng ---
file(COPY data/schema.sql data/seed.sql DESTINATION ${CMAKE_BINARY_DIR}/itest/data)
add_executable(test_server tests/integration/test_server.c)
target_link_libraries(test_server PRIVATE unity)
add_dependencies(test_server server)
add_test(NAME test_server COMMAND test_server ${CMAKE_BINARY_DIR})
