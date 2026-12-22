cmake_minimum_required(VERSION 3.18)

project(c_protocol_parser_kit VERSION 1.0.0 LANGUAGES C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

option(PROTO_BUILD_TESTS "Build Unity host unit tests" ON)
option(PROTO_ENABLE_SANITIZERS "Enable ASan and UBSan (GCC/Clang)" OFF)

add_library(proto_parser STATIC
    src/crc16.c
    src/ring_buffer.c
    src/protocol_parser.c
)

target_include_directories(proto_parser
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

if(MSVC)
    target_compile_options(proto_parser PRIVATE /W4 /WX)
else()
    target_compile_options(proto_parser PRIVATE
        -Wall
        -Wextra
        -Wpedantic
        -Werror
        -Wshadow
        -Wconversion
        -Wstrict-prototypes
    )
    if(PROTO_ENABLE_SANITIZERS)
        target_compile_options(proto_parser PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(proto_parser PUBLIC -fsanitize=address,undefined)
    endif()
endif()

if(PROTO_BUILD_TESTS)
    include(CTest)
    include(FetchContent)

    set(UNITY_EXTENSION_FIXTURE OFF CACHE BOOL "" FORCE)
    set(UNITY_EXTENSION_MEMORY OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        unity
        GIT_REPOSITORY https://github.com/ThrowTheSwitch/Unity.git
        GIT_TAG v2.6.0
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(unity)

    function(proto_add_unity_test target_name source_file)
        add_executable(${target_name} ${source_file})
        target_link_libraries(${target_name} PRIVATE proto_parser unity)
        if(MSVC)
            target_compile_options(${target_name} PRIVATE /W4 /WX)
        else()
            target_compile_options(${target_name} PRIVATE
                -Wall
                -Wextra
                -Wpedantic
                -Werror
                -Wshadow
                -Wconversion
                -Wstrict-prototypes
            )
        endif()
        add_test(NAME ${target_name} COMMAND ${target_name})
    endfunction()

    proto_add_unity_test(test_crc16 tests/test_crc16.c)
    proto_add_unity_test(test_ring_buffer tests/test_ring_buffer.c)
    proto_add_unity_test(test_protocol_parser tests/test_protocol_parser.c)
endif()
