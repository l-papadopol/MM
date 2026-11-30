find_package(${QT} REQUIRED COMPONENTS Sql Charts Xml Svg)
find_package(SQLite3 REQUIRED)
if(TARGET SQLite3::SQLite3)
    set(QLOG_SQLITE_TARGET SQLite3::SQLite3)
else()
    set(QLOG_SQLITE_TARGET SQLite::SQLite3)
endif()
find_package(OpenSSL REQUIRED)
find_package(ZLIB REQUIRED)
if(WIN32)
    add_library(madmodem_qtkeychain STATIC
        credential_windows/qtkeychain/keychain.cpp
        credential_windows/qtkeychain/keychain_win.cpp
        credential_windows/qtkeychain/keychain.h
        credential_windows/qtkeychain/keychain_p.h)
    set_target_properties(madmodem_qtkeychain PROPERTIES AUTOMOC ON AUTOUIC OFF AUTORCC OFF)
    target_include_directories(madmodem_qtkeychain PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/credential_windows")
    target_compile_definitions(madmodem_qtkeychain PRIVATE USE_CREDENTIAL_STORE=1 UNICODE)
    target_link_libraries(madmodem_qtkeychain PUBLIC ${QT}::Core PRIVATE crypt32 advapi32)
    set(QLOG_KEYCHAIN_LIBRARY madmodem_qtkeychain)
else()
    if(QT STREQUAL "Qt6")
        set(keychain qt6keychain)
    else()
        set(keychain qt5keychain)
    endif()
    find_path(QLOG_KEYCHAIN_INCLUDE_DIR NAMES ${keychain}/keychain.h PATH_SUFFIXES ${CMAKE_LIBRARY_ARCHITECTURE} REQUIRED)
    find_library(QLOG_KEYCHAIN_LIBRARY NAMES ${keychain} REQUIRED)
endif()

file(GLOB_RECURSE QLOG_SOURCES CONFIGURE_DEPENDS
    3rdparty/*.h 3rdparty/*.c 3rdparty/*.cpp
    awards/*.h awards/*.cpp core/*.h core/*.cpp data/*.h data/*.cpp
    logformat/*.h logformat/*.cpp mcpbridge/*.h mcpbridge/*.cpp
    models/*.h models/*.cpp service/*.h service/*.cpp
    ui/*.h ui/*.cpp ui/*.ui)
add_executable(qlog-madmodem
    MadModemQLog.cpp LogbookWindow.cpp LogbookWindow.h
    ${PROJECT_SOURCE_DIR}/logbook/AdifLogbook.cpp
    ${PROJECT_SOURCE_DIR}/utils/CockpitTheme.cpp
    ${PROJECT_SOURCE_DIR}/utils/WindowResize.cpp
    ${QLOG_SOURCES} res/res.qrc res/icons/icons.qrc res/flags/flags.qrc)
set_target_properties(qlog-madmodem PROPERTIES AUTOMOC ON AUTOUIC ON AUTORCC ON
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}/ui;${CMAKE_CURRENT_SOURCE_DIR}/ui/component")
target_compile_features(qlog-madmodem PRIVATE cxx_std_17)
target_compile_definitions(qlog-madmodem PRIVATE VERSION="0.54.2")
target_include_directories(qlog-madmodem PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}" "${QLOG_KEYCHAIN_INCLUDE_DIR}")
target_link_libraries(qlog-madmodem PRIVATE ${QT}::Widgets ${QT}::Sql ${QT}::Charts
    ${QT}::Xml ${QT}::Svg ${QT}::Network ${QT}::PrintSupport ${QT}::SerialPort
    ${QLOG_SQLITE_TARGET} OpenSSL::Crypto ZLIB::ZLIB "${QLOG_KEYCHAIN_LIBRARY}")
if(WIN32)
    set_target_properties(qlog-madmodem PROPERTIES WIN32_EXECUTABLE ON)
    target_link_libraries(qlog-madmodem PRIVATE ws2_32)
endif()
if(NOT APPLE)
    install(TARGETS qlog-madmodem RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()
