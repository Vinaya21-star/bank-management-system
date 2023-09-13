cmake_minimum_required(VERSION 3.20)
project(bank_management_system CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

option(ASAN "Address and undefined behaviour checks" OFF)
if(ASAN)
  # Without no-sanitize-recover, undefined behaviour is only printed and the
  # test still passes.
  add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -g)
  add_link_options(-fsanitize=address,undefined)
endif()

include(FetchContent)
FetchContent_Declare(googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG v1.14.0)
FetchContent_MakeAvailable(googletest)

enable_testing()
include(GoogleTest)

add_library(bank_core
  src/account.cpp
  src/bank.cpp
  src/current_account.cpp
  src/menu.cpp
  src/money.cpp
  src/record.cpp
  src/savings_account.cpp
  src/storage.cpp
  src/transaction.cpp)
target_include_directories(bank_core PUBLIC include)

add_executable(bank src/main.cpp)
target_link_libraries(bank PRIVATE bank_core)

add_executable(tests
  tests/account_test.cpp
  tests/bank_test.cpp
  tests/menu_test.cpp
  tests/money_test.cpp
  tests/parse_test.cpp
  tests/program_test.cpp
  tests/record_test.cpp
  tests/storage_test.cpp
  tests/third_account_type_test.cpp)
target_link_libraries(tests PRIVATE bank_core GTest::gtest_main)
# program_test runs the real program, so it has to be built and found.
add_dependencies(tests bank)
target_compile_definitions(tests PRIVATE BANK_PROGRAM="$<TARGET_FILE:bank>")
gtest_discover_tests(tests)
