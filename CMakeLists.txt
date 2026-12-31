cmake_minimum_required(VERSION 3.20)
project(keymatrix C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(KMX_BUILD_TESTS "Build unit tests" ON)
option(KMX_BUILD_TOOLS "Build offline verification & acoustic calibration tool" ON)
option(KMX_ENABLE_SANITIZERS "Enable ASan + UBSan (Linux GCC/Clang)" OFF)
option(KMX_BUILD_WEB "Build Emscripten WebAssembly module" OFF)

if (CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(-Wall -Wextra -Werror)
    if (KMX_ENABLE_SANITIZERS)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    endif()
endif()

set(KMX_CORE_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_voice.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_gen.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_chop.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_fx.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_storage.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_gfx.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_ui.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/core/kmx_engine.c"
)

add_library(kmx_core STATIC ${KMX_CORE_SOURCES})
target_include_directories(kmx_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/core/include"
    "${CMAKE_CURRENT_SOURCE_DIR}/hal"
)
if (UNIX AND NOT EMSCRIPTEN)
    target_link_libraries(kmx_core PUBLIC m)
endif()

if (NOT EMSCRIPTEN AND NOT KMX_BUILD_WEB)
    add_library(kmx_hal_test STATIC
        "${CMAKE_CURRENT_SOURCE_DIR}/platform/test/kmx_hal_test.c"
    )
    target_include_directories(kmx_hal_test PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/hal"
        "${CMAKE_CURRENT_SOURCE_DIR}/core/include"
    )

    if (KMX_BUILD_TESTS)
        enable_testing()
        function(kmx_add_test name src)
            add_executable(${name} "${CMAKE_CURRENT_SOURCE_DIR}/${src}")
            target_link_libraries(${name} PRIVATE kmx_core kmx_hal_test)
            if (UNIX AND NOT APPLE)
                target_link_libraries(${name} PRIVATE m)
            endif()
            add_test(NAME ${name} COMMAND ${name})
        endfunction()

        kmx_add_test(test_kmx_dsp_synth  tests/unit/test_kmx_dsp_synth.c)
        kmx_add_test(test_kmx_seq_stack  tests/unit/test_kmx_seq_stack.c)
        kmx_add_test(test_kmx_perf_audio tests/unit/test_kmx_perf_audio.c)
    endif()

    if (KMX_BUILD_TOOLS)
        add_executable(kmx_verify "${CMAKE_CURRENT_SOURCE_DIR}/tools/kmx_verify.c")
        target_link_libraries(kmx_verify PRIVATE kmx_core kmx_hal_test)
        if (UNIX AND NOT APPLE)
            target_link_libraries(kmx_verify PRIVATE m)
        endif()
        set_target_properties(kmx_verify PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/tools")
    endif()
endif()

if (EMSCRIPTEN OR KMX_BUILD_WEB)
    add_executable(keymatrix_web "${CMAKE_CURRENT_SOURCE_DIR}/platform/web/main_web.c")
    target_include_directories(keymatrix_web PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/hal")
    target_link_libraries(keymatrix_web PRIVATE kmx_core)
    set_target_properties(keymatrix_web PROPERTIES OUTPUT_NAME "keymatrix" SUFFIX ".js")
    target_link_options(keymatrix_web PRIVATE
        "-sMODULARIZE=1"
        "-sEXPORT_NAME=KeyMatrixModule"
        "-sALLOW_MEMORY_GROWTH=1"
        "-sEXPORTED_FUNCTIONS=['_malloc','_free','_kmx_web_init','_kmx_web_process','_kmx_web_service','_kmx_web_render','_kmx_web_fb_rgba','_kmx_web_button','_kmx_web_key','_kmx_web_encoder','_kmx_web_btn_led','_kmx_web_key_led']"
        "-sEXPORTED_RUNTIME_METHODS=['HEAPF32','HEAPU8']"
    )
endif()
