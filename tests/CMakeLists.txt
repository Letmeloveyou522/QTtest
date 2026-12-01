find_package(Qt6 REQUIRED COMPONENTS Test)

qt_add_executable(tst_bankservice tst_bankservice.cpp)
target_link_libraries(tst_bankservice PRIVATE bank_core Qt6::Test)

add_test(NAME tst_bankservice COMMAND tst_bankservice)
