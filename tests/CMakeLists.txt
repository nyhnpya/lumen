qt_add_executable(tst_packet tst_packet.cpp)
target_link_libraries(tst_packet PRIVATE lumen_core Qt6::Test)
add_test(NAME tst_packet COMMAND tst_packet)

qt_add_executable(tst_lan tst_lan.cpp)
target_link_libraries(tst_lan PRIVATE lumen_sim lumen_platform Qt6::Test)
add_test(NAME tst_lan COMMAND tst_lan)

# Through Lumen Hub, end to end. Runs only with LUMEN_HUB_BINARY set to a lumen-hub build.
qt_add_executable(tst_hub tst_hub.cpp)
target_link_libraries(tst_hub PRIVATE lumen_sim lumen_core Qt6::Test)
add_test(NAME tst_hub COMMAND tst_hub)
