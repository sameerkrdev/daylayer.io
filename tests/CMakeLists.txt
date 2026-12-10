# SPDX-License-Identifier: GPL-3.0-or-later
function(daylayer_add_test name)
    qt_add_executable(${name} unit/${name}.cpp)
    target_include_directories(${name} PRIVATE ${PROJECT_SOURCE_DIR}/app)
    target_link_libraries(${name} PRIVATE daylayer_core daylayer_warnings Qt6::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

daylayer_add_test(test_command_registry)
daylayer_add_test(test_request)
daylayer_add_test(test_bench_stats)
daylayer_add_test(test_crop)
daylayer_add_test(test_frame)

if(LINUX)
    daylayer_add_test(test_portal)
    target_sources(test_portal PRIVATE ${PROJECT_SOURCE_DIR}/platform/linux/portal.cpp)
    target_link_libraries(test_portal PRIVATE Qt6::DBus)

    daylayer_add_test(test_markup_painter)
    target_sources(test_markup_painter PRIVATE ${PROJECT_SOURCE_DIR}/app/markup_painter.cpp)
    target_link_libraries(test_markup_painter PRIVATE Qt6::Gui)
endif()
