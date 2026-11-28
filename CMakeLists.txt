cmake_minimum_required(VERSION 3.14)
project(cui_beam VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
include(GNUInstallDirs)

# Sanitized builds, for the gate. Directory-wide, not per target: a sanitized
# static library linked into an unsanitized executable fails to link.
option(CUI_BEAM_SANITIZE "Build every target with ASan and UBSan" OFF)
if(CUI_BEAM_SANITIZE AND NOT MSVC)
    add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all)
    add_link_options(-fsanitize=address,undefined)
endif()

# Where CUI comes from, in this order:
#   - a CUI the host app already has (cui::cui, from add_subdirectory or an
#     installed package) — never configure a second copy;
#   - the CUI source tree CUI_BEAM_CUI_DIR points at;
#   - an installed CUI, found with find_package(cui).
# With no -D at all, three layouts are found without help: a CUI checkout
# vendored INSIDE this repo (vendor/CUI, the CI layout), a vendored CUI beside
# the extension (../vendor/CUI, the dsaudio layout), or this extension inside
# a CUI checkout (../..).
set(CUI_BEAM_CUI_DIR "" CACHE PATH "Path to the CUI source tree this library links")
if(NOT TARGET cui::cui)
    if(NOT CUI_BEAM_CUI_DIR)
        foreach(_cui_beam_candidate
                "${CMAKE_CURRENT_SOURCE_DIR}/vendor/CUI"
                "${CMAKE_CURRENT_SOURCE_DIR}/../vendor/CUI"
                "${CMAKE_CURRENT_SOURCE_DIR}/../..")
            if(EXISTS "${_cui_beam_candidate}/CMakeLists.txt")
                set(CUI_BEAM_CUI_DIR "${_cui_beam_candidate}" CACHE PATH
                    "Path to the CUI source tree this library links" FORCE)
                break()
            endif()
        endforeach()
    endif()
    if(CUI_BEAM_CUI_DIR AND EXISTS "${CUI_BEAM_CUI_DIR}/CMakeLists.txt")
        set(CUI_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(CUI_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        add_subdirectory("${CUI_BEAM_CUI_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/cui")
    else()
        message(STATUS
            "cui-beam: no CUI source tree at vendor/CUI, ../vendor/CUI or ../..; trying an installed cui")
        find_package(cui CONFIG REQUIRED)
    endif()
endif()

add_library(cui_beam STATIC src/cui_beam.c)
add_library(cui::beam ALIAS cui_beam)
target_include_directories(cui_beam PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
target_link_libraries(cui_beam PUBLIC cui::cui)
if(NOT WIN32)
    target_link_libraries(cui_beam PUBLIC m)
endif()
if(APPLE)
    target_link_libraries(cui_beam PUBLIC "-framework CoreFoundation")
endif()
if(MSVC)
    target_compile_options(cui_beam PRIVATE /utf-8)
endif()

option(CUI_BEAM_BUILD_EXAMPLES "Build the example app" ON)
option(CUI_BEAM_BUILD_TESTS "Build the tests" ON)

if(CUI_BEAM_BUILD_EXAMPLES)
    if(EXISTS "${CUI_BEAM_CUI_DIR}/cmake/CuiApp.cmake" OR TARGET cui::cui)
        # CuiApp.cmake bundles the window and the icon; it comes with CUI's
        # source tree, not with a plain find_package(cui) from a minimal install.
        find_file(_cui_beam_app_cmake CuiApp.cmake
                  PATHS "${CUI_BEAM_CUI_DIR}/cmake" NO_DEFAULT_PATH)
        if(_cui_beam_app_cmake)
            include(${_cui_beam_app_cmake})
            add_executable(cui_beam_demo examples/beam_demo.c)
            target_link_libraries(cui_beam_demo PRIVATE cui_beam)
            if(COMMAND cui_app_target)
                cui_app_target(cui_beam_demo)
            endif()
        endif()
    endif()
endif()

# Headless PNG of one chip: no window, no GPU, no network.
option(CUI_BEAM_BUILD_TOOLS "Build the headless renderer" ON)
if(CUI_BEAM_BUILD_TOOLS)
    add_executable(cui_beam_render tools/render_beam.c)
    target_link_libraries(cui_beam_render PRIVATE cui_beam)
endif()

if(CUI_BEAM_BUILD_TESTS)
    enable_testing()
    add_executable(cui_beam_logic_test tests/test_beam_logic.c)
    target_include_directories(cui_beam_logic_test PRIVATE src)
    target_link_libraries(cui_beam_logic_test PRIVATE cui_beam)
    add_test(NAME logic COMMAND cui_beam_logic_test)

    add_executable(cui_beam_render_test tests/test_beam_render.c)
    target_link_libraries(cui_beam_render_test PRIVATE cui_beam)
    add_test(NAME render COMMAND cui_beam_render_test)
endif()

install(TARGETS cui_beam EXPORT cui_beamTargets ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR})
install(DIRECTORY include/cui DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
install(EXPORT cui_beamTargets NAMESPACE cui_beam::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cui_beam)

include(CMakePackageConfigHelpers)
configure_package_config_file(
    cmake/cui_beamConfig.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/cui_beamConfig.cmake
    INSTALL_DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cui_beam)
write_basic_package_version_file(${CMAKE_CURRENT_BINARY_DIR}/cui_beamConfigVersion.cmake
                                 VERSION ${PROJECT_VERSION} COMPATIBILITY SameMajorVersion)
install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/cui_beamConfig.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/cui_beamConfigVersion.cmake
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cui_beam)
