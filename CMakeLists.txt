cmake_minimum_required(VERSION 3.14)
project(cpp)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_EXE_LINKER_FLAGS "-static")

add_compile_definitions(ASIO_STANDALONE)

# Asio'yu GitHub'dan otomatik indirme modülü
include(FetchContent)
FetchContent_Declare(
        asio
        GIT_REPOSITORY https://github.com/chriskohlhoff/asio.git
        GIT_TAG        master
)
FetchContent_MakeAvailable(asio)

add_executable(cpp main.cpp
        ffunctions.cpp
        ffunctions.h
)

# Otomatik indirilen Asio header klasörünü projeye tanıtıyoruz
target_include_directories(cpp PRIVATE ${asio_SOURCE_DIR}/include)

if(WIN32)
    target_link_libraries(cpp PRIVATE ws2_32 wsock32)
elseif(UNIX)
    target_link_libraries(cpp PRIVATE pthread)
endif()