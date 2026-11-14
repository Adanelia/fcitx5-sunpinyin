cmake_minimum_required(VERSION 3.16)
project(fcitx5-sunpinyin VERSION 5.1.13)

set(REQUIRED_FCITX_VERSION 5.1.13)

find_package(PkgConfig REQUIRED)
find_package(Fcitx5Core ${REQUIRED_FCITX_VERSION} REQUIRED)
find_package(Fcitx5Module REQUIRED COMPONENTS Punctuation)
find_package(Gettext REQUIRED)
include(FeatureSummary)
include(GNUInstallDirs)

option(ENABLE_TEST "Build Test" On)
option(ENABLE_COVERAGE "Build the project with gcov support (Need ENABLE_TEST=On)" Off)

if (NOT DEFINED SUNPINYIN_TARGET)
    pkg_check_modules(Sunpinyin IMPORTED_TARGET "sunpinyin-2.0>=2.0.4" REQUIRED)
    set(SUNPINYIN_TARGET PkgConfig::Sunpinyin)
endif()

include("${FCITX_INSTALL_CMAKECONFIG_DIR}/Fcitx5Utils/Fcitx5CompilerSettings.cmake")

add_subdirectory(src)
add_subdirectory(data)
add_subdirectory(po)

if (ENABLE_TEST)
    find_package(Fcitx5Module REQUIRED COMPONENTS TestFrontend)
    enable_testing()
    add_subdirectory(test)

    if (ENABLE_COVERAGE)
        add_custom_target(coverage
                        COMMAND "${CMAKE_CTEST_COMMAND}"
                        COMMAND lcov --gcov-tool "${GCOV_TOOL}" --no-external --capture --directory ./ -b "${CMAKE_CURRENT_SOURCE_DIR}" --output-file coverage.info
                        COMMAND genhtml coverage.info --output-directory "coverage_pages"
                        WORKING_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR})
    endif()
endif ()

fcitx5_translate_desktop_file(org.fcitx.Fcitx5.Addon.Sunpinyin.metainfo.xml.in
                              org.fcitx.Fcitx5.Addon.Sunpinyin.metainfo.xml XML)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/org.fcitx.Fcitx5.Addon.Sunpinyin.metainfo.xml" DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
feature_summary(WHAT ALL FATAL_ON_MISSING_REQUIRED_PACKAGES)
