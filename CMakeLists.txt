cmake_minimum_required(VERSION 3.5)
project(coalesced_hashmap_test)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

include_directories(.)

# Do not force -DNDEBUG or a fixed optimization level globally. Debug builds
# keep assert(); Release/RelWithDebInfo get the usual CMake NDEBUG flags.

if(MSVC)
    add_compile_options(/W3)
else()
    add_compile_options(-Wall)
endif()

option(COALESCED_HASHMAP_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
if(COALESCED_HASHMAP_SANITIZE)
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        # add_link_options is too new for cmake_minimum_required(3.5).
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} -fsanitize=address,undefined")
    endif()
endif()

add_executable(coalesced_hashmap_test test.cpp)
