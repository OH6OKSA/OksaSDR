# The sender of OksaSDR Alert, a program of its own: Qt's core and network
# parts only. Built by the Dockerfile beside this, or by hand:
#   cmake -S mobile/alertd -B build-alertd && cmake --build build-alertd
cmake_minimum_required(VERSION 3.22)
project(oksasdr-alertd LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Core Network)
find_package(OpenSSL REQUIRED)
find_package(SQLite3 REQUIRED)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../..)

add_library(alertdcore STATIC
    src/AlertDesk.cpp src/AlertService.cpp src/DeviceBook.cpp src/HttpDoor.cpp src/Jwt.cpp src/PushSender.cpp
    # The app's own code: the same rules and the same reading of spots.
    ${ROOT}/mobile/src/SpotRules.cpp ${ROOT}/mobile/src/SpotWatch.cpp ${ROOT}/mobile/src/SpotWatch.h
    ${ROOT}/mobile/src/WatchedSpot.cpp ${ROOT}/mobile/src/QsoLog.cpp
    ${ROOT}/src/core/CtyDatParser.cpp ${ROOT}/src/core/SpotModeResolver.cpp ${ROOT}/src/core/DxSpotLineParser.cpp
    ${ROOT}/src/core/GoClusterSettings.cpp
    ${ROOT}/src/core/DxClusterClient.cpp ${ROOT}/src/core/DxClusterClient.h
    ${ROOT}/src/core/AppSettings.cpp ${ROOT}/src/core/SettingsDatabase.cpp ${ROOT}/src/core/SettingsPaths.cpp
    ${ROOT}/src/core/LogManager.cpp ${ROOT}/src/core/LogManager.h ${ROOT}/src/core/AsyncLogWriter.cpp)
target_include_directories(alertdcore PUBLIC src ${ROOT}/mobile/src ${ROOT}/src ${ROOT}/src/core)
target_compile_options(alertdcore PRIVATE -Wall -Wextra)
target_link_libraries(alertdcore PUBLIC Qt6::Core Qt6::Network OpenSSL::Crypto SQLite::SQLite3)

add_executable(oksasdr-alertd src/main.cpp)
qt_add_resources(oksasdr-alertd cty PREFIX "/" BASE ${ROOT}/resources FILES ${ROOT}/resources/cty.dat)
target_link_libraries(oksasdr-alertd PRIVATE alertdcore)
