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
