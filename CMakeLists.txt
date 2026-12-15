cmake_minimum_required(VERSION 3.16)
project(MiniC LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(BISON 3.0 REQUIRED)
find_package(FLEX REQUIRED)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/generated)
BISON_TARGET(Parser src/parser/minic.y ${CMAKE_CURRENT_BINARY_DIR}/generated/parser.cpp
  DEFINES_FILE ${CMAKE_CURRENT_BINARY_DIR}/generated/parser.hpp
  COMPILE_FLAGS "-Werror=conflicts-sr -Werror=conflicts-rr")
FLEX_TARGET(Lexer src/lexer/minic.l ${CMAKE_CURRENT_BINARY_DIR}/generated/lexer.cpp)
add_library(minic_core
  src/lexer/lexer.cpp src/parser/driver.cpp src/ast/ast.cpp
  src/semantic/semantic.cpp src/ir/tac.cpp src/ir/cfg.cpp src/backend/backend.cpp src/vm/vm.cpp
  src/ir/cfg_svg.cpp
  ${BISON_Parser_OUTPUTS} ${FLEX_Lexer_OUTPUTS})
target_include_directories(minic_core PUBLIC src PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated)
target_compile_options(minic_core PRIVATE -Wall -Wextra -Wpedantic)
add_executable(minic src/main.cpp)
target_link_libraries(minic PRIVATE minic_core)
include(CTest)
if(BUILD_TESTING)
  add_executable(minic_module_tests tests/module_tests.cpp)
  target_link_libraries(minic_module_tests PRIVATE minic_core)
  add_test(NAME minic_modules COMMAND minic_module_tests)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  add_test(NAME minic_regression COMMAND ${Python3_EXECUTABLE}
    ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_tests.py $<TARGET_FILE:minic>)
endif()
