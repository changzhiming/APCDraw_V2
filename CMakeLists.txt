cmake_minimum_required(VERSION 3.5...3.27)
project(APCDraw LANGUAGES CXX)

# 默认 Release; 需要调试时加 -DCMAKE_BUILD_TYPE=Debug
get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(multi_config)
    set(CMAKE_CONFIGURATION_TYPES Release Debug CACHE STRING "" FORCE)
elseif(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

# 自动选用已安装的最新 Qt 5 (不低于 5.14, 且模块齐全); 指定 CMAKE_PREFIX_PATH 或 Qt5_DIR 时以指定的为准
set(QT_MODULES Core Gui Widgets Qml Quick Sql SerialBus Test)
if(NOT CMAKE_PREFIX_PATH AND NOT Qt5_DIR)
    if(WIN32)
        if(MSVC)
            set(kits "msvc*_64")
        else()
            set(kits "mingw*_64")
        endif()
        file(GLOB candidates "C:/Qt/5.*/${kits}" "C:/Qt/Qt5*/5.*/${kits}")
    else()
        file(GLOB candidates "$ENV{HOME}/Qt*/5.*/gcc_64" "/opt/Qt*/5.*/gcc_64")
        file(GLOB system "/usr/lib/*/cmake/Qt5" "/usr/lib*/cmake/Qt5")
        list(APPEND candidates ${system})
    endif()
    set(best 5.13.99)
    foreach(candidate ${candidates})
        set(dir ${candidate})
        if(NOT dir MATCHES "/cmake/Qt5$")
            set(dir ${candidate}/lib/cmake/Qt5)
        endif()
        set(complete ON)
        foreach(module ${QT_MODULES})
            if(NOT EXISTS ${dir}/../Qt5${module}/Qt5${module}Config.cmake)
                set(complete OFF)
            endif()
        endforeach()
        set(PACKAGE_VERSION)
        include(${dir}/Qt5ConfigVersion.cmake OPTIONAL)
        if(complete AND PACKAGE_VERSION VERSION_GREATER best)
            set(best ${PACKAGE_VERSION})
            set(Qt5_DIR ${dir} CACHE PATH "Qt 5" FORCE)
        endif()
    endforeach()
endif()
find_package(Qt5 5.14 REQUIRED COMPONENTS ${QT_MODULES})
message(STATUS "Qt ${Qt5_VERSION}: ${Qt5_DIR}")

# Qt 5.14 头文件缺少 <limits>，新版 GCC 需要强制包含
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
    add_compile_options(-include limits)
endif()
add_compile_definitions(QT_DEPRECATED_WARNINGS)
include_directories(src src/app)

# Modbus TCP 驱动插件
add_library(modbusdriver MODULE
    src/core/driver.h
    src/drivers/modbus/modbusdriver.cpp
    src/drivers/modbus/modbusdriver.h
)
target_link_libraries(modbusdriver PRIVATE Qt5::Core Qt5::SerialBus)
set_target_properties(modbusdriver PROPERTIES LIBRARY_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/drivers)

# 运行引擎和应用公共部分
add_library(apccore STATIC
    src/core/alarms.cpp
    src/core/alarms.h
    src/core/driver.h
    src/core/engine.cpp
    src/core/engine.h
    src/core/history.cpp
    src/core/history.h
    src/core/projectdb.cpp
    src/core/projectdb.h
    src/core/runtime.cpp
    src/core/runtime.h
    src/core/storage.cpp
    src/core/storage.h
    src/core/users.cpp
    src/core/users.h
    src/app/projectstore.cpp
    src/app/projectstore.h
    src/app/system.cpp
    src/app/system.h
)
target_link_libraries(apccore PUBLIC Qt5::Core Qt5::Gui Qt5::Qml Qt5::Sql)

set(RESOURCES qml/shared.qrc resources/resources.qrc)
if(WIN32)
    list(APPEND RESOURCES resources/app.rc)
endif()

add_executable(APCDraw src/app/editor_main.cpp src/app/appsetup.h qml/editor.qrc ${RESOURCES})
add_executable(apcrun src/app/runtime_main.cpp src/app/appsetup.h qml/runtime.qrc ${RESOURCES})

foreach(target APCDraw apcrun)
    target_link_libraries(${target} PRIVATE apccore Qt5::Gui Qt5::Widgets Qt5::Quick)
endforeach()
add_dependencies(apcrun modbusdriver)

enable_testing()

add_executable(tst_engine tests/tst_engine.cpp)
target_link_libraries(tst_engine PRIVATE apccore Qt5::SerialBus Qt5::Test)
add_dependencies(tst_engine modbusdriver)
add_test(NAME engine COMMAND tst_engine)

add_executable(tst_ui tests/tst_ui.cpp qml/editor.qrc qml/runtime.qrc ${RESOURCES})
target_link_libraries(tst_ui PRIVATE apccore Qt5::SerialBus Qt5::Gui Qt5::Widgets Qt5::Quick Qt5::Test)
add_dependencies(tst_ui modbusdriver)
add_test(NAME ui COMMAND tst_ui)
set_tests_properties(ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

install(TARGETS APCDraw apcrun RUNTIME DESTINATION bin)
install(TARGETS modbusdriver LIBRARY DESTINATION bin/drivers)
