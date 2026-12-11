CPMAddPackage("gh:boost-ext/ut@2.3.1")
include(CTest)

# generate a source file and build it to verify syntax
file(GLOB_RECURSE HEADER_FILES "${INCLUDES}/*.hpp")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/compilation_test.cpp" "")
foreach(HEADER_FILE ${HEADER_FILES})
    file(RELATIVE_PATH FILE_RELATIVE_PATH
        ${INCLUDES} ${HEADER_FILE}
    )
    file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/compilation_test.cpp"
        "#include \"${FILE_RELATIVE_PATH}\" // IWYU pragma: keep\n"
    )
endforeach()

add_library(${PROJECT_NAME}-build-test OBJECT
    ${CMAKE_CURRENT_BINARY_DIR}/compilation_test.cpp
)
target_link_libraries(${PROJECT_NAME}-build-test
    PUBLIC
        ${PROJECT_NAME}
)

add_executable(${PROJECT_NAME}-test)
target_sources(${PROJECT_NAME}-test
    PRIVATE
        test_framework.hpp
        main.cpp
        descriptor.cpp
        descriptor_view.cpp
        descriptor_validation.cpp
        formatter.cpp
        imported_descriptor.cpp
        item.cpp
        keyboard.cpp
        lamparray.cpp
        mouse.cpp
        opaque.cpp
        report_bitset.cpp
        call_state_control.cpp
        counted_buffer.cpp
        main_items.cpp
        gamepad.cpp
)
target_link_libraries(${PROJECT_NAME}-test
    PRIVATE
        ${PROJECT_NAME}-build-test
        ut
)
add_test(NAME ${PROJECT_NAME}-test COMMAND ${PROJECT_NAME}-test)

# Runtime parsing of invalid descriptors without exceptions and with NDEBUG,
# where failed checks don't stop the execution, checked for memory errors.
add_executable(${PROJECT_NAME}-test-noexcept parsing_without_exceptions.cpp)
target_link_libraries(${PROJECT_NAME}-test-noexcept PRIVATE ${PROJECT_NAME})
target_compile_definitions(${PROJECT_NAME}-test-noexcept PRIVATE NDEBUG)
target_compile_options(${PROJECT_NAME}-test-noexcept PRIVATE
    $<IF:$<CXX_COMPILER_ID:MSVC>,/EHs-c-,-fno-exceptions>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-fsanitize=address>
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-fno-omit-frame-pointer>
)
target_link_options(${PROJECT_NAME}-test-noexcept PRIVATE
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-fsanitize=address>
)
add_test(NAME ${PROJECT_NAME}-test-noexcept COMMAND ${PROJECT_NAME}-test-noexcept)

# Negative compile-time tests: each target below must fail to build.
# EXCLUDE_FROM_ALL keeps them out of the default `all` target; the matching
# ctest entry builds the target on demand and expects that build to fail.
function(hid_rp_add_compile_fail_test NAME)
    add_executable(${NAME} EXCLUDE_FROM_ALL "compile_fail/${NAME}.cpp")
    target_link_libraries(${NAME} PRIVATE ${PROJECT_NAME})
    add_test(NAME ${NAME}
        COMMAND ${CMAKE_COMMAND} --build ${CMAKE_BINARY_DIR} --target ${NAME} --config $<CONFIG>
    )
    set_tests_properties(${NAME} PROPERTIES WILL_FAIL TRUE)
endfunction()

hid_rp_add_compile_fail_test(report_bitset_duplicate_usage)
hid_rp_add_compile_fail_test(report_bitset_usage_not_in_set)
hid_rp_add_compile_fail_test(item_value_overflow)
hid_rp_add_compile_fail_test(descriptor_check_without_exceptions)
target_compile_definitions(descriptor_check_without_exceptions PRIVATE NDEBUG)
target_compile_options(descriptor_check_without_exceptions PRIVATE
    $<IF:$<CXX_COMPILER_ID:MSVC>,/EHs-c-,-fno-exceptions>
)

