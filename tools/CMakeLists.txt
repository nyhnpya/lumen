qt_add_executable(lumen-sim lumen-sim/main.cpp)
target_link_libraries(lumen-sim PRIVATE lumen_sim)

qt_add_executable(lumen-cli lumen-cli/main.cpp)
target_link_libraries(lumen-cli PRIVATE lumen_core)
