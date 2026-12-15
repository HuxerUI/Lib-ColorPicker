cmake_minimum_required(VERSION 3.20)

if (CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(lib_colorpicker_tests LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)

    if (NOT TARGET HuxerUI::huxerui AND NOT TARGET HuxerUI::huxerui_static)
        find_package(HuxerUI CONFIG REQUIRED COMPONENTS static testing HINTS "$ENV{HUXERUI_HOME}")
    endif ()
    add_subdirectory(.. lib_colorpicker)
    enable_testing()
endif ()

if (TARGET HuxerUI::huxerui_static)
    set(COLORPICKER_TEST_FRAMEWORK HuxerUI::huxerui_static)
else ()
    set(COLORPICKER_TEST_FRAMEWORK HuxerUI::huxerui)
endif ()

if ((ANDROID OR APPLE OR EMSCRIPTEN OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux") AND NOT TARGET HuxerUI::testing)
    find_package(HuxerUI CONFIG QUIET COMPONENTS static testing HINTS "${HUXERUI_HOME}" "$ENV{HUXERUI_HOME}")
endif ()

function(_colorpicker_configure_test_target target_name)
    target_compile_features(${target_name} PRIVATE cxx_std_20)
    set_target_properties(${target_name} PROPERTIES CXX_EXTENSIONS OFF)
    if (WIN32)
        target_compile_definitions(${target_name} PRIVATE NOMINMAX)
    endif ()
    if (EMSCRIPTEN)
        target_link_libraries(${target_name} PRIVATE
                "-sALLOW_MEMORY_GROWTH=1"
                "-sENVIRONMENT=web,node"
                "-sEXPORTED_FUNCTIONS=['_main']"
                "-sMODULARIZE=1"
                "-sEXPORT_ES6=1"
        )
        set_target_properties(${target_name} PROPERTIES SUFFIX ".js")
    endif ()
endfunction()

add_executable(colorpicker_contract_tests colorpicker_contract_tests.cpp)
target_link_libraries(colorpicker_contract_tests PRIVATE HuxerUI::ColorPicker ${COLORPICKER_TEST_FRAMEWORK})
_colorpicker_configure_test_target(colorpicker_contract_tests)

if (TARGET HuxerUI::testing)
    add_executable(colorpicker_ui_tests colorpicker_ui_tests.cpp)
    target_link_libraries(colorpicker_ui_tests PRIVATE HuxerUI::ColorPicker ${COLORPICKER_TEST_FRAMEWORK} HuxerUI::testing)
    _colorpicker_configure_test_target(colorpicker_ui_tests)
    if (COMMAND huxerui_enable_codegen)
        huxerui_enable_codegen(colorpicker_ui_tests)
    endif ()
endif ()

if (EMSCRIPTEN)
    configure_file(web_tests.html "${CMAKE_CURRENT_BINARY_DIR}/web_tests.html" COPYONLY)
    configure_file(web_runner.cjs "${CMAKE_CURRENT_BINARY_DIR}/web_runner.cjs" COPYONLY)
    find_program(COLORPICKER_NODE_EXECUTABLE node)
    if (COLORPICKER_NODE_EXECUTABLE)
        add_test(NAME colorpicker_web_contract
                COMMAND "${COLORPICKER_NODE_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/web_runner.cjs"
                        "${CMAKE_CURRENT_BINARY_DIR}/colorpicker_contract_tests.js")
        if (TARGET colorpicker_ui_tests)
            add_test(NAME colorpicker_web_ui
                    COMMAND "${COLORPICKER_NODE_EXECUTABLE}" "${CMAKE_CURRENT_BINARY_DIR}/web_runner.cjs"
                            "${CMAKE_CURRENT_BINARY_DIR}/colorpicker_ui_tests.js")
        endif ()
    endif ()
elseif (NOT ANDROID AND NOT IOS)
    add_test(NAME colorpicker_contract COMMAND colorpicker_contract_tests)
    if (TARGET colorpicker_ui_tests)
        add_test(NAME colorpicker_ui COMMAND colorpicker_ui_tests)
    endif ()
endif ()
