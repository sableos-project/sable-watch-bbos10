cmake_minimum_required(VERSION 3.16)

add_library(sable_engine SHARED
    ${CMAKE_SOURCE_DIR}/third_party/sqlite/sqlite3.c
    src/protocol.cpp
    src/health_store.cpp
    src/sync_scheduler.cpp
    src/sable_engine.cpp
)

target_compile_features(sable_engine PUBLIC cxx_std_17)

target_compile_definitions(sable_engine PRIVATE
    SQLITE_THREADSAFE=1
    SQLITE_OMIT_LOAD_EXTENSION=1
)

if(QNXNTO)
    target_compile_options(sable_engine PRIVATE -U_GLIBCXX_USE_C99_STDLIB)
    target_link_options(sable_engine PRIVATE
        -static-libstdc++
        -static-libgcc
        -Wl,--exclude-libs,ALL
        -Wl,--version-script=${CMAKE_CURRENT_SOURCE_DIR}/port/sable_engine.map
    )
endif()

target_include_directories(sable_engine
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
        ${CMAKE_SOURCE_DIR}/third_party/sqlite
)

if(UNIX AND NOT QNXNTO)
    target_link_libraries(sable_engine PRIVATE pthread)
endif()

set_target_properties(sable_engine PROPERTIES
    OUTPUT_NAME "sable_engine"
    C_VISIBILITY_PRESET hidden
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
)

if(QNXNTO)
    target_sources(sable_engine PRIVATE src/libstdcxx_compat.cpp)
endif()
