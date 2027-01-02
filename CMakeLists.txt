cmake_minimum_required(VERSION 3.16...3.30)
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

# 自动选用已安装的最新 Qt 6 (且模块齐全); 指定 CMAKE_PREFIX_PATH 或 Qt6_DIR 时以指定的为准
set(QT_MODULES Core Gui Widgets Qml Quick QuickControls2 Sql Network SerialBus SerialPort Test)
if(NOT CMAKE_PREFIX_PATH AND NOT Qt6_DIR)
    if(WIN32)
        if(MSVC)
            set(kits "msvc*_64")
        else()
            set(kits "mingw*_64")
        endif()
        file(GLOB candidates "C:/Qt/6.*/${kits}" "D:/Qt/6.*/${kits}" "C:/Qt/Qt6*/6.*/${kits}")
    else()
        file(GLOB candidates "$ENV{HOME}/Qt*/6.*/gcc_64" "/opt/Qt*/6.*/gcc_64")
        file(GLOB system "/usr/lib/*/cmake/Qt6" "/usr/lib*/cmake/Qt6")
        list(APPEND candidates ${system})
    endif()
    set(best 6.0.0)
    foreach(candidate ${candidates})
        set(dir ${candidate})
        if(NOT dir MATCHES "/cmake/Qt6$")
            set(dir ${candidate}/lib/cmake/Qt6)
        endif()
        set(complete ON)
        foreach(module ${QT_MODULES})
            if(NOT EXISTS ${dir}/../Qt6${module}/Qt6${module}Config.cmake)
                set(complete OFF)
            endif()
        endforeach()
        set(PACKAGE_VERSION)
        include(${dir}/Qt6ConfigVersion.cmake OPTIONAL)
        if(complete AND PACKAGE_VERSION VERSION_GREATER_EQUAL best)
            set(best ${PACKAGE_VERSION})
            set(Qt6_DIR ${dir} CACHE PATH "Qt 6" FORCE)
        endif()
    endforeach()
endif()
find_package(Qt6 REQUIRED COMPONENTS ${QT_MODULES})
message(STATUS "Qt ${Qt6_VERSION}: ${Qt6_DIR}")

add_compile_definitions(
    QT_DEPRECATED_WARNINGS
    QT_DISABLE_DEPRECATED_BEFORE=0x060000
)
include_directories(src src/app)

# Modbus TCP / RTU 驱动插件
add_library(modbusdriver MODULE
    src/core/driver.h
    src/drivers/modbus/modbusdriver.cpp
    src/drivers/modbus/modbusdriver.h
)
target_link_libraries(modbusdriver PRIVATE Qt6::Core Qt6::SerialBus Qt6::SerialPort)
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
target_link_libraries(apccore PUBLIC Qt6::Core Qt6::Gui Qt6::Qml Qt6::Quick Qt6::Sql)
target_link_libraries(apccore PRIVATE Qt6::SerialPort)

set(RESOURCES qml/shared.qrc resources/resources.qrc)
if(WIN32)
    list(APPEND RESOURCES resources/app.rc)
endif()

add_executable(APCDraw src/app/editor_main.cpp src/app/appsetup.h qml/editor.qrc ${RESOURCES})
add_executable(apcrun src/app/runtime_main.cpp src/app/appsetup.h qml/runtime.qrc ${RESOURCES})

foreach(target APCDraw apcrun)
    target_link_libraries(${target} PRIVATE apccore Qt6::Gui Qt6::Widgets Qt6::Quick Qt6::QuickControls2)
endforeach()
add_dependencies(apcrun modbusdriver)
# 图形界面程序, Windows 下双击运行时不弹出终端窗口
set_target_properties(APCDraw apcrun PROPERTIES WIN32_EXECUTABLE ON)

enable_testing()

add_executable(tst_engine tests/tst_engine.cpp tests/modbustcpserver.h)
target_link_libraries(tst_engine PRIVATE apccore Qt6::Network Qt6::Test)
add_dependencies(tst_engine modbusdriver)
add_test(NAME engine COMMAND tst_engine)

add_executable(tst_ui tests/tst_ui.cpp tests/modbustcpserver.h qml/editor.qrc qml/runtime.qrc ${RESOURCES})
target_link_libraries(tst_ui PRIVATE apccore Qt6::Network Qt6::Gui Qt6::Widgets Qt6::Quick Qt6::QuickControls2 Qt6::Test)
add_dependencies(tst_ui modbusdriver)
add_test(NAME ui COMMAND tst_ui)
set_tests_properties(ui PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software")

if(WIN32)
    get_filename_component(CXX_BIN_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    set_tests_properties(engine ui PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>;PATH=path_list_prepend:${CXX_BIN_DIR}"
    )
endif()

install(TARGETS APCDraw apcrun RUNTIME DESTINATION bin)
install(TARGETS modbusdriver LIBRARY DESTINATION bin/drivers)
