cmake_minimum_required(VERSION 3.20)

if (WIN32)

    set(CMAKE_TOOLCHAIN_FILE "C:/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE STRING "")

endif()

project(OllamaTest LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)

set(CMAKE_CXX_STANDARD_REQUIRED ON)

if (MSVC)

    add_compile_options(/utf-8 /EHsc)

endif()

find_package(CURL REQUIRED)

find_package(nlohmann_json CONFIG REQUIRED)

find_package(SQLite3 REQUIRED)

file(GLOB_RECURSE CORE_SRC CONFIGURE_DEPENDS src/*.cpp)

list(REMOVE_ITEM CORE_SRC "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp")

add_library(agent_core STATIC ${CORE_SRC})

target_include_directories(agent_core PUBLIC src)

target_link_libraries(agent_core PUBLIC

    CURL::libcurl

    nlohmann_json::nlohmann_json

    SQLite::SQLite3

)

add_executable(OllamaTest src/main.cpp)

target_link_libraries(OllamaTest PRIVATE agent_core)

add_executable(run_eval benchmark/run_eval.cpp)

target_link_libraries(run_eval PRIVATE agent_core)

enable_testing()

add_executable(run_tests tests/test_main.cpp)

target_link_libraries(run_tests PRIVATE agent_core)

add_test(

    NAME agent_tests

    COMMAND run_tests

    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}

)