# https://gcc.gnu.org/onlinedocs/gcc/Warning-Options.html
# https://embeddedartistry.com/blog/2023/09/20/leveraging-your-toolchain-to-improve-security/
target_link_options(${PROJECT_NAME}-build-test
    PUBLIC
        #-fsanitize=address
        -fsanitize=signed-integer-overflow
        -fsanitize=bounds
)
target_compile_options(${PROJECT_NAME}-build-test
    PUBLIC
        -ftrivial-auto-var-init=pattern
        -fstack-protector-all
        #-fsanitize=address
        -fno-omit-frame-pointer
        #-fsanitize=undefined
        -fsanitize=signed-integer-overflow
        -fsanitize=bounds
        -Wall
        -Wextra
        -Werror
        -Wformat=2
        -Wsign-conversion
        -Wuninitialized
        -Wcast-qual
        -Wshadow
        -Wimplicit-fallthrough
        -Wfloat-equal
        -Wstack-protector
        $<$<CXX_COMPILER_ID:GNU>:
            -fconcepts-diagnostics-depth=20
            #-fanalyzer
            -Wshift-overflow=2
            -Warray-bounds=2
            -Wstringop-overflow=4
            -Wuse-after-free=3
            -Wformat-overflow=2
            -Wformat-truncation=2
            -Wformat-signedness
            -Wlogical-op
            -Wduplicated-cond
            -Wduplicated-branches
            #-Wswitch-default
            -Wcast-align=strict
        >
        $<$<CXX_COMPILER_ID:Clang>:
            -Wshift-sign-overflow
            -Warray-bounds-pointer-arithmetic
            -Wformat-type-confusion
            -Wcast-align
            -Wconditional-uninitialized
            -Wloop-analysis
            -Wtautological-constant-in-range-compare
            -Wcomma
            -Wassign-enum
            -Wunreachable-code-aggressive
        >
)

# clang-tidy runs on Clang builds when it's available
option(HID_RP_REQUIRE_CLANG_TIDY "hid-rp: fail Clang builds when clang-tidy isn't found" OFF)
if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    set(CLANG_TIDY_REQUIRED)
    if(HID_RP_REQUIRE_CLANG_TIDY)
        set(CLANG_TIDY_REQUIRED REQUIRED)
    endif()
    find_program(CLANG_TIDY_EXE NAMES "clang-tidy" "clang-tidy-20" ${CLANG_TIDY_REQUIRED})
    if(NOT CLANG_TIDY_EXE)
        message(STATUS "hid-rp: clang-tidy not found, static analysis is skipped")
    endif()
endif()
if (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CLANG_TIDY_EXE)
    set_target_properties(${PROJECT_NAME}-build-test
        PROPERTIES
            CXX_CLANG_TIDY "${CLANG_TIDY_EXE}"
    )

    # misc-include-cleaner only checks the main file of a translation unit,
    # so check each library header (except the generated usage pages) on its own
    file(GLOB_RECURSE LIBRARY_HEADERS "${INCLUDES}/*.hpp")
    list(FILTER LIBRARY_HEADERS EXCLUDE REGEX "/hid/page/")
    foreach(HEADER ${LIBRARY_HEADERS})
        file(RELATIVE_PATH HEADER_NAME ${INCLUDES} ${HEADER})
        add_test(NAME include-cleaner/${HEADER_NAME}
            COMMAND ${CLANG_TIDY_EXE} --checks=-*,misc-include-cleaner --warnings-as-errors=*
                --quiet ${HEADER} --
                -x c++-header -std=c++20 -I${INCLUDES}
                "-I$<JOIN:$<TARGET_PROPERTY:bitfilled,INTERFACE_INCLUDE_DIRECTORIES>,;-I>"
            COMMAND_EXPAND_LISTS
        )
    endforeach()
endif()
