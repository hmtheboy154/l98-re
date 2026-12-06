cmake_minimum_required(VERSION 3.10)
project(lines98 CXX)

set(CMAKE_CXX_STANDARD 98)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

file(GLOB LINES98_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

add_executable(lines98 WIN32
    ${LINES98_SOURCES}
    res/lines98.rc
)

target_include_directories(lines98 PRIVATE src)

target_link_libraries(lines98 PRIVATE
    winmm comdlg32 comctl32 shell32 advapi32 gdi32 user32
)

if(MINGW)
    target_link_options(lines98 PRIVATE -static-libgcc -static-libstdc++)
endif()
