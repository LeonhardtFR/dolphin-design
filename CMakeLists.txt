cmake_minimum_required(VERSION 3.20)
project(DolphinDesign VERSION 2.13.5 LANGUAGES C CXX)

if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Dolphin Design requires Linux and a native installation of Dolphin.")
endif()
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 11)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_SKIP_RPATH ON)
find_package(Threads REQUIRED)
find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter)

add_library(layout MODULE src/dolphin-layout.cpp)
target_compile_definitions(layout PRIVATE DOLPHIN_DESIGN_VERSION="${PROJECT_VERSION}")
add_library(folder-icons MODULE src/dolphin-folder-icons.c)
target_link_libraries(folder-icons PRIVATE Threads::Threads)
foreach(target IN ITEMS layout folder-icons)
    set_target_properties(${target} PROPERTIES PREFIX "" C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden)
    target_compile_options(${target} PRIVATE -Wall -Wextra "-ffile-prefix-map=${PROJECT_SOURCE_DIR}=.")
    target_link_options(${target} PRIVATE LINKER:-z,now LINKER:-z,relro)
    target_link_libraries(${target} PRIVATE ${CMAKE_DL_LIBS})
endforeach()

set(DOLPHIN_SDK_ROOT "" CACHE PATH "Optional extracted SDK prefix containing include and lib directories")
if(NOT DOLPHIN_SDK_ROOT)
    find_package(Qt6 6.8 REQUIRED COMPONENTS Core DBus Gui Widgets Xml Pdf PdfWidgets)
    find_package(KF6KIO REQUIRED)
    find_package(KF6CoreAddons REQUIRED)
    find_package(KF6Solid REQUIRED)
    target_link_libraries(layout PRIVATE KF6::CoreAddons KF6::Solid KF6::KIOFileWidgets KF6::KIOWidgets KF6::KIOCore Qt6::PdfWidgets Qt6::Pdf Qt6::Widgets Qt6::Xml Qt6::DBus)
else()
    # Packaging hosts can use extracted distribution headers without a system-wide development install.
    file(GLOB qt_dirs "${DOLPHIN_SDK_ROOT}/include/*/qt6")
    find_path(qt QtCore/qglobal.h PATHS "${DOLPHIN_SDK_ROOT}/include/qt6" ${qt_dirs} NO_DEFAULT_PATH REQUIRED)
    set(kf "${DOLPHIN_SDK_ROOT}/include/KF6")
    file(GLOB specs "${DOLPHIN_SDK_ROOT}/lib*/qt6/mkspecs/linux-g++" "${DOLPHIN_SDK_ROOT}/lib/*/qt6/mkspecs/linux-g++")
    target_include_directories(layout SYSTEM PRIVATE ${specs})
    target_include_directories(layout SYSTEM PRIVATE "${qt}" "${qt}/QtCore" "${qt}/QtGui" "${qt}/QtWidgets"
        "${qt}/QtXml" "${kf}/Solid" "${kf}/KBookmarks" "${kf}/KConfigCore" "${qt}/QtPdf" "${qt}/QtPdfWidgets" "${kf}/KIO" "${kf}/KIOCore" "${kf}/KIOFileWidgets" "${kf}/KIOWidgets" "${kf}/KIOGui" "${kf}/KCoreAddons")
    target_compile_options(layout PRIVATE "-ffile-prefix-map=${DOLPHIN_SDK_ROOT}=/usr")
    file(GLOB multiarch_dirs "${DOLPHIN_SDK_ROOT}/lib/*-linux-gnu")
    foreach(lib IN ITEMS KF6CoreAddons KF6Solid KF6KIOFileWidgets KF6KIOWidgets KF6KIOCore Qt6PdfWidgets Qt6Pdf Qt6Widgets Qt6Gui Qt6Core Qt6DBus)
        find_file(${lib}_FILE "lib${lib}.so.6" HINTS ${multiarch_dirs} "${DOLPHIN_SDK_ROOT}/lib64"
            "${DOLPHIN_SDK_ROOT}/lib" PATHS /usr/lib64 REQUIRED)
        target_link_libraries(layout PRIVATE "${${lib}_FILE}")
    endforeach()
