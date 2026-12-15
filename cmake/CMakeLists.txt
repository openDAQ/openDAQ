set(CMAKE_FOLDER "cmake")

list(APPEND CMAKE_MESSAGE_CONTEXT cmake)
set(CURR_MESSAGE_CONTEXT ${CMAKE_MESSAGE_CONTEXT})

message(STATUS "Import functions and macro from opendaq-cmake-utils repo")
include(FetchContent)
FetchContent_Declare(
    opendaq-cmake-utils
    GIT_REPOSITORY  https://github.com/openDAQ/opendaq-cmake-utils.git
    GIT_TAG         184ca8a6509e3b0b46b5fa0073a8f68e8d02500d
    GIT_PROGRESS    ON
)
FetchContent_MakeAvailable(opendaq-cmake-utils)
