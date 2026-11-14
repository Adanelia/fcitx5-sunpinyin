
configure_file(testdir.h.in ${CMAKE_CURRENT_BINARY_DIR}/testdir.h @ONLY)
include_directories(${CMAKE_CURRENT_BINARY_DIR})

add_subdirectory(addon)
add_subdirectory(inputmethod)
add_executable(testsunpinyin testsunpinyin.cpp)
target_link_libraries(testsunpinyin Fcitx5::Core Fcitx5::Module::TestFrontend)
add_dependencies(testsunpinyin copy-addon copy-im)
add_test(testsunpinyin testsunpinyin)
