# Benchmark helper for bench/run.py. Built with the tests, never installed.
add_executable(lullaby-bench viewport.cpp)
target_link_libraries(lullaby-bench PRIVATE libsynfig)
target_include_directories(lullaby-bench PRIVATE ${CMAKE_SOURCE_DIR}/synfig-core/src)
