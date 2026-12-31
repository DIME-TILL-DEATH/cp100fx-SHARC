cmake_minimum_required(VERSION 3.18)
project(cp100fx_spring_listen LANGUAGES C)
set(TESTROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(LIB "${TESTROOT}/../../source/modules/spatial")
set(SPRING "${TESTROOT}/../../source/modules/spring")
add_executable(spring_render spring_render.c
    "${SPRING}/fx_reverb_spring_parametric.c" "${SPRING}/fx_reverb_spring_hybrid.c"
    "${LIB}/fx_reverb_legacy_spring.c" "${LIB}/kernels/reverb_legacy_spring.c"
    "${LIB}/kernels/reverb_common.c" "${LIB}/../early_reflections/legacy_time_common.c"
    "${LIB}/../common/legacy_dsp_utils.c")
target_include_directories(spring_render PRIVATE "${LIB}" "${LIB}/kernels" "${SPRING}" "${TESTROOT}")
set_target_properties(spring_render PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
if(MSVC)
    set_property(TARGET spring_render PROPERTY C_STANDARD 11)
    target_compile_options(spring_render PRIVATE /fp:strict /W4)
    target_compile_definitions(spring_render PRIVATE _CRT_SECURE_NO_WARNINGS)
else()
    target_compile_options(spring_render PRIVATE -ffp-contract=off -fno-fast-math -Wall -Wextra -pedantic)
    target_link_libraries(spring_render PRIVATE m)
endif()

# Measured IR regression, also available on Windows. Assertions are explicit
# in the test source and cannot disappear under NDEBUG.
include(CTest)
if(BUILD_TESTING)
    add_executable(spring_ir_check "${TESTROOT}/tests/test_spring_measured.c"
        "${SPRING}/fx_reverb_spring_hybrid.c")
    target_include_directories(spring_ir_check PRIVATE "${LIB}" "${LIB}/kernels" "${SPRING}" "${TESTROOT}")
    set_target_properties(spring_ir_check PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED YES C_EXTENSIONS NO)
    if(MSVC)
        set_property(TARGET spring_ir_check PROPERTY C_STANDARD 11)
        target_compile_options(spring_ir_check PRIVATE /fp:strict /W4)
    else()
        target_compile_options(spring_ir_check PRIVATE -ffp-contract=off -fno-fast-math -Wall -Wextra -pedantic)
        target_link_libraries(spring_ir_check PRIVATE m)
    endif()
    add_test(NAME spring_measured_ir COMMAND spring_ir_check)
endif()
