cmake_minimum_required(VERSION 3.16)
project(sable_watch_bbos10 VERSION 1.0.0 LANGUAGES C CXX)

option(BUILD_TESTS "Build host unit tests" ON)

add_subdirectory(engine)

if(BUILD_TESTS AND NOT CMAKE_CROSSCOMPILING)
    enable_testing()
    # Its own SQLite: the engine library exports only the C API.
    add_executable(test_engine test/test_engine.cpp third_party/sqlite/sqlite3.c)
    target_include_directories(test_engine PRIVATE third_party/sqlite)
    target_compile_features(test_engine PRIVATE cxx_std_17)
    target_compile_definitions(test_engine PRIVATE
        SABLE_VECTORS="${CMAKE_SOURCE_DIR}/test/vectors/frames.txt")
    target_link_libraries(test_engine PRIVATE sable_engine pthread ${CMAKE_DL_LIBS})
    add_test(NAME SableEngineTests COMMAND test_engine)
endif()
