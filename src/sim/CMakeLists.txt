# Simulated LIFX devices, shared by the tests and the lumen-sim tool.
qt_add_library(lumen_sim STATIC FakeBulb.h FakeBulb.cpp)
target_include_directories(lumen_sim PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
target_link_libraries(lumen_sim PUBLIC lumen_core)
