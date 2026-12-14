cmake_minimum_required(VERSION 3.21)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON CACHE BOOL "Generate the compilation database for clangd")
project(svelte_qt LANGUAGES CXX)

find_package(Qt6 REQUIRED COMPONENTS Widgets Qml)
find_program(NODE_EXECUTABLE NAMES node nodejs REQUIRED)

file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS src/*.js src/*.svelte src/*.css)
set(BUNDLE "${CMAKE_CURRENT_BINARY_DIR}/app.js")
add_custom_command(
    OUTPUT "${BUNDLE}"
    COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/build.mjs" "${BUNDLE}"
    DEPENDS ${APP_SOURCES} build.mjs package-lock.json
    VERBATIM
)

add_library(svelte_qt_host OBJECT native/qt_host.cpp native/qt_host.hpp native/widgets.cpp)
set_target_properties(svelte_qt_host PROPERTIES AUTOMOC ON)
target_compile_features(svelte_qt_host PUBLIC cxx_std_17)
target_include_directories(svelte_qt_host PUBLIC native)
target_link_libraries(svelte_qt_host PUBLIC Qt6::Widgets Qt6::Qml)
add_executable(svelte-qt native/main.cpp)
target_link_libraries(svelte-qt PRIVATE svelte_qt_host)
qt_add_resources(svelte-qt app
    PREFIX "/"
    BASE "${CMAKE_CURRENT_BINARY_DIR}"
    FILES "${BUNDLE}"
)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    add_executable(svelte-qt-test tests/qt_app_test.cpp)
    set_target_properties(svelte-qt-test PROPERTIES AUTOMOC ON)
    target_link_libraries(svelte-qt-test PRIVATE svelte_qt_host Qt6::Test)

    set(FIXTURE_SOURCES ${APP_SOURCES})
    list(REMOVE_ITEM FIXTURE_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/App.svelte")
    set(FIXTURE_DIR "${CMAKE_CURRENT_BINARY_DIR}/test-fixtures")
    set(FIXTURE_BUNDLE "${FIXTURE_DIR}/app.js")
    add_custom_command(
        OUTPUT "${FIXTURE_BUNDLE}"
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/build.mjs"
                "${FIXTURE_BUNDLE}" --app tests/Landing.svelte
        DEPENDS ${FIXTURE_SOURCES} tests/Landing.svelte build.mjs package-lock.json
        VERBATIM
    )
    qt_add_resources(svelte-qt-test test_app
        PREFIX "/"
        BASE "${FIXTURE_DIR}"
        FILES "${FIXTURE_BUNDLE}"
    )

    file(GLOB ACTION_FIXTURES CONFIGURE_DEPENDS tests/fixtures/*.svelte)
    set(QT_TEST_CASES embeddedFixture hmrCss hmrComponent hmrShared)
    foreach(FIXTURE IN LISTS ACTION_FIXTURES)
        get_filename_component(CASE_NAME "${FIXTURE}" NAME_WE)
        set(ACTION_BUNDLE "${FIXTURE_DIR}/${CASE_NAME}.js")
        add_custom_command(
            OUTPUT "${ACTION_BUNDLE}"
            COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/build.mjs"
                    "${ACTION_BUNDLE}" --app "${FIXTURE}"
            DEPENDS ${FIXTURE_SOURCES} "${FIXTURE}" build.mjs package-lock.json
            VERBATIM
        )
        list(APPEND ACTION_BUNDLES "${ACTION_BUNDLE}")
        list(APPEND QT_TEST_CASES "${CASE_NAME}")
    endforeach()

    file(GLOB HMR_SOURCES CONFIGURE_DEPENDS tests/fixtures/hmr/*.svelte)
    foreach(SNAPSHOT IN ITEMS css-before css-after child-before child-after child-again shared-before shared-after)
        list(APPEND HMR_BUNDLES "${FIXTURE_DIR}/hmr/${SNAPSHOT}.js")
    endforeach()
    add_custom_command(
        OUTPUT ${HMR_BUNDLES}
        COMMAND "${NODE_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/build-updates.mjs" "${FIXTURE_DIR}/hmr"
        DEPENDS ${FIXTURE_SOURCES} ${HMR_SOURCES} tests/build-updates.mjs
                build.mjs dev-build.mjs dev-runtime.js package-lock.json
        VERBATIM
    )
    add_custom_target(svelte-qt-test-fixtures DEPENDS ${ACTION_BUNDLES} ${HMR_BUNDLES})
    add_dependencies(svelte-qt-test svelte-qt-test-fixtures)
    target_compile_definitions(svelte-qt-test PRIVATE TEST_FIXTURE_DIR="${FIXTURE_DIR}")

    foreach(CASE_NAME IN LISTS QT_TEST_CASES)
        add_test(NAME "qt-${CASE_NAME}" COMMAND svelte-qt-test "${CASE_NAME}")
        set_tests_properties("qt-${CASE_NAME}" PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_LOGGING_RULES=qt.qml.usedbeforedeclared=false"
            TIMEOUT 30
        )
    endforeach()
endif()
