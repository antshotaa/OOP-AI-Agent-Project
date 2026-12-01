cmake_minimum_required(VERSION 3.25)
project(OopAiAgent LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 26 CACHE STRING "C++ standard (23 or 26)")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(CURL REQUIRED)
find_package(nlohmann_json 3.11 REQUIRED CONFIG)
find_package(SQLite3 REQUIRED)

add_library(agent_core
    src/agent/agent_loop.cpp
    src/agent/loop_detector.cpp
    src/agent/skill_loader.cpp
    src/app/config.cpp
    src/client/http.cpp
    src/client/image.cpp
    src/client/ollama_client.cpp
    src/harness/environment.cpp
    src/harness/evaluators.cpp
    src/harness/harness_runner.cpp
    src/harness/trajectory.cpp
    src/tools/auxiliary_tools.cpp
    src/tools/calc_tool.cpp
    src/tools/exec_tool.cpp
    src/tools/file_manager.cpp
    src/tools/memory_tool.cpp
    src/tools/read_file_tool.cpp
    src/tools/tool_registry.cpp
    src/tools/web_search_tool.cpp
    src/tools/write_file_tool.cpp
)
target_include_directories(agent_core PUBLIC src)
target_link_libraries(agent_core PUBLIC nlohmann_json::nlohmann_json PRIVATE CURL::libcurl SQLite::SQLite3)
if(MSVC)
    target_compile_options(agent_core PUBLIC /utf-8 /EHsc PRIVATE /W4)
else()
    target_compile_options(agent_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(OllamaTest src/main.cpp)
target_link_libraries(OllamaTest PRIVATE agent_core)
add_executable(run_eval benchmark/run_eval.cpp)
target_link_libraries(run_eval PRIVATE agent_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(agent_tests tests/agent_tests.cpp)
    target_link_libraries(agent_tests PRIVATE agent_core)
    add_test(NAME agent_tests COMMAND agent_tests)
    set_tests_properties(agent_tests PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    find_program(NODE_EXECUTABLE NAMES node)
    if(NODE_EXECUTABLE)
        add_test(NAME agent_http_contract COMMAND "${NODE_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/http_contract.mjs" $<TARGET_FILE:OllamaTest>)
        set_tests_properties(agent_http_contract PROPERTIES WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
    endif()
endif()