endif()

add_subdirectory(manager)

include(CTest)
if(BUILD_TESTING)
    add_executable(test-manager-editor tests/manager-editor.cpp)
    target_include_directories(test-manager-editor PRIVATE $<TARGET_PROPERTY:layout,INCLUDE_DIRECTORIES>)
    target_link_libraries(test-manager-editor PRIVATE $<TARGET_PROPERTY:layout,LINK_LIBRARIES>)
    add_test(NAME manager-editor COMMAND "${Python3_EXECUTABLE}" -B tests/manager-editor.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:test-manager-editor>" "$<TARGET_FILE:dolphin-design-manager>"
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(manager-editor PROPERTIES TIMEOUT 100 SKIP_RETURN_CODE 77)
    # Separate test driver, never staged with the user-facing modules.
    add_library(design-transfers MODULE tests/transfers.cpp)
    target_include_directories(design-transfers PRIVATE $<TARGET_PROPERTY:layout,INCLUDE_DIRECTORIES>)
    target_link_libraries(design-transfers PRIVATE $<TARGET_PROPERTY:layout,LINK_LIBRARIES>)
    add_test(NAME transfers COMMAND "${Python3_EXECUTABLE}" -B tests/transfers.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-transfers>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(transfers PROPERTIES TIMEOUT 150)
    add_library(design-interactions MODULE tests/interactions.cpp)
    target_include_directories(design-interactions PRIVATE $<TARGET_PROPERTY:layout,INCLUDE_DIRECTORIES>)
    target_link_libraries(design-interactions PRIVATE $<TARGET_PROPERTY:layout,LINK_LIBRARIES>)
    foreach(suite IN ITEMS tab-state drives drop-action design-state archive)
        add_executable(test-${suite} tests/${suite}.cpp)
        target_include_directories(test-${suite} PRIVATE $<TARGET_PROPERTY:layout,INCLUDE_DIRECTORIES>)
        target_link_libraries(test-${suite} PRIVATE $<TARGET_PROPERTY:layout,LINK_LIBRARIES>)
        add_test(NAME ${suite} COMMAND test-${suite})
        set_tests_properties(${suite} PROPERTIES TIMEOUT 20)
    endforeach()
    set_tests_properties(drop-action PROPERTIES WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    add_test(NAME interactions COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    add_test(NAME icon-sizes COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(icon-sizes PROPERTIES TIMEOUT 40 ENVIRONMENT "DOLPHIN_QA_WINDOW=icons")
    foreach(enabled IN ITEMS true false)
        add_test(NAME folder-menu-${enabled} COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
            "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        set_tests_properties(folder-menu-${enabled} PROPERTIES TIMEOUT 55
            ENVIRONMENT "DOLPHIN_QA_WINDOW=motion;DOLPHIN_QA_KDE_PICKER=${enabled}")
    endforeach()
    foreach(suite IN ITEMS motion sidebar details navigation)
        set(environment "DOLPHIN_QA_WINDOW=motion")
        if(suite STREQUAL "sidebar")
            list(APPEND environment "DOLPHIN_QA_SIDEBAR=1")
        elseif(suite STREQUAL "details")
            list(APPEND environment "DOLPHIN_QA_DETAILS=1")
        elseif(suite STREQUAL "navigation")
            list(APPEND environment "DOLPHIN_QA_NAVIGATION=1")
        endif()
        foreach(mode IN ITEMS ${suite} ${suite}-reduced)
            add_test(NAME ${mode} COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
                "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
            set_tests_properties(${mode} PROPERTIES TIMEOUT 60 ENVIRONMENT "${environment}")
        endforeach()
        set_property(TEST ${suite}-reduced APPEND PROPERTY ENVIRONMENT "DOLPHIN_QA_REDUCED=1")
    endforeach()
    foreach(suite IN ITEMS basket basket-fractional basket-keys basket-keys-custom flow flow-reduced)
        add_test(NAME ${suite} COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
            "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        set_tests_properties(${suite} PROPERTIES TIMEOUT 65 ENVIRONMENT "DOLPHIN_QA_WINDOW=${suite}")
    endforeach()
    set_tests_properties(basket-fractional PROPERTIES ENVIRONMENT "DOLPHIN_QA_WINDOW=basket;QT_SCALE_FACTOR=1.5")
    set_tests_properties(basket-keys-custom PROPERTIES ENVIRONMENT "DOLPHIN_QA_WINDOW=basket-keys;DOLPHIN_QA_CUSTOM_CHORD=1")
    set_tests_properties(flow-reduced PROPERTIES ENVIRONMENT "DOLPHIN_QA_WINDOW=flow;DOLPHIN_QA_REDUCED=1")
    foreach(mode IN ITEMS drive-panel drive-panel-reduced)
        add_test(NAME ${mode} COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
            "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        set_tests_properties(${mode} PROPERTIES TIMEOUT 40 ENVIRONMENT "DOLPHIN_QA_WINDOW=drive-panel")
    endforeach()
    set_property(TEST drive-panel-reduced APPEND PROPERTY ENVIRONMENT "DOLPHIN_QA_REDUCED=1")
    add_test(NAME trash COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(trash PROPERTIES TIMEOUT 40 ENVIRONMENT "DOLPHIN_QA_WINDOW=trash")
    add_test(NAME network COMMAND "${Python3_EXECUTABLE}" -B tests/network.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    add_test(NAME sessions COMMAND "${Python3_EXECUTABLE}" -B tests/sessions.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(interactions network sessions PROPERTIES TIMEOUT 60)
    add_test(NAME regression COMMAND "${Python3_EXECUTABLE}" -B -m unittest discover -s tests -v
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    add_test(NAME dolphin-smoke COMMAND "${Python3_EXECUTABLE}" -B resources/module/runtime.py
        --probe "$<TARGET_FILE_DIR:layout>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(dolphin-smoke PROPERTIES TIMEOUT 25)
    add_test(NAME compatibility COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
        "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(compatibility PROPERTIES TIMEOUT 40 ENVIRONMENT "DOLPHIN_QA_WINDOW=compatibility")
    # Plasma Union is optional. Verify the actual Qt Widgets plugin where installed.
    find_file(UNION_WIDGETS_PLUGIN UnionWidgetsStyle.so
        PATHS /usr/lib64 /usr/lib "/usr/lib/${CMAKE_LIBRARY_ARCHITECTURE}"
        PATH_SUFFIXES qt6/plugins/styles)
    if(UNION_WIDGETS_PLUGIN)
        add_test(NAME compatibility-union COMMAND "${Python3_EXECUTABLE}" -B tests/interactions.py
            "$<TARGET_FILE_DIR:layout>" "$<TARGET_FILE:design-interactions>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        set_tests_properties(compatibility-union PROPERTIES TIMEOUT 40 ENVIRONMENT "DOLPHIN_QA_WINDOW=compatibility;QT_STYLE_OVERRIDE=Union")
        add_test(NAME dolphin-union COMMAND "${Python3_EXECUTABLE}" -B resources/module/runtime.py
            --probe "$<TARGET_FILE_DIR:layout>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
        set_tests_properties(dolphin-union PROPERTIES TIMEOUT 25 ENVIRONMENT "QT_STYLE_OVERRIDE=Union")
    endif()
    add_test(NAME profile COMMAND "${Python3_EXECUTABLE}" -B tests/profile.py
        "$<TARGET_FILE_DIR:layout>" WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}")
    set_tests_properties(profile PROPERTIES TIMEOUT 180 RUN_SERIAL TRUE SKIP_RETURN_CODE 77)
endif()
install(TARGETS layout folder-icons LIBRARY DESTINATION module)
