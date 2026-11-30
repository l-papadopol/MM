cmake_minimum_required(VERSION 3.16)

project(MadModem
    VERSION 0.6.6
    LANGUAGES CXX
)

# CMake project(VERSION) must stay numeric, but package/app metadata may carry
# the MadModem suffix (for example 0.5.76t).  This keeps macOS crash reports,
# release filenames and in-app version strings aligned without making CMake
# parse a non-numeric project version.
set(MADMODEM_PACKAGE_VERSION "${PROJECT_VERSION}")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/MADMODEM_VERSION.txt")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/MADMODEM_VERSION.txt" _madmodem_package_version_txt)
    string(STRIP "${_madmodem_package_version_txt}" _madmodem_package_version_txt)
    if(NOT _madmodem_package_version_txt STREQUAL "")
        set(MADMODEM_PACKAGE_VERSION "${_madmodem_package_version_txt}")
    endif()
endif()
message(STATUS "MadModem package/app version: ${MADMODEM_PACKAGE_VERSION}")

set(MADMODEM_SOURCE_REVISION "unmarked")
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/MADMODEM_SOURCE_REVISION.txt")
    file(READ "${CMAKE_CURRENT_SOURCE_DIR}/MADMODEM_SOURCE_REVISION.txt" _madmodem_source_revision_txt)
    string(STRIP "${_madmodem_source_revision_txt}" _madmodem_source_revision_txt)
    if(NOT _madmodem_source_revision_txt STREQUAL "")
        set(MADMODEM_SOURCE_REVISION "${_madmodem_source_revision_txt}")
    endif()
endif()
message(STATUS "MadModem source revision: ${MADMODEM_SOURCE_REVISION}")

# One distribution workflow run identifies the SAME build on every platform.
# Local builds remain 0 (unknown); source-regression workflow numbers are not
# distribution identities. Configure once, rather than reading CI at runtime.
set(MADMODEM_BUILD_NUMBER "$ENV{MADMODEM_BUILD_NUMBER}" CACHE STRING "Official distribution build number")
if(NOT "$ENV{MADMODEM_BUILD_NUMBER}" STREQUAL "")
    set(MADMODEM_BUILD_NUMBER "$ENV{MADMODEM_BUILD_NUMBER}" CACHE STRING "Official distribution build number" FORCE)
endif()
if(MADMODEM_BUILD_NUMBER STREQUAL "")
    set(MADMODEM_BUILD_NUMBER "0")
endif()
if(NOT MADMODEM_BUILD_NUMBER MATCHES "^(0|[1-9][0-9]*)$" OR
   MADMODEM_BUILD_NUMBER GREATER 2147483647)
    message(FATAL_ERROR "MADMODEM_BUILD_NUMBER must be an integer from 0 to 2147483647")
endif()
set(MADMODEM_BUILD_COMMIT "$ENV{MADMODEM_BUILD_COMMIT}" CACHE STRING "Distribution source commit")
if(NOT "$ENV{MADMODEM_BUILD_COMMIT}" STREQUAL "")
    set(MADMODEM_BUILD_COMMIT "$ENV{MADMODEM_BUILD_COMMIT}" CACHE STRING "Distribution source commit" FORCE)
endif()
if(NOT MADMODEM_BUILD_COMMIT STREQUAL "" AND
   NOT MADMODEM_BUILD_COMMIT MATCHES "^[0-9a-fA-F]+$")
    message(FATAL_ERROR "MADMODEM_BUILD_COMMIT must be a hexadecimal commit id")
endif()
configure_file(cmake/MadModemBuildInfo.h.in generated/MadModemBuildInfo.h @ONLY)
message(STATUS "MadModem distribution build: ${MADMODEM_BUILD_NUMBER}")

# -------------------------------------------------------------------------
# C++ standard
# -------------------------------------------------------------------------

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# -------------------------------------------------------------------------
# Performance-oriented release flags
# -------------------------------------------------------------------------
# MadModem is DSP-heavy, especially FT4/FT8 candidate search and LDPC decode.
# Release builds therefore request the fastest safe portable options for both
# Linux/GCC and Windows/MXE/MinGW.  We intentionally avoid -Ofast/fast-math by
# default because modem DSP and timing code should keep IEEE behaviour.

option(MADMODEM_MAX_OPTIMIZE
    "Enable high-performance portable Release flags (-O3; LTO remains a separate opt-in)."
    ON)
option(MADMODEM_NATIVE_OPTIMIZE
    "Also tune generated code for the build machine CPU (-march=native). OFF keeps packages portable."
    OFF)
option(MADMODEM_AVX2_BUILD
    "Build an AVX2/FMA/SSE4.2-only binary. OFF keeps Windows packages portable; FT8 still uses runtime AVX2 dispatch where safe."
    OFF)
option(MADMODEM_ENABLE_LTO
    "Enable CMake IPO/LTO for Release builds. OFF by default because GCC LTO has produced undefined MainWindow private-slot references on some Linux builds."
    OFF)
option(MADMODEM_MACOS_BUNDLE
    "Build MadModem as a native macOS .app bundle when compiling on Apple platforms."
    ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

set(BUILD_SHARED_LIBS OFF CACHE BOOL "Build static in-tree support libraries" FORCE)

include(CheckIPOSupported)
if(MADMODEM_MAX_OPTIMIZE)
    if(MADMODEM_ENABLE_LTO)
        check_ipo_supported(RESULT _madmodem_ipo_supported OUTPUT _madmodem_ipo_error)
        if(_madmodem_ipo_supported)
            set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)
        endif()
    else()
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE OFF)
        message(STATUS "MadModem LTO/IPO disabled by default to avoid GCC/LTO private-slot link regressions")
    endif()

    add_compile_options($<$<CONFIG:Release>:-O3>)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options($<$<CONFIG:Release>:-pipe> $<$<CONFIG:Release>:-fomit-frame-pointer> $<$<CONFIG:Release>:-ffunction-sections> $<$<CONFIG:Release>:-fdata-sections>)
        if(APPLE)
            # Apple ld64 does not support GNU ld's --gc-sections.
            # -dead_strip is the nearest safe macOS equivalent for Release bundles.
            add_link_options($<$<CONFIG:Release>:-Wl,-dead_strip>)
        else()
            add_link_options($<$<CONFIG:Release>:-Wl,--gc-sections>)
        endif()
    endif()
endif()

if(MADMODEM_NATIVE_OPTIMIZE AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options($<$<CONFIG:Release>:-march=native>)
endif()

if(MADMODEM_AVX2_BUILD AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|amd64|i[3-6]86")
    message(WARNING "MADMODEM_AVX2_BUILD=ON creates an AVX2/FMA-only executable. Do not use it for generic Windows 10 packages or older CPUs.")
    if(MSVC)
        add_compile_options($<$<CONFIG:Release>:/arch:AVX2>)
    elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        add_compile_options($<$<CONFIG:Release>:-mavx2> $<$<CONFIG:Release>:-mfma> $<$<CONFIG:Release>:-msse4.2>)
    endif()
else()
    message(STATUS "MadModem portable CPU baseline: global AVX2/FMA disabled; runtime-dispatched kernels may still use AVX2 on capable CPUs.")
endif()

# -------------------------------------------------------------------------
# Qt automatic processing
# -------------------------------------------------------------------------

set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# -------------------------------------------------------------------------
# Qt detection
# -------------------------------------------------------------------------

option(MADMODEM_REQUIRE_QT_LOCATION
    "Require Qt Quick/Location/Positioning for distribution builds instead of an offline-only map."
    OFF)
find_package(Qt6 QUIET COMPONENTS Widgets SerialPort Multimedia OpenGLWidgets PrintSupport Network)
if(Qt6_FOUND)
    set(QT Qt6)
else()
    find_package(Qt5 REQUIRED COMPONENTS Widgets SerialPort Multimedia PrintSupport Network)
    set(QT Qt5)
endif()
# Optional package searches can reset Qt*_FOUND. Keep the selected Qt family
# stable, including Help and OpenGL links below.
if(MADMODEM_REQUIRE_QT_LOCATION)
    find_package(${QT} REQUIRED COMPONENTS Quick Qml Positioning Location)
else()
    find_package(${QT} QUIET COMPONENTS Quick Qml Positioning Location)
endif()

set(MADMODEM_WITH_QT_LOCATION OFF)
if(TARGET ${QT}::Quick AND TARGET ${QT}::Qml AND TARGET ${QT}::Location AND TARGET ${QT}::Positioning)
    set(MADMODEM_WITH_QT_LOCATION ON)
    message(STATUS "Qt Location QSO map backend enabled (${QT} Location/OSM with offline fallback)")
else()
    message(STATUS "Qt Location QSO map backend not available; using offline planet_map.jpg fallback")
endif()

# -------------------------------------------------------------------------
# Optional Qt Help backend
# -------------------------------------------------------------------------

find_package(${QT} QUIET COMPONENTS Help)

set(MADMODEM_WITH_QT_HELP OFF)
if(TARGET ${QT}::Help)
    set(MADMODEM_WITH_QT_HELP ON)
    message(STATUS "Qt Help backend enabled for the MM online manual")
else()
    message(STATUS "Qt Help module not available; using embedded HTML fallback help")
endif()

find_program(QHELPGENERATOR_EXECUTABLE
    NAMES qhelpgenerator qhelpgenerator-qt6 qhelpgenerator-qt5
    HINTS
        "${Qt6_DIR}/../../../bin"
        "${Qt5_DIR}/../../../bin"
        "$ENV{MXE_ROOT}/usr/bin"
        "$ENV{PATH}"
)

set(MADMODEM_HELP_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/docs/help")
set(MADMODEM_HELP_BINARY_DIR "${CMAKE_CURRENT_BINARY_DIR}/docs/help")
set(MADMODEM_HELP_LANGUAGES en it fr de no cs)
file(MAKE_DIRECTORY "${MADMODEM_HELP_BINARY_DIR}")
file(GLOB_RECURSE MADMODEM_HELP_SOURCE_FILES CONFIGURE_DEPENDS
    "${MADMODEM_HELP_SOURCE_DIR}/*.html"
    "${MADMODEM_HELP_SOURCE_DIR}/*.css"
    "${MADMODEM_HELP_SOURCE_DIR}/*.qhp"
    "${MADMODEM_HELP_SOURCE_DIR}/*.qhcp"
)

add_custom_target(MadModemHelpFiles ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${MADMODEM_HELP_SOURCE_DIR}" "${MADMODEM_HELP_BINARY_DIR}"
    DEPENDS ${MADMODEM_HELP_SOURCE_FILES}
    COMMENT "Copying localized MM HTML help files"
)

set(MADMODEM_QCH_OUTPUTS)
foreach(MADMODEM_HELP_LANG IN LISTS MADMODEM_HELP_LANGUAGES)
    list(APPEND MADMODEM_QCH_OUTPUTS "${MADMODEM_HELP_BINARY_DIR}/MM_${MADMODEM_HELP_LANG}.qch")
endforeach()

if(QHELPGENERATOR_EXECUTABLE)
    # Generate all language manuals sequentially through a CMake script instead
    # of launching six qhelpgenerator jobs in parallel.  The previous parallel
    # custom commands could race while copying docs/help into the same build
    # directory; on some Qt/MXE setups qhelpgenerator also returns a non-zero
    # status even after producing usable .qch output.  Since MM always has the
    # embedded multilingual HTML fallback, .qch generation must never break the
    # application build.
    add_custom_command(
        OUTPUT "${MADMODEM_HELP_BINARY_DIR}/MadModemQtHelp.stamp"
        BYPRODUCTS ${MADMODEM_QCH_OUTPUTS} "${MADMODEM_HELP_BINARY_DIR}/qhelpgenerator.log"
        COMMAND "${CMAKE_COMMAND}"
            "-DHELP_SOURCE_DIR=${MADMODEM_HELP_SOURCE_DIR}"
            "-DHELP_BINARY_DIR=${MADMODEM_HELP_BINARY_DIR}"
            "-DQHELPGENERATOR_EXECUTABLE=${QHELPGENERATOR_EXECUTABLE}"
            "-DHELP_LANGUAGES=${MADMODEM_HELP_LANGUAGES}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateMadModemQtHelp.cmake"
        COMMAND "${CMAKE_COMMAND}" -E touch "${MADMODEM_HELP_BINARY_DIR}/MadModemQtHelp.stamp"
        DEPENDS ${MADMODEM_HELP_SOURCE_FILES} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/GenerateMadModemQtHelp.cmake"
        COMMENT "Generating localized MM Qt Help manuals (.qch, optional)"
        VERBATIM
    )
    add_custom_target(MadModemQtHelp ALL DEPENDS "${MADMODEM_HELP_BINARY_DIR}/MadModemQtHelp.stamp")
    add_dependencies(MadModemQtHelp MadModemHelpFiles)
else()
    message(WARNING "qhelpgenerator not found; MM will still build with embedded multilingual HTML help, but .qch files will not be generated")
endif()


# -------------------------------------------------------------------------
# Native MadModem CW receiver and carrier scanner
# -------------------------------------------------------------------------
find_package(Threads REQUIRED)
find_package(ZLIB REQUIRED)

# Live CW architecture: exact-tone carrier discrimination, robust timing-family
# estimation and bounded probabilistic Morse sequence decoding are independent
# components. No legacy Bayesian/geometric-rescue implementation is linked.
add_library(madmodem_diagnostics STATIC runtime/SessionDiagnostics.cpp runtime/GzipLogWriter.h)
target_link_libraries(madmodem_diagnostics PUBLIC ${QT}::Core Threads::Threads ZLIB::ZLIB)
target_include_directories(madmodem_diagnostics PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}" PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")

add_library(madmodem_cwskimmer STATIC
    modems/cw/skimmer/CwSkimmerTypes.h
    modems/cw/skimmer/CwSkimmerEngine.h
    modems/cw/skimmer/CwSkimmerEngine.cpp
    modems/cw/skimmer/CwCarrierDiscriminator.h
    modems/cw/skimmer/CwCarrierDiscriminator.cpp
    modems/cw/skimmer/CwMorseBeamDecoder.h
    modems/cw/skimmer/CwMorseBeamDecoder.cpp
    modems/cw/skimmer/CwRelativeTimingDecoder.h
    modems/cw/skimmer/CwRelativeTimingDecoder.cpp
    modems/cw/skimmer/CwRelativeTimingTask.h
    modems/cw/skimmer/CwRelativeTimingTask.cpp
    modems/cw/skimmer/SelectedToneCwTracker.h
    modems/cw/skimmer/SelectedToneCwTracker.cpp
)
target_include_directories(madmodem_cwskimmer PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/modems/cw"
    "${CMAKE_CURRENT_SOURCE_DIR}/modems/cw/skimmer"
)
target_link_libraries(madmodem_cwskimmer PUBLIC Threads::Threads)
# This target is pure C++ and has no Q_OBJECT classes. Disable Qt autogen on
# AppleClang/Qt6 as an extra isolation layer: otherwise global AUTOMOC creates
# an unnecessary autogen TU and noisy Qt diagnostics can obscure real errors.
set_target_properties(madmodem_cwskimmer PROPERTIES
    AUTOMOC OFF
    AUTOUIC OFF
    AUTORCC OFF
)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(madmodem_cwskimmer PRIVATE -Wall -Wextra -Wno-unused-function -Wno-unused-variable)
endif()


# -------------------------------------------------------------------------
# The bundled 77-bit message/hash and QRA primitives retain process-global
# state. FT4/FT8, MSK144 and Q65 therefore use one compiled codec target and
# one lock instead of duplicating symbols or pretending per-mode locks isolate
# the common workspace.
# -------------------------------------------------------------------------
add_library(madmodem_weak_signal_codec STATIC
    modems/weak_signal/WeakSignalCodecLock.h
    modems/weak_signal/WeakSignalCodecLock.cpp
    third_party/mshv_gpl/nhash.cpp
    third_party/mshv_gpl/port/HvPackUnpackMsg/pack_unpack_msg77.h
    third_party/mshv_gpl/port/HvPackUnpackMsg/pack_unpack_msg77.cpp
)
target_include_directories(madmodem_weak_signal_codec PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/modems/weak_signal"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mshv_gpl"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mshv_gpl/port"
)
target_link_libraries(madmodem_weak_signal_codec PUBLIC ${QT}::Core Threads::Threads)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(madmodem_weak_signal_codec PRIVATE -Wall -Wextra)
endif()

# -------------------------------------------------------------------------
# IC8TEM: RX noise blanker (NB2) and MSK144 carrier notch, used by every
# decoder before demodulation.
# -------------------------------------------------------------------------
add_library(madmodem_rx_noise STATIC
    dsp/common/RxNoiseBlanker.h
    dsp/common/RxNoiseBlanker.cpp
)
target_link_libraries(madmodem_rx_noise PUBLIC ${QT}::Core)
set_target_properties(madmodem_rx_noise PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(madmodem_rx_noise PRIVATE -Wall -Wextra)
endif()

# -------------------------------------------------------------------------
# Shared streaming resampler used by the native weak-signal engines and by
# the application text-mode decoders. Keep the implementation in one target
# so standalone regression executables link the exact same DSP code as MM.
# -------------------------------------------------------------------------
add_library(madmodem_linear_resampler STATIC
    dsp/text/LinearResampler.h
    dsp/text/LinearResampler.cpp
)
target_include_directories(madmodem_linear_resampler PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/dsp/text"
)
target_link_libraries(madmodem_linear_resampler PUBLIC ${QT}::Core)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(madmodem_linear_resampler PRIVATE -Wall -Wextra)
endif()

# Native FT8/FT4 recovery from pinned MSHV source, isolated from TX/CAT.
find_library(MADMODEM_FFTW3_LIBRARY NAMES fftw3 fftw3-3 libfftw3.so.3)
if(NOT MADMODEM_FFTW3_LIBRARY)
    message(FATAL_ERROR "FT reference recovery requires FFTW3 double precision (libfftw3-dev / fftw / brew fftw)")
endif()
target_link_libraries(madmodem_rx_noise PRIVATE "${MADMODEM_FFTW3_LIBRARY}")
add_library(madmodem_ft_reference STATIC
    modems/ft8/FtReferenceRecovery.h modems/ft8/FtReferenceRecovery.cpp
    third_party/mshv_gpl/ft_reference/budget.cpp
    third_party/mshv_gpl/ft_reference/decoderft8.cpp
    third_party/mshv_gpl/ft_reference/decoderft8var.cpp
    third_party/mshv_gpl/ft_reference/decoderft4.cpp
    third_party/mshv_gpl/ft_reference/decoderpom.cpp
    third_party/mshv_gpl/ft_reference/fft.cpp)
target_include_directories(madmodem_ft_reference PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(madmodem_ft_reference PUBLIC ${QT}::Core madmodem_weak_signal_codec madmodem_diagnostics Threads::Threads "${MADMODEM_FFTW3_LIBRARY}")
include(CheckCXXCompilerFlag)
check_cxx_compiler_flag("-ftrivial-auto-var-init=zero" MADMODEM_FT_AUTO_INIT)
if(MADMODEM_FT_AUTO_INIT)
    target_compile_options(madmodem_ft_reference PRIVATE -ftrivial-auto-var-init=zero)
else()
    message(FATAL_ERROR "FT recovery requires a compiler supporting -ftrivial-auto-var-init=zero; select a current GCC or Clang toolchain")
endif()

# -------------------------------------------------------------------------
# MSK144 native RX/TX engine, including full 144-bit frames and MSK40 hashed
# short messages. Mode-specific coding is bundled here; shared 77-bit
# message/hash code belongs to madmodem_weak_signal_codec.
# -------------------------------------------------------------------------
add_library(madmodem_msk144 STATIC
    modems/msk144/Msk144Decoder.h
    modems/msk144/Msk144Decoder.cpp
    modems/msk144/tx/Msk144Transmitter.h
    modems/msk144/tx/Msk144Transmitter.cpp
    third_party/mshv_gpl/HvTxW/hvqthloc.cpp
    third_party/mshv_gpl/port/HvGenMsk/genmesage_msk.cpp
    third_party/mshv_gpl/port/HvPackUnpackMsg/pack_msg.cpp
    third_party/mshv_gpl/port/HvPackUnpackMsg/unpack_msg.cpp
)
target_include_directories(madmodem_msk144 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/modems/msk144"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mshv_gpl"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mshv_gpl/port"
)
target_link_libraries(madmodem_msk144 PUBLIC madmodem_weak_signal_codec ${QT}::Core ${QT}::Widgets Threads::Threads)
target_link_libraries(madmodem_msk144 PUBLIC madmodem_linear_resampler madmodem_rx_noise)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(madmodem_msk144 PRIVATE -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-sign-compare -Wno-unused-parameter)
endif()



# -------------------------------------------------------------------------
# Q65A/B/C/D native RX/TX engine. QRA primitives are bundled here and shared
# message/hash code is linked from madmodem_weak_signal_codec; the demodulator
# has no optional FFT or runtime backend.
# -------------------------------------------------------------------------
add_library(madmodem_q65 STATIC
    modems/q65/Q65Decoder.h
    modems/q65/Q65Decoder.cpp
    modems/q65/Q65NativeEngine.h
    modems/q65/Q65NativeEngine.cpp
    modems/q65/Q65Mode.h
    modems/q65/tx/Q65Transmitter.h
    modems/q65/tx/Q65Transmitter.cpp
    third_party/mshv_gpl/port/HvGenQ65/gen_q65.cpp
    third_party/mshv_gpl/port/HvGenQ65/q65_subs.cpp
)
target_include_directories(madmodem_q65 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/modems/q65"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mshv_gpl"
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/mshv_gpl/port"
)
target_link_libraries(madmodem_q65 PUBLIC madmodem_weak_signal_codec ${QT}::Core ${QT}::Widgets Threads::Threads)
target_link_libraries(madmodem_q65 PUBLIC madmodem_linear_resampler madmodem_rx_noise)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(madmodem_q65 PRIVATE -Wall -Wextra -Wno-unused-function -Wno-unused-variable -Wno-sign-compare -Wno-unused-parameter)
endif()

# -------------------------------------------------------------------------
# Sources
# -------------------------------------------------------------------------

add_executable(MadModem
    main.cpp
    FtCqWorkListUi.cpp
    FtDecodeFilterUi.cpp
    mainwindow.cpp
    FtAutomationLog.cpp
    updates/UpdateController.cpp updates/UpdateController.h
    callsign/QrzLookupPanel.cpp callsign/QrzLookupPanel.h widgets/FrequencyScaleTicks.h
    widgets/CurrentPageStack.h
    mainwindow.h
    mainwindow.ui
    resources.qrc
    audio/AudioEngine.cpp
    audio/BoundedAudioDispatcher.cpp
    audio/RxAudioRecorder.h
    audio/RxAudioRecorder.cpp
    audio/AudioEngine.h
    audio/BoundedAudioDispatcher.h
    audio/WavFileReader.cpp
    audio/WavFileReader.h
    audio/TxAudioEngine.cpp
    audio/TxAudioEngine.h
    audio/TxOutputDevice.h
    audio/FtTxWorker.cpp
    audio/FtTxWorker.h
    audio/AudioBlock.h
    widgets/WaterfallWidget.h
    widgets/SkimmerOverlay.cpp widgets/SkimmerOverlay.h
    widgets/WaterfallWidget.cpp
    widgets/RttyScopeWidget.h
    widgets/RttyScopeWidget.cpp
    widgets/QsoMapWidget.h
    widgets/QsoMapWidget.cpp
    widgets/RadioTelescopeHeatmapWidget.h
    widgets/RadioTelescopeHeatmapWidget.cpp
    widgets/CwDiagnosticWidget.h
    widgets/CwDiagnosticWidget.cpp
    widgets/RxNoiseBlankerMenu.h
    widgets/RxNoiseBlankerMenu.cpp
    rig/PowerSwrWindow.h
    rig/PowerSwrWindow.cpp
    callsign/LocatorSources.h
    callsign/LocatorSources.cpp
    callsign/LotwUsers.h
    callsign/LotwUsers.cpp
    utils/RuntimeI18n.h
    utils/RuntimeI18n.cpp
    utils/CockpitTheme.h
    utils/CockpitTheme.cpp utils/WindowResize.cpp
    utils/SystemResourceManager.h
    utils/SystemResourceManager.cpp
    dsp/DspEngine.h
    dsp/DspEngine.cpp
    dsp/WaterfallLeveler.cpp
    dsp/common/DspConditioner.h
    dsp/common/DspConditioner.cpp
    dsp/cpu/CpuFeatures.h
    dsp/cpu/CpuFeatures.cpp
    dsp/text/Nco.h
    dsp/text/Nco.cpp
    dsp/text/BaudAwareFilter.h
    dsp/text/BaudAwareFilter.cpp
    dsp/text/AtcDetector.h
    dsp/text/AtcDetector.cpp
    dsp/text/SymbolClockDpll.h
    dsp/text/SymbolClockDpll.cpp
    dsp/text/SoftSquelch.h
    dsp/text/SoftSquelch.cpp
    dsp/text/GoertzelToneBank.h
    dsp/text/GoertzelToneBank.cpp
    widgets/FaxImageWidget.h
    widgets/FaxImageWidget.cpp
    modems/weatherfax/WeatherFaxDecoder.h
    modems/weatherfax/WeatherFaxDecoder.cpp
    core/tx/TxModulator.h
    modems/weatherfax/tx/WeatherFaxTransmitter.h
    modems/weatherfax/tx/WeatherFaxTransmitter.cpp
    modems/sstv/tx/SstvTransmitter.h
    modems/sstv/tx/SstvTransmitter.cpp
    modems/rtty/tx/RttyTransmitter.h
    modems/rtty/tx/RttyTransmitter.cpp
    modems/bpsk31/tx/Bpsk31Transmitter.h
    modems/bpsk31/tx/Bpsk31Transmitter.cpp
    modems/cw/tx/CwTransmitter.h
    modems/cw/tx/CwMorseSequence.cpp
    modems/cw/tx/CwMorseSequence.h
    modems/cw/tx/CwSerialTransmitter.cpp
    modems/cw/tx/CwSerialTransmitter.h
    dialogs/CwTxSettingsDialog.cpp
    dialogs/CwTxSettingsDialog.h
    modems/cw/tx/CwTransmitter.cpp
    modems/mfsk/tx/MfskTransmitter.h
    modems/mfsk/tx/MfskTransmitter.cpp
    modems/hell/tx/HellschreiberTransmitter.h
    modems/hell/tx/HellschreiberTransmitter.cpp
    modems/ft8/tx/Ft8Transmitter.h
    modems/ft8/tx/Ft8Transmitter.cpp
    modems/radiotelescope/RadioTelescopeMode.h
    modems/msk144/Msk144Mode.h
    modems/msk144/tx/Msk144Transmitter.h
    dsp/FrequencyMarker.h
    modems/sstv/SstvModeDefinition.h
    modems/sstv/SstvModeDefinition.cpp
    modems/sstv/SstvDecoder.h
    modems/sstv/SstvDecoder.cpp
    third_party/mmsstv_lgpl/MmsstvRxCore.h
    third_party/mmsstv_lgpl/MmsstvRxCore.cpp
    modems/rtty/RttyDecoder.h
    modems/rtty/RttyDecoder.cpp
    modems/rtty/RttyMultiDecoder.h
    modems/rtty/RttyMultiDecoder.cpp
    modems/rtty/contest/RttyContestRules.h
    runtime/SstvImageArchive.cpp
    runtime/SstvImageArchive.h
    runtime/RxDecoderWorker.cpp
    runtime/RxDecoderWorker.h
    runtime/LogbookIndexWorker.h
    runtime/LogbookIndexWorker.cpp
    runtime/TextAssistWorker.h
    runtime/TextAssistWorker.cpp
    utils/SerialPortEndpoint.h
    runtime/CwSerialTxSession.cpp
    runtime/AsyncCatCommand.h
    modems/rtty/contest/RttyContestRules.cpp
    modems/bpsk31/Bpsk31Decoder.h
    modems/bpsk31/Bpsk31Decoder.cpp
    modems/mfsk/MfskDecoder.h
    modems/mfsk/MfskDecoder.cpp
    modems/cw/CwDecoder.h
    modems/cw/CwDecoder.cpp
    modems/cw/neural/CwNeuralDecoder.cpp
    modems/cw/neural/CwNeuralDecoder.h
    modems/cw/CwBandSkimmer.cpp modems/cw/CwBandSkimmer.h modems/cw/CwBandSkimmerWorker.h dsp/text/SkimmerSpot.h dsp/text/SkimmerCqTracker.h
    modems/hell/HellschreiberDecoder.h
    modems/hell/HellschreiberDecoder.cpp
    modems/ft8/Ft8Mode.h
    modems/ft8/Ft8Mode.cpp
    modems/ft8/FtSlotMemory.h
    modems/ft8/Ft8RepeatRecovery.h
    modems/ft8/Ft8RxDecoder.h
    modems/ft8/Ft8RxDecoder.cpp
    modems/ft8/FtNativeSpectrum.h
    modems/ft8/FtCoherentAlignment.h
    modems/ft8/FtSignalEnvelope.h
    modems/ft8/FtLdpcCheck.h
    dsp/FftwPlannerLock.h
    dsp/gpu/FtSyncCompute.cpp
    modems/ft8/FtDecodedText.h
    modems/ft8/FtDecodedText.cpp
    modems/ft8/FtDecodeFilter.h
    modems/ft8/FtDecodeFilter.cpp
    modems/ft8/FtStandardMessageSet.h
    modems/ft8/FtStandardMessageSet.cpp
    modems/ft8/FtQsoSequencer.h
    modems/ft8/FtQsoSession.h
    modems/ft8/FtQsoSession.cpp
    modems/ft8/FtTxPlan.h
    modems/ft8/FtQsoSequencer.cpp
    modems/ft8/FtSlotScheduler.h
    modems/ft8/FtSlotScheduler.cpp
    third_party/decodium_gpl/port/NtpClient.hpp
    third_party/decodium_gpl/port/NtpClient.cpp
    third_party/mshv_gpl/port/genpom.h
    third_party/mshv_gpl/port/genpom.cpp
    third_party/mshv_gpl/port/HvGenFt8/gen_ft8.h
    third_party/mshv_gpl/port/HvGenFt8/gen_ft8.cpp
    third_party/mshv_gpl/port/HvGenFt8/bpdecode_ft8_174_91.h
    third_party/mshv_gpl/port/HvGenFt4/gen_ft4.h
    third_party/mshv_gpl/port/HvGenFt4/gen_ft4.cpp
    dsp/FrequencyTracker.h
    dsp/FrequencyTracker.cpp
    settings/AppSettings.h
    settings/AppSettings.cpp
    dialogs/HelpDialog.h
    dialogs/HelpDialog.cpp
    dialogs/BandSchedulerDialog.h
    dialogs/BandSchedulerDialog.cpp
    dialogs/AppSettingsDialog.h
    dialogs/AppSettingsDialog.cpp
    dialogs/AudioSettingsDialog.ui
    dialogs/AudioSettingsDialog.h
    dialogs/AudioSettingsDialog.cpp
    dialogs/SoundCardCalibrationDialog.h
    dialogs/SoundCardCalibrationDialog.cpp
    dialogs/TextMacroSettingsDialog.h
    dialogs/TextMacroSettingsDialog.cpp
    dialogs/LogbookDialog.h
    dialogs/LogbookDialog.cpp
    third_party/qlog_gpl/QLogSmartSearchBox.cpp third_party/qlog_gpl/QLogSmartSearchBox.h
    third_party/qlog_gpl/QSOFilterDateRange.cpp third_party/qlog_gpl/QSOFilterDateRange.h
    dialogs/ContestExportWizard.cpp
    dialogs/ContestExportWizard.h
    logbook/ContestExport.h
    logbook/ContestExchange.cpp
    logbook/ContestExchange.h
    dialogs/LogbookSettingsDialog.h
    dialogs/LogbookSettingsDialog.cpp
    dialogs/RigControlSettingsDialog.h
    dialogs/RigControlSettingsDialog.cpp
    rig/HamlibController.h
    rig/HamlibController.cpp
    rotator/CatRotatorController.h
    rotator/CatRotatorController.cpp
    rotator/RotatorPeakSearch.h
    rotator/RotatorPeakSearch.cpp
    rotator/CatRotatorPanel.h
    rotator/CatRotatorPanel.cpp
    rotator/NavballWidget.h
    rotator/NavballWidget.cpp
    dialogs/SstvImageEditorDialog.h
    dialogs/SstvImageEditorDialog.cpp
    logbook/AdifLogbook.h
    logbook/AdifLogbook.cpp
    logbook/QLogBackend.cpp
    logbook/QLogBackend.h
    logbook/QLogProtocol.h
    network/QsoUdpBroadcaster.h
    network/QsoUdpBroadcaster.cpp
    dxcc/CtyCountryFile.h
    dxcc/CtyCountryFile.cpp
)

# -------------------------------------------------------------------------
# Windows resources
# -------------------------------------------------------------------------

if(WIN32)
    set_target_properties(MadModem PROPERTIES
        WIN32_EXECUTABLE ON
    )

    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/madmodem.rc")
        target_sources(MadModem PRIVATE
            madmodem.rc
        )
    endif()
endif()

# -------------------------------------------------------------------------
# macOS application bundle
# -------------------------------------------------------------------------

if(APPLE AND MADMODEM_MACOS_BUNDLE)
    if(NOT CMAKE_OSX_DEPLOYMENT_TARGET)
        set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS deployment target" FORCE)
    endif()
    set(MADMODEM_MACOS_BUNDLE_ID "org.iz6nnh.madmodem" CACHE STRING "macOS bundle identifier")
    set(MADMODEM_MACOS_ICON "${CMAKE_CURRENT_BINARY_DIR}/MadModem.icns")

    add_custom_command(
        OUTPUT "${MADMODEM_MACOS_ICON}"
        COMMAND "${CMAKE_COMMAND}"
            "-DINPUT_ICON=${CMAKE_CURRENT_SOURCE_DIR}/icons/madmodem_1024.png"
            "-DOUTPUT_ICON=${MADMODEM_MACOS_ICON}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/macos/GenerateMacOSIcon.cmake"
        DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/icons/madmodem_1024.png"
                "${CMAKE_CURRENT_SOURCE_DIR}/cmake/macos/GenerateMacOSIcon.cmake"
        COMMENT "Generating MadModem.icns for macOS bundle"
        VERBATIM
    )

    target_sources(MadModem PRIVATE "${MADMODEM_MACOS_ICON}")
    set_source_files_properties("${MADMODEM_MACOS_ICON}" PROPERTIES
        MACOSX_PACKAGE_LOCATION "Resources"
    )

    set_target_properties(MadModem PROPERTIES
        MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_BUNDLE_NAME "MadModem"
        MACOSX_BUNDLE_GUI_IDENTIFIER "${MADMODEM_MACOS_BUNDLE_ID}"
        MACOSX_BUNDLE_ICON_FILE "MadModem.icns"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/macos/Info.plist.in"
    )

    # MadModem expects cty.csv beside QCoreApplication::applicationDirPath().
    # In a macOS bundle that is Contents/MacOS, so copy it there for unsigned CI packages.
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cty.csv")
        add_custom_command(TARGET MadModem POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "${CMAKE_CURRENT_SOURCE_DIR}/cty.csv"
                "$<TARGET_BUNDLE_CONTENT_DIR:MadModem>/MacOS/cty.csv"
            COMMENT "Copying cty.csv into MadModem.app/Contents/MacOS"
            VERBATIM
        )
    endif()

endif()


add_dependencies(MadModem MadModemHelpFiles)
if(TARGET MadModemQtHelp)
    add_dependencies(MadModem MadModemQtHelp)
endif()

# Keep string literals and resource-generated UI text UTF-8 on Windows/MinGW/MSVC.
if(MSVC)
    target_compile_options(MadModem PRIVATE /utf-8)
elseif(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    # Apple Clang already emits UTF-8 narrow strings by default; keep only the
    # explicit input encoding flag to avoid compiler-version-specific charset
    # option issues on GitHub macOS runners.
    target_compile_options(MadModem PRIVATE -finput-charset=UTF-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(MadModem PRIVATE -finput-charset=UTF-8 -fexec-charset=UTF-8)
endif()

target_compile_definitions(MadModem PRIVATE MADMODEM_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
# -------------------------------------------------------------------------
# Link libraries
# -------------------------------------------------------------------------


# Copy the external, data-driven RTTY/CW contest rule databases next to the executable.
# Contest rules are intentionally not compiled into MadModem: replacing these files
# updates exchanges/macros/scoring without rebuilding the application.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules" "${CMAKE_CURRENT_BINARY_DIR}/rtty_rules" COPYONLY)
    add_custom_command(TARGET MadModem POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules"
            "$<TARGET_FILE_DIR:MadModem>/rtty_rules"
        COMMENT "Copying external rtty_rules next to MadModem"
        VERBATIM)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cw_rules")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cw_rules" "${CMAKE_CURRENT_BINARY_DIR}/cw_rules" COPYONLY)
    add_custom_command(TARGET MadModem POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/cw_rules"
            "$<TARGET_FILE_DIR:MadModem>/cw_rules"
        COMMENT "Copying external cw_rules next to MadModem"
        VERBATIM)
endif()

# Copy optional country-files.com cty.csv next to the build executable.
# Users can replace this file with a fresh download without rebuilding.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cty.csv")
    configure_file("${CMAKE_CURRENT_SOURCE_DIR}/cty.csv" "${CMAKE_CURRENT_BINARY_DIR}/cty.csv" COPYONLY)
endif()

target_include_directories(MadModem PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/third_party/opencl_headers" "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/generated")
set_property(TARGET MadModem PROPERTY AUTOUIC_SEARCH_PATHS "${CMAKE_CURRENT_SOURCE_DIR}")
if(WIN32)
    target_link_libraries(MadModem PRIVATE winmm)
endif()

target_link_libraries(MadModem PRIVATE
    madmodem_ft_reference
    madmodem_diagnostics
    madmodem_cwskimmer
    madmodem_msk144
    madmodem_q65
    madmodem_weak_signal_codec
    madmodem_linear_resampler
    madmodem_rx_noise
    ${QT}::Widgets
    ${QT}::SerialPort
    ${QT}::Multimedia
    ${QT}::PrintSupport
    ${QT}::Network
)
if(MADMODEM_WITH_QT_LOCATION)
    target_compile_definitions(MadModem PRIVATE MADMODEM_WITH_QT_LOCATION=1)
    target_link_libraries(MadModem PRIVATE
        ${QT}::Quick
        ${QT}::Qml
        ${QT}::Location
        ${QT}::Positioning
    )
endif()
if(MADMODEM_WITH_QT_HELP)
    target_compile_definitions(MadModem PRIVATE MADMODEM_WITH_QT_HELP=1)
    target_link_libraries(MadModem PRIVATE ${QT}::Help)
endif()
if(QT STREQUAL "Qt6")
    target_link_libraries(MadModem PRIVATE Qt6::OpenGLWidgets)
endif()

include(GNUInstallDirs)

option(MADMODEM_BUILD_QLOG "Build the native QLog logbook companion" ON)
if(MADMODEM_BUILD_QLOG)
    enable_language(C)
    add_subdirectory(third_party/qlog_native)
    add_dependencies(MadModem qlog-madmodem)
    target_compile_definitions(MadModem PRIVATE MADMODEM_EXPECT_QLOG=1)
    if(APPLE)
        add_custom_command(TARGET MadModem POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
                $<TARGET_FILE:qlog-madmodem> $<TARGET_FILE_DIR:MadModem> VERBATIM)
    endif()
endif()


# -------------------------------------------------------------------------
# Required bundled/system Hamlib CAT/PTT support
# -------------------------------------------------------------------------
#
# v1.18 keeps the policy from "optional stub if missing" to "real Hamlib
# must be linked" by default.  The source package includes Hamlib under
# third_party/hamlib_lgpl/source and the build scripts compile it before
# configuring MadModem.
#
# Native Linux:
#   ./third_party/hamlib_lgpl/build_hamlib.sh
#   cmake -S . -B build-linux -DHAMLIB_ROOT=$PWD/third_party/hamlib_lgpl/install-linux-x86_64
#
# Windows via MXE:
#   ./third_party/hamlib_lgpl/build_hamlib_mxe.sh
#   $MXE_ROOT/usr/bin/x86_64-w64-mingw32.static-cmake -S . -B build-win64-static \
#       -DHAMLIB_ROOT=$PWD/third_party/hamlib_lgpl/install-win64-static

option(MADMODEM_REQUIRE_HAMLIB
    "Fail configuration when Hamlib is not available. v1.40 defaults this ON for all-in-one CAT/PTT builds."
    ON)

set(HAMLIB_ROOT "" CACHE PATH "Hamlib install prefix produced by bundled build scripts or a system prefix")
set(MADMODEM_BUNDLED_HAMLIB_PREFIX_LINUX
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/hamlib_lgpl/install-linux-x86_64"
    CACHE PATH "Native Linux Hamlib prefix produced by third_party/hamlib_lgpl/build_hamlib.sh")
set(MADMODEM_BUNDLED_HAMLIB_PREFIX_WIN64_STATIC
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/hamlib_lgpl/install-win64-static"
    CACHE PATH "Windows/MXE Hamlib prefix produced by third_party/hamlib_lgpl/build_hamlib_mxe.sh")
set(MADMODEM_BUNDLED_HAMLIB_PREFIX_LEGACY
    "${CMAKE_CURRENT_SOURCE_DIR}/third_party/hamlib_lgpl/install"
    CACHE PATH "Legacy bundled Hamlib prefix")

set(_MADMODEM_HAMLIB_HINTS)
if(HAMLIB_ROOT)
    list(APPEND _MADMODEM_HAMLIB_HINTS "${HAMLIB_ROOT}")
endif()
if(WIN32 AND EXISTS "${MADMODEM_BUNDLED_HAMLIB_PREFIX_WIN64_STATIC}")
    list(APPEND _MADMODEM_HAMLIB_HINTS "${MADMODEM_BUNDLED_HAMLIB_PREFIX_WIN64_STATIC}")
endif()
if(UNIX AND NOT APPLE AND EXISTS "${MADMODEM_BUNDLED_HAMLIB_PREFIX_LINUX}")
    list(APPEND _MADMODEM_HAMLIB_HINTS "${MADMODEM_BUNDLED_HAMLIB_PREFIX_LINUX}")
endif()
if(EXISTS "${MADMODEM_BUNDLED_HAMLIB_PREFIX_LEGACY}")
    list(APPEND _MADMODEM_HAMLIB_HINTS "${MADMODEM_BUNDLED_HAMLIB_PREFIX_LEGACY}")
endif()

option(MADMODEM_AUTOBUILD_HAMLIB
    "Automatically build bundled Hamlib from source during CMake configuration when it is missing."
    OFF)

if(MADMODEM_AUTOBUILD_HAMLIB)
    set(_MADMODEM_AUTOBUILD_PREFIX "")
    set(_MADMODEM_AUTOBUILD_SCRIPT "")
    if(WIN32)
        set(_MADMODEM_AUTOBUILD_PREFIX "${MADMODEM_BUNDLED_HAMLIB_PREFIX_WIN64_STATIC}")
        set(_MADMODEM_AUTOBUILD_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/hamlib_lgpl/build_hamlib_mxe.sh")
    elseif(UNIX AND NOT APPLE)
        set(_MADMODEM_AUTOBUILD_PREFIX "${MADMODEM_BUNDLED_HAMLIB_PREFIX_LINUX}")
        set(_MADMODEM_AUTOBUILD_SCRIPT "${CMAKE_CURRENT_SOURCE_DIR}/third_party/hamlib_lgpl/build_hamlib.sh")
    endif()

    if(_MADMODEM_AUTOBUILD_PREFIX AND _MADMODEM_AUTOBUILD_SCRIPT
       AND EXISTS "${_MADMODEM_AUTOBUILD_SCRIPT}"
       AND NOT EXISTS "${_MADMODEM_AUTOBUILD_PREFIX}/include/hamlib/rig.h")
        message(STATUS "Bundled Hamlib is missing; building it now: ${_MADMODEM_AUTOBUILD_PREFIX}")
        execute_process(
            COMMAND ${CMAKE_COMMAND} -E env
                    "HAMLIB_PREFIX=${_MADMODEM_AUTOBUILD_PREFIX}"
                    "HAMLIB_STATIC=on"
                    "HAMLIB_SHARED=off"
                    "${_MADMODEM_AUTOBUILD_SCRIPT}"
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            RESULT_VARIABLE _hamlib_build_result
        )
        if(NOT _hamlib_build_result EQUAL 0)
            message(WARNING "Bundled Hamlib auto-build failed with exit code ${_hamlib_build_result}")
        endif()
    endif()

    if(_MADMODEM_AUTOBUILD_PREFIX AND EXISTS "${_MADMODEM_AUTOBUILD_PREFIX}")
        list(PREPEND _MADMODEM_HAMLIB_HINTS "${_MADMODEM_AUTOBUILD_PREFIX}")
    endif()
endif()

# Prefer pkg-config because it carries static-link dependencies on platforms
# such as MinGW/MXE.  Fall back to explicit prefix probing, then to normal
# find_path/find_library.  The explicit prefix step is important for MXE because
# CMAKE_FIND_ROOT_PATH can otherwise re-root absolute HAMLIB_ROOT hints and miss
# third_party/hamlib_lgpl/install-win64-static even when Hamlib was built there.
list(REMOVE_DUPLICATES _MADMODEM_HAMLIB_HINTS)
if(_MADMODEM_HAMLIB_HINTS)
    message(STATUS "Hamlib search prefixes: ${_MADMODEM_HAMLIB_HINTS}")
endif()

set(_MADMODEM_ORIGINAL_PKG_CONFIG_PATH "$ENV{PKG_CONFIG_PATH}")
set(_MADMODEM_ORIGINAL_PKG_CONFIG_LIBDIR "$ENV{PKG_CONFIG_LIBDIR}")
set(_MADMODEM_HAMLIB_PKGCONFIG_DIRS)
foreach(_prefix IN LISTS _MADMODEM_HAMLIB_HINTS)
    if(EXISTS "${_prefix}/lib/pkgconfig")
        list(APPEND _MADMODEM_HAMLIB_PKGCONFIG_DIRS "${_prefix}/lib/pkgconfig")
    endif()
    if(EXISTS "${_prefix}/lib64/pkgconfig")
        list(APPEND _MADMODEM_HAMLIB_PKGCONFIG_DIRS "${_prefix}/lib64/pkgconfig")
    endif()
endforeach()
list(REMOVE_DUPLICATES _MADMODEM_HAMLIB_PKGCONFIG_DIRS)

foreach(_pcdir IN LISTS _MADMODEM_HAMLIB_PKGCONFIG_DIRS)
    if("$ENV{PKG_CONFIG_PATH}" STREQUAL "")
        set(ENV{PKG_CONFIG_PATH} "${_pcdir}")
    else()
        set(ENV{PKG_CONFIG_PATH} "${_pcdir}:$ENV{PKG_CONFIG_PATH}")
    endif()
endforeach()

# With MXE/static cross builds PKG_CONFIG_LIBDIR is often restricted to the MXE
# sysroot.  Add the private Hamlib pkgconfig directory there too so target
# pkg-config can see hamlib.pc without using any native .pc files.
if(CMAKE_CROSSCOMPILING)
    foreach(_pcdir IN LISTS _MADMODEM_HAMLIB_PKGCONFIG_DIRS)
        if("$ENV{PKG_CONFIG_LIBDIR}" STREQUAL "")
            set(ENV{PKG_CONFIG_LIBDIR} "${_pcdir}")
        else()
            set(ENV{PKG_CONFIG_LIBDIR} "${_pcdir}:$ENV{PKG_CONFIG_LIBDIR}")
        endif()
    endforeach()
endif()

find_package(PkgConfig QUIET)
if(PKG_CONFIG_FOUND)
    pkg_check_modules(HAMLIB_PC QUIET IMPORTED_TARGET hamlib)
endif()

# Do not leak project-specific pkg-config search paths into later configure
# checks or parent projects that include MadModem as a subdirectory.
set(ENV{PKG_CONFIG_PATH} "${_MADMODEM_ORIGINAL_PKG_CONFIG_PATH}")
set(ENV{PKG_CONFIG_LIBDIR} "${_MADMODEM_ORIGINAL_PKG_CONFIG_LIBDIR}")

set(MADMODEM_HAMLIB_FOUND OFF)
set(HAMLIB_LIBRARY_DIR "")
set(HAMLIB_INCLUDE_DIR "")
set(HAMLIB_LIBRARY "")

if(TARGET PkgConfig::HAMLIB_PC)
    target_compile_definitions(MadModem PRIVATE MADMODEM_WITH_HAMLIB=1)
    target_link_libraries(MadModem PRIVATE PkgConfig::HAMLIB_PC)
    # MSYS2/MinGW static Hamlib can reference GetAdaptersAddresses from iphlpapi.
    # Keep this Windows-only and leave all non-Windows link lines unchanged.
    if(WIN32)
        target_link_libraries(MadModem PRIVATE ws2_32 setupapi winmm iphlpapi)
    endif()
    if(HAMLIB_PC_LIBRARY_DIRS)
        list(GET HAMLIB_PC_LIBRARY_DIRS 0 HAMLIB_LIBRARY_DIR)
    endif()
    set(MADMODEM_HAMLIB_FOUND ON)
    message(STATUS "Hamlib support enabled via pkg-config: ${HAMLIB_PC_VERSION}")
else()
    # First, trust an explicit install prefix by checking the concrete files.
    # This avoids MXE root-path rewriting problems seen with find_path/find_library.
    foreach(_prefix IN LISTS _MADMODEM_HAMLIB_HINTS)
        if(NOT HAMLIB_INCLUDE_DIR AND EXISTS "${_prefix}/include/hamlib/rig.h")
            set(_MADMODEM_HAMLIB_CANDIDATE_LIBS
                "${_prefix}/lib/libhamlib.a"
                "${_prefix}/lib/libhamlib.dll.a"
                "${_prefix}/lib/libhamlib-4.a"
                "${_prefix}/lib/libhamlib-4.dll.a"
                "${_prefix}/lib/hamlib.lib"
                "${_prefix}/lib64/libhamlib.a"
                "${_prefix}/lib64/libhamlib.dll.a"
                "${_prefix}/lib64/libhamlib-4.a"
                "${_prefix}/lib64/libhamlib-4.dll.a"
                "${_prefix}/lib64/hamlib.lib"
            )
            foreach(_lib IN LISTS _MADMODEM_HAMLIB_CANDIDATE_LIBS)
                if(EXISTS "${_lib}")
                    set(HAMLIB_INCLUDE_DIR "${_prefix}/include")
                    set(HAMLIB_LIBRARY "${_lib}")
                    message(STATUS "Hamlib explicit prefix match: ${_prefix}")
                    break()
                endif()
            endforeach()
        endif()
    endforeach()

    if(NOT HAMLIB_INCLUDE_DIR OR NOT HAMLIB_LIBRARY)
        find_path(HAMLIB_INCLUDE_DIR
            NAMES hamlib/rig.h
            HINTS ${_MADMODEM_HAMLIB_HINTS}
            PATH_SUFFIXES include
            NO_DEFAULT_PATH
        )
        find_library(HAMLIB_LIBRARY
            NAMES hamlib hamlib-4 libhamlib libhamlib-4
            HINTS ${_MADMODEM_HAMLIB_HINTS}
            PATH_SUFFIXES lib lib64
            NO_DEFAULT_PATH
        )
    endif()

    if(NOT HAMLIB_INCLUDE_DIR OR NOT HAMLIB_LIBRARY)
        find_path(HAMLIB_INCLUDE_DIR
            NAMES hamlib/rig.h
            HINTS ${_MADMODEM_HAMLIB_HINTS}
            PATH_SUFFIXES include
        )
        find_library(HAMLIB_LIBRARY
            NAMES hamlib hamlib-4 libhamlib libhamlib-4
            HINTS ${_MADMODEM_HAMLIB_HINTS}
            PATH_SUFFIXES lib lib64
        )
    endif()

    if(HAMLIB_INCLUDE_DIR AND HAMLIB_LIBRARY)
        target_compile_definitions(MadModem PRIVATE MADMODEM_WITH_HAMLIB=1)
        target_include_directories(MadModem PRIVATE ${HAMLIB_INCLUDE_DIR})
        target_link_libraries(MadModem PRIVATE ${HAMLIB_LIBRARY})
        get_filename_component(HAMLIB_LIBRARY_DIR "${HAMLIB_LIBRARY}" DIRECTORY)

        # Direct static fallback dependencies.  pkg-config is preferred because
        # it is more exact, especially for MXE; these are the common minimums.
        if(UNIX AND NOT APPLE)
            target_link_libraries(MadModem PRIVATE m pthread ${CMAKE_DL_LIBS})
        endif()
        if(WIN32)
            target_link_libraries(MadModem PRIVATE ws2_32 setupapi winmm iphlpapi)
        endif()

        set(MADMODEM_HAMLIB_FOUND ON)
        message(STATUS "Hamlib support enabled: ${HAMLIB_LIBRARY}")
    endif()
endif()

if(NOT MADMODEM_HAMLIB_FOUND)
    set(_msg "Hamlib was not found. v1.40 requires Hamlib for all-in-one CAT/PTT builds.
"
             "Searched prefixes: ${_MADMODEM_HAMLIB_HINTS}
"
             "Build the bundled copy first:
"
             "  Linux:   ./third_party/hamlib_lgpl/build_hamlib.sh
"
             "  Windows: ./third_party/hamlib_lgpl/build_hamlib_mxe.sh
"
             "Then re-run CMake with -DHAMLIB_ROOT=<that install prefix>.
"
             "Set -DMADMODEM_REQUIRE_HAMLIB=OFF only for developer stub builds.")
    if(MADMODEM_REQUIRE_HAMLIB)
        message(FATAL_ERROR "${_msg}")
    else()
        message(WARNING "${_msg}")
    endif()
endif()

# If a dynamic bundled Hamlib is used on Linux, make development runs work and
# install the runtime library beside the application.  Static Hamlib builds need
# no runtime copy.
if(MADMODEM_HAMLIB_FOUND AND HAMLIB_LIBRARY_DIR)
    if(HAMLIB_LIBRARY_DIR MATCHES "third_party/hamlib_lgpl")
        if(UNIX AND NOT APPLE)
            set_target_properties(MadModem PROPERTIES
                BUILD_RPATH "${HAMLIB_LIBRARY_DIR}"
                INSTALL_RPATH "\$ORIGIN/../lib;\$ORIGIN")
        endif()
        file(GLOB MADMODEM_HAMLIB_RUNTIME_LIBS
            "${HAMLIB_LIBRARY_DIR}/libhamlib.so*"
            "${HAMLIB_LIBRARY_DIR}/libhamlib*.dylib"
            "${HAMLIB_LIBRARY_DIR}/hamlib*.dll"
            "${HAMLIB_LIBRARY_DIR}/libhamlib*.dll"
        )
        if(MADMODEM_HAMLIB_RUNTIME_LIBS)
            install(FILES ${MADMODEM_HAMLIB_RUNTIME_LIBS}
                DESTINATION ${CMAKE_INSTALL_LIBDIR})
        endif()
    endif()
endif()

# -------------------------------------------------------------------------
# Install
# -------------------------------------------------------------------------

install(TARGETS MadModem
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    BUNDLE DESTINATION .
)

# Native regression tests are registered with CTest so CI can protect the
# timing-sensitive production components instead of only producing packages.
include(CTest)
if(BUILD_TESTING AND MADMODEM_BUILD_QLOG AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(Python3 QUIET COMPONENTS Interpreter)
    if(Python3_Interpreter_FOUND)
        add_test(NAME madmodem_qlog_native_regression
            COMMAND ${Python3_EXECUTABLE} "${PROJECT_SOURCE_DIR}/tests/QLogNativeRegression.py" $<TARGET_FILE:qlog-madmodem>)
        set_tests_properties(madmodem_qlog_native_regression PROPERTIES TIMEOUT 60)
    endif()
endif()
if(BUILD_TESTING)
    add_executable(madmodem_ft_timing_policy tests/FtTimingPolicyRegression.cpp)
    set_target_properties(madmodem_ft_timing_policy PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME madmodem_ft_timing_policy COMMAND madmodem_ft_timing_policy)
    set_tests_properties(madmodem_ft_timing_policy PROPERTIES TIMEOUT 10)
    add_executable(madmodem_ft_reference_budget
        tests/FtReferenceBudgetRegression.cpp
        tests/FtReferenceBudgetPeer.cpp
        third_party/mshv_gpl/ft_reference/budget.cpp)
    target_include_directories(madmodem_ft_reference_budget PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(madmodem_ft_reference_budget PRIVATE Threads::Threads)
    set_target_properties(madmodem_ft_reference_budget PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME madmodem_ft_reference_budget COMMAND madmodem_ft_reference_budget)
    set_tests_properties(madmodem_ft_reference_budget PROPERTIES TIMEOUT 10)
    add_executable(madmodem_ft_ldpc_check tests/FtLdpcCheckRegression.cpp)
    target_include_directories(madmodem_ft_ldpc_check PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME madmodem_ft_ldpc_check COMMAND madmodem_ft_ldpc_check)
    set_tests_properties(madmodem_ft_ldpc_check PROPERTIES TIMEOUT 30)
    add_executable(madmodem_ft_native_spectrum tests/FtNativeSpectrumRegression.cpp)
    target_include_directories(madmodem_ft_native_spectrum PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_ft_native_spectrum PRIVATE Threads::Threads "${MADMODEM_FFTW3_LIBRARY}")
    add_test(NAME madmodem_ft_native_spectrum COMMAND madmodem_ft_native_spectrum)
    set_tests_properties(madmodem_ft_native_spectrum PROPERTIES TIMEOUT 30)
    add_executable(madmodem_ft_coherent_alignment tests/FtCoherentAlignmentRegression.cpp)
    target_include_directories(madmodem_ft_coherent_alignment PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME madmodem_ft_coherent_alignment COMMAND madmodem_ft_coherent_alignment)
    set_tests_properties(madmodem_ft_coherent_alignment PROPERTIES TIMEOUT 30)
    add_executable(madmodem_ft_slot_memory tests/FtSlotMemoryRegression.cpp)
    target_include_directories(madmodem_ft_slot_memory PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME madmodem_ft_slot_memory COMMAND madmodem_ft_slot_memory)
    set_tests_properties(madmodem_ft_slot_memory PROPERTIES TIMEOUT 10)
    add_executable(madmodem_ft_signal_envelope tests/FtSignalEnvelopeRegression.cpp)
    target_include_directories(madmodem_ft_signal_envelope PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME madmodem_ft_signal_envelope COMMAND madmodem_ft_signal_envelope)
    set_tests_properties(madmodem_ft_signal_envelope PROPERTIES TIMEOUT 30)
    add_executable(madmodem_session_diagnostics tests/SessionDiagnosticsRegression.cpp)
    target_link_libraries(madmodem_session_diagnostics PRIVATE madmodem_diagnostics)
    add_test(NAME madmodem_session_diagnostics COMMAND madmodem_session_diagnostics)
    set_tests_properties(madmodem_session_diagnostics PROPERTIES TIMEOUT 30)
    find_package(${QT} REQUIRED COMPONENTS Test)
    add_executable(madmodem_decode_clipboard tests/DecodeTableClipboardRegression.cpp)
    target_include_directories(madmodem_decode_clipboard PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(madmodem_decode_clipboard PRIVATE ${QT}::Widgets ${QT}::Test)
    add_test(NAME madmodem_decode_clipboard COMMAND madmodem_decode_clipboard)
    set_tests_properties(madmodem_decode_clipboard PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 10)
    add_executable(madmodem_rx_noise_blanker tests/RxNoiseBlankerRegression.cpp)
    target_include_directories(madmodem_rx_noise_blanker PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(madmodem_rx_noise_blanker PRIVATE madmodem_rx_noise)
    set_target_properties(madmodem_rx_noise_blanker PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME madmodem_rx_noise_blanker COMMAND madmodem_rx_noise_blanker)
    add_executable(madmodem_ft_cq_worklist tests/FtCqWorkListRegression.cpp)
    target_include_directories(madmodem_ft_cq_worklist PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(madmodem_ft_cq_worklist PRIVATE ${QT}::Core)
    set_target_properties(madmodem_ft_cq_worklist PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME madmodem_ft_cq_worklist COMMAND madmodem_ft_cq_worklist)
    add_executable(madmodem_ft_incremental_producer tests/FtIncrementalProducerRegression.cpp)
    target_include_directories(madmodem_ft_incremental_producer PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(madmodem_ft_incremental_producer PRIVATE ${QT}::Core Threads::Threads)
    add_test(NAME madmodem_ft_incremental_producer COMMAND madmodem_ft_incremental_producer)
    set_tests_properties(madmodem_ft_incremental_producer PROPERTIES TIMEOUT 10)
    add_executable(madmodem_update_regression tests/UpdateReleaseRegression.cpp
        updates/UpdateController.cpp utils/RuntimeI18n.cpp
        settings/AppSettings.cpp rotator/RotatorPeakSearch.cpp)
    target_include_directories(madmodem_update_regression PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/generated")
    target_link_libraries(madmodem_update_regression PRIVATE ${QT}::Core ${QT}::Gui ${QT}::Widgets ${QT}::Network)
    add_test(NAME madmodem_update_regression COMMAND madmodem_update_regression)
    set_tests_properties(madmodem_update_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 20)
    add_test(NAME madmodem_async_architecture_regression COMMAND MadModem --architecture-regression)
    set_tests_properties(madmodem_async_architecture_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
    add_test(NAME madmodem_window_rotator_regression COMMAND MadModem --window-rotator-regression)
    set_tests_properties(madmodem_window_rotator_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
    add_test(NAME madmodem_runtime_workers_regression COMMAND MadModem --runtime-regression)
    set_tests_properties(madmodem_runtime_workers_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
    add_test(NAME madmodem_settings_ui_regression COMMAND MadModem --ui-regression)
    set_tests_properties(madmodem_settings_ui_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
    add_executable(madmodem_tx_pull_regression tests/TxPullRegression.cpp audio/TxOutputDevice.h)
    target_include_directories(madmodem_tx_pull_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_tx_pull_regression PRIVATE ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_tx_pull_regression COMMAND madmodem_tx_pull_regression)
    add_executable(madmodem_i18n_regression tests/RuntimeI18nRegression.cpp utils/RuntimeI18n.cpp tests/i18n.qrc)
    target_include_directories(madmodem_i18n_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_i18n_regression PRIVATE ${QT}::Core)
    add_test(NAME madmodem_i18n_regression COMMAND madmodem_i18n_regression)
    add_executable(madmodem_rotator_coordinates tests/RotatorCoordinatesRegression.cpp)
    target_include_directories(madmodem_rotator_coordinates PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    set_target_properties(madmodem_rotator_coordinates PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME madmodem_rotator_coordinates COMMAND madmodem_rotator_coordinates)
    add_executable(madmodem_antialias_regression tests/AntiAliasRegression.cpp)
    target_include_directories(madmodem_antialias_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    set_target_properties(madmodem_antialias_regression PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME madmodem_antialias_regression COMMAND madmodem_antialias_regression)
    add_executable(madmodem_capture_clock tests/CaptureClockRegression.cpp)
    target_include_directories(madmodem_capture_clock PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_capture_clock PRIVATE ${QT}::Core)
    add_test(NAME madmodem_capture_clock COMMAND madmodem_capture_clock)

    add_executable(madmodem_resampler_streaming tests/ResamplerStreamingRegression.cpp dsp/text/LinearResampler.cpp)
    target_include_directories(madmodem_resampler_streaming PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_resampler_streaming PRIVATE ${QT}::Core)
    add_test(NAME madmodem_resampler_streaming COMMAND madmodem_resampler_streaming)
    add_executable(madmodem_logbook_regression tests/LogbookRegression.cpp logbook/AdifLogbook.cpp)
    target_include_directories(madmodem_logbook_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_logbook_regression PRIVATE ${QT}::Core)
    add_test(NAME madmodem_logbook_regression COMMAND madmodem_logbook_regression)
    add_executable(madmodem_wav_reader_test
        tests/WavFileReaderTest.cpp
        audio/WavFileReader.cpp
        audio/WavFileReader.h
    )
    target_include_directories(madmodem_wav_reader_test PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}"
    )
    target_link_libraries(madmodem_wav_reader_test PRIVATE ${QT}::Core)
    add_test(NAME madmodem_wav_reader_test COMMAND madmodem_wav_reader_test)

    add_executable(madmodem_audio_flow_accounting tests/AudioFlowAccountingRegression.cpp audio/BoundedAudioDispatcher.cpp audio/BoundedAudioDispatcher.h)
    target_include_directories(madmodem_audio_flow_accounting PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_audio_flow_accounting PRIVATE ${QT}::Core)
    add_test(NAME madmodem_audio_flow_accounting COMMAND madmodem_audio_flow_accounting)

    add_executable(madmodem_q65_native_regression
        tests/Q65NativeRegression.cpp
    )
    target_include_directories(madmodem_q65_native_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_q65_native_regression PRIVATE madmodem_q65 ${QT}::Core)
    add_test(NAME madmodem_q65_native_regression COMMAND madmodem_q65_native_regression)
    set_tests_properties(madmodem_q65_native_regression PROPERTIES TIMEOUT 240)

    add_executable(madmodem_msk144_native_regression
        tests/Msk144NativeRegression.cpp
    )
    target_include_directories(madmodem_msk144_native_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_msk144_native_regression PRIVATE madmodem_msk144 ${QT}::Core)
    add_test(NAME madmodem_msk144_native_regression COMMAND madmodem_msk144_native_regression)
    set_tests_properties(madmodem_msk144_native_regression PROPERTIES TIMEOUT 180)

    add_executable(madmodem_msk144_noise_blanker_regression
        tests/Msk144NoiseBlankerRegression.cpp
    )
    target_include_directories(madmodem_msk144_noise_blanker_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_msk144_noise_blanker_regression PRIVATE madmodem_msk144 madmodem_rx_noise ${QT}::Core)
    add_test(NAME madmodem_msk144_noise_blanker_regression COMMAND madmodem_msk144_noise_blanker_regression)
    set_tests_properties(madmodem_msk144_noise_blanker_regression PROPERTIES TIMEOUT 180)

    find_package(Python3 COMPONENTS Interpreter QUIET)
    if(Python3_Interpreter_FOUND AND UNIX AND CMAKE_GENERATOR STREQUAL "Unix Makefiles")
        add_test(NAME madmodem_ft_reference_native COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_ft_reference_regression.py" --build "${CMAKE_BINARY_DIR}")
        set_tests_properties(madmodem_ft_reference_native PROPERTIES TIMEOUT 180)
        add_test(NAME madmodem_ft_native_frontend COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_ft_coherent_regression.py" --build "${CMAKE_BINARY_DIR}" --probe FtNativeFrontendRegression.cpp)
        set_tests_properties(madmodem_ft_native_frontend PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
        add_test(NAME madmodem_ft_coherent_native COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tools/run_ft_coherent_regression.py" --build "${CMAKE_BINARY_DIR}")
        set_tests_properties(madmodem_ft_coherent_native PROPERTIES TIMEOUT 120 RUN_SERIAL TRUE)
    endif()

    if(Python3_Interpreter_FOUND)
        set(MADMODEM_GUARD_UNIX_ARGS)
        if(UNIX)
            set(MADMODEM_GUARD_UNIX_ARGS --with-unix-checks)
        endif()

        if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
            add_test(NAME madmodem_linux_update_helpers COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_update_helpers.py")
            add_test(NAME madmodem_linux_installer_preflight COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_linux_installer_preflight.py")
            add_test(NAME madmodem_update_publication COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_update_publication.py")
            set_tests_properties(madmodem_linux_update_helpers madmodem_linux_installer_preflight madmodem_update_publication PROPERTIES TIMEOUT 30)
        endif()

        add_test(NAME madmodem_architecture_guard
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_guard_suite.py"
                    architecture ${MADMODEM_GUARD_UNIX_ARGS})
        add_test(NAME madmodem_ui_contest_guard
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_guard_suite.py"
                    ui ${MADMODEM_GUARD_UNIX_ARGS})
        add_test(NAME madmodem_ft_runtime_guard
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_guard_suite.py"
                    ft ${MADMODEM_GUARD_UNIX_ARGS})
        add_test(NAME madmodem_release_audit
            COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_guard_suite.py"
                    release ${MADMODEM_GUARD_UNIX_ARGS})
    endif()

    add_executable(madmodem_receiver_filter_regression
        tests/ReceiverFilterRegression.cpp dsp/WaterfallLeveler.cpp dsp/DspEngine.cpp)
    target_include_directories(madmodem_receiver_filter_regression PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    target_link_libraries(madmodem_receiver_filter_regression PRIVATE Qt${QT_VERSION_MAJOR}::Core)
    add_test(NAME madmodem_receiver_filter_regression COMMAND madmodem_receiver_filter_regression)

    if(UNIX)
        add_test(NAME madmodem_cw_native_regression
            COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_cw_native_regression.sh"
                         "${CMAKE_CURRENT_BINARY_DIR}/tests-cw")
        add_test(NAME madmodem_waterfall_native_regression
            COMMAND bash "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_waterfall_leveler_regression.sh"
                         "${CMAKE_CURRENT_BINARY_DIR}/tests-waterfall")
        if(Python3_Interpreter_FOUND)
            add_test(NAME madmodem_waterfall_integrity_guard
                COMMAND "${Python3_EXECUTABLE}" "${CMAKE_CURRENT_SOURCE_DIR}/scripts/run_guard_suite.py"
                        waterfall --with-unix-checks)
        endif()
        set_tests_properties(madmodem_cw_native_regression
                             madmodem_waterfall_native_regression
                             PROPERTIES TIMEOUT 180)
    endif()

endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules")
    if(APPLE)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules" DESTINATION "MadModem.app/Contents/MacOS")
    else()
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules" DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif()
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cw_rules")
    if(APPLE)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cw_rules" DESTINATION "MadModem.app/Contents/MacOS")
    else()
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cw_rules" DESTINATION "${CMAKE_INSTALL_BINDIR}")
    endif()
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/cty.csv")
    if(APPLE AND MADMODEM_MACOS_BUNDLE)
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cty.csv"
            DESTINATION MadModem.app/Contents/MacOS
        )
    else()
        install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/cty.csv"
            DESTINATION ${CMAKE_INSTALL_BINDIR}
        )
    endif()
endif()

if(UNIX AND NOT APPLE)
    foreach(ICON_SIZE 16 24 32 48 64 128 256 512 1024)
        install(FILES icons/madmodem_${ICON_SIZE}.png
            DESTINATION share/icons/hicolor/${ICON_SIZE}x${ICON_SIZE}/apps
            RENAME madmodem.png
        )
    endforeach()
    install(FILES icons/madmodem_256.png
        DESTINATION share/icons/hicolor/256x256/apps
        RENAME MadModem.png
    )
    install(FILES MadModem.desktop
        DESTINATION share/applications
    )
endif()

# -------------------------------------------------------------------------
# Optional FT parser/sequencer regression test harness
# -------------------------------------------------------------------------
option(MADMODEM_BUILD_FT_TESTS
    "Build a small QtCore-only FT parser/sequencer regression test executable."
    ${BUILD_TESTING})

if(MADMODEM_BUILD_FT_TESTS)
    add_executable(MadModemFtSequencerSelfTest
        tests/FtSequencerSelfTest.cpp
        modems/ft8/FtDecodedText.h
        modems/ft8/FtDecodedText.cpp
        modems/ft8/FtQsoSequencer.h
        modems/ft8/FtQsoSequencer.cpp
        modems/ft8/FtQsoSession.h
        modems/ft8/FtQsoSession.cpp
        modems/ft8/FtTxPlan.h
    )
    target_include_directories(MadModemFtSequencerSelfTest PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(MadModemFtSequencerSelfTest PRIVATE ${QT}::Core)
    if(BUILD_TESTING)
        add_test(NAME madmodem_ft_sequencer COMMAND MadModemFtSequencerSelfTest)
    endif()
endif()

# -------------------------------------------------------------------------
# Optional selected-tone CW acquisition/speed regression test
# -------------------------------------------------------------------------
option(MADMODEM_BUILD_CW_TESTS
    "Build the pure-C++ selected-tone CW regression test executable."
    OFF)

if(MADMODEM_BUILD_CW_TESTS)
    add_executable(MadModemCwNativeRegression
        tests/CwNativeRegression.cpp
    )
    target_include_directories(MadModemCwNativeRegression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(MadModemCwNativeRegression PRIVATE madmodem_cwskimmer)
endif()

if(BUILD_TESTING)
    add_executable(madmodem_all_contest_exports_regression
        tests/AllContestExportsRegression.cpp logbook/ContestExchange.cpp dxcc/CtyCountryFile.cpp)
    target_include_directories(madmodem_all_contest_exports_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_all_contest_exports_regression PRIVATE ${QT}::Core ${QT}::Gui)
    add_custom_command(TARGET madmodem_all_contest_exports_regression POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/cty.csv $<TARGET_FILE_DIR:madmodem_all_contest_exports_regression>/cty.csv
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules $<TARGET_FILE_DIR:madmodem_all_contest_exports_regression>/rtty_rules
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/cw_rules $<TARGET_FILE_DIR:madmodem_all_contest_exports_regression>/cw_rules)
    add_test(NAME madmodem_all_contest_exports_regression COMMAND madmodem_all_contest_exports_regression)

    add_executable(madmodem_logbook_workflow_regression
        tests/LogbookWorkflowRegression.cpp tests/i18n.qrc
        dialogs/LogbookDialog.cpp dialogs/LogbookDialog.h
        third_party/qlog_gpl/QLogSmartSearchBox.cpp third_party/qlog_gpl/QLogSmartSearchBox.h
        third_party/qlog_gpl/QSOFilterDateRange.cpp third_party/qlog_gpl/QSOFilterDateRange.h
        dialogs/ContestExportWizard.cpp dialogs/ContestExportWizard.h
        logbook/ContestExchange.cpp logbook/AdifLogbook.cpp logbook/QLogBackend.cpp
        widgets/QsoMapWidget.cpp widgets/QsoMapWidget.h
        settings/AppSettings.cpp rotator/RotatorPeakSearch.cpp
        dxcc/CtyCountryFile.cpp utils/RuntimeI18n.cpp utils/CockpitTheme.cpp utils/WindowResize.cpp)
    target_include_directories(madmodem_logbook_workflow_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_logbook_workflow_regression PRIVATE ${QT}::Core ${QT}::Gui ${QT}::Widgets ${QT}::Network ${QT}::PrintSupport)
    add_test(NAME madmodem_logbook_workflow_regression COMMAND madmodem_logbook_workflow_regression)
    set_tests_properties(madmodem_logbook_workflow_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)

    add_executable(madmodem_contest_export_regression
        tests/ContestExportRegression.cpp tests/i18n.qrc
        dialogs/ContestExportWizard.cpp dialogs/ContestExportWizard.h
        logbook/ContestExchange.cpp logbook/ContestExchange.h
        dxcc/CtyCountryFile.cpp utils/RuntimeI18n.cpp utils/CockpitTheme.cpp utils/WindowResize.cpp)
    target_include_directories(madmodem_contest_export_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_contest_export_regression PRIVATE ${QT}::Core ${QT}::Gui ${QT}::Widgets)
    add_custom_command(TARGET madmodem_contest_export_regression POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/cty.csv $<TARGET_FILE_DIR:madmodem_contest_export_regression>/cty.csv)
    add_custom_command(TARGET madmodem_contest_export_regression POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/rtty_rules $<TARGET_FILE_DIR:madmodem_contest_export_regression>/rtty_rules
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/cw_rules $<TARGET_FILE_DIR:madmodem_contest_export_regression>/cw_rules)
    add_test(NAME madmodem_contest_export_regression COMMAND madmodem_contest_export_regression)
    set_tests_properties(madmodem_contest_export_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)

    add_executable(madmodem_cw_integration_regression
        tests/CwIntegrationRegression.cpp tests/CwTestSignal.h
        modems/cw/CwDecoder.cpp modems/cw/CwDecoder.h
        modems/cw/neural/CwNeuralDecoder.cpp modems/cw/neural/CwNeuralDecoder.h
        modems/cw/CwBandSkimmer.cpp modems/cw/CwBandSkimmer.h modems/cw/CwBandSkimmerWorker.h
        dsp/text/LinearResampler.cpp)
    target_include_directories(madmodem_cw_integration_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_cw_integration_regression PRIVATE
        madmodem_cwskimmer ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_cw_integration_regression COMMAND madmodem_cw_integration_regression)

    add_executable(madmodem_cw_ctc_prefix_regression tests/CwCtcPrefixRegression.cpp)
    target_include_directories(madmodem_cw_ctc_prefix_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    add_test(NAME madmodem_cw_ctc_prefix_regression COMMAND madmodem_cw_ctc_prefix_regression)

    add_executable(madmodem_cw_route_probe
        tests/CwRouteProbe.cpp
        modems/cw/CwDecoder.cpp modems/cw/CwDecoder.h
        modems/cw/neural/CwNeuralDecoder.cpp modems/cw/neural/CwNeuralDecoder.h
        modems/cw/CwBandSkimmer.cpp modems/cw/CwBandSkimmer.h
        dsp/text/LinearResampler.cpp)
    target_include_directories(madmodem_cw_route_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_cw_route_probe PRIVATE madmodem_cwskimmer ${QT}::Core ${QT}::Gui)

    add_executable(madmodem_cw_engine_regression
        tests/CwEngineIntegrationRegression.cpp
        modems/cw/CwDecoder.cpp modems/cw/CwDecoder.h
        modems/cw/neural/CwNeuralDecoder.cpp modems/cw/neural/CwNeuralDecoder.h
        modems/cw/CwBandSkimmer.cpp modems/cw/CwBandSkimmer.h
        dsp/text/LinearResampler.cpp)
    target_include_directories(madmodem_cw_engine_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_cw_engine_regression PRIVATE
        madmodem_cwskimmer ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_cw_engine_regression COMMAND madmodem_cw_engine_regression)

    add_executable(madmodem_cw_native_probe
        tests/CwNativeProbe.cpp
        modems/cw/CwDecoder.cpp modems/cw/CwDecoder.h
        modems/cw/neural/CwNeuralDecoder.cpp modems/cw/neural/CwNeuralDecoder.h
        modems/cw/CwBandSkimmer.cpp modems/cw/CwBandSkimmer.h
        dsp/text/LinearResampler.cpp)
    target_include_directories(madmodem_cw_native_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_cw_native_probe PRIVATE
        madmodem_cwskimmer ${QT}::Core ${QT}::Gui)

    add_executable(madmodem_cw_neural_probe
        tests/CwNeuralProbe.cpp modems/cw/neural/CwNeuralDecoder.cpp)
    target_include_directories(madmodem_cw_neural_probe PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    set_target_properties(madmodem_cw_neural_probe PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)

    add_executable(madmodem_rtty_contest_regression tests/RttyContestRegression.cpp
        modems/rtty/RttyDecoder.cpp modems/rtty/RttyMultiDecoder.cpp
        modems/rtty/tx/RttyTransmitter.cpp dsp/common/DspConditioner.cpp
        logbook/AdifLogbook.cpp dxcc/CtyCountryFile.cpp network/QsoUdpBroadcaster.cpp)
    target_include_directories(madmodem_rtty_contest_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_rtty_contest_regression PRIVATE madmodem_linear_resampler ${QT}::Core ${QT}::Gui ${QT}::Network)
    add_custom_command(TARGET madmodem_rtty_contest_regression POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/cty.csv $<TARGET_FILE_DIR:madmodem_rtty_contest_regression>/cty.csv)
    add_test(NAME madmodem_rtty_contest_regression COMMAND madmodem_rtty_contest_regression)

    add_executable(madmodem_rtty_synthetic_bench
        tests/RttySyntheticBench.cpp
        modems/rtty/RttyDecoder.cpp)
    target_include_directories(madmodem_rtty_synthetic_bench PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_rtty_synthetic_bench PRIVATE ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_rtty_synthetic_bench COMMAND madmodem_rtty_synthetic_bench)

    add_executable(madmodem_text_assist_workers_regression
        tests/TextAssistWorkersRegression.cpp
        runtime/LogbookIndexWorker.h
        runtime/LogbookIndexWorker.cpp
        runtime/TextAssistWorker.h
        runtime/TextAssistWorker.cpp
        logbook/AdifLogbook.cpp
        dxcc/CtyCountryFile.cpp)
    target_include_directories(madmodem_text_assist_workers_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_text_assist_workers_regression PRIVATE ${QT}::Core)
    add_custom_command(TARGET madmodem_text_assist_workers_regression POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different ${CMAKE_CURRENT_SOURCE_DIR}/cty.csv $<TARGET_FILE_DIR:madmodem_text_assist_workers_regression>/cty.csv)
    add_test(NAME madmodem_text_assist_workers_regression COMMAND madmodem_text_assist_workers_regression)

    add_executable(madmodem_installation_paths_regression tests/InstallationPathsRegression.cpp)
    target_link_libraries(madmodem_installation_paths_regression PRIVATE ${QT}::Core)
    add_test(NAME madmodem_installation_paths_regression COMMAND madmodem_installation_paths_regression)
    add_executable(madmodem_installer_cpu_regression tests/InstallerCpuRegression.cpp)
    set_target_properties(madmodem_installer_cpu_regression PROPERTIES AUTOMOC OFF AUTOUIC OFF AUTORCC OFF)
    add_test(NAME madmodem_installer_cpu_regression COMMAND madmodem_installer_cpu_regression)
endif()

if(BUILD_TESTING)
    add_executable(madmodem_gpu_sync_regression tests/FtGpuSyncRegression.cpp dsp/gpu/FtSyncCompute.cpp)
    target_include_directories(madmodem_gpu_sync_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_CURRENT_SOURCE_DIR}/third_party/opencl_headers)
    target_link_libraries(madmodem_gpu_sync_regression PRIVATE ${QT}::Core)
    add_test(NAME madmodem_gpu_sync_fallback COMMAND madmodem_gpu_sync_regression)
    set_tests_properties(madmodem_gpu_sync_fallback PROPERTIES TIMEOUT 30)

    add_executable(madmodem_hell_image_regression
        tests/HellschreiberImageRegression.cpp
        modems/hell/HellschreiberDecoder.cpp)
    target_include_directories(madmodem_hell_image_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_hell_image_regression PRIVATE ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_hell_image_regression COMMAND madmodem_hell_image_regression)
    add_test(NAME madmodem_hell_image_extended COMMAND madmodem_hell_image_regression --extended)
    set_tests_properties(madmodem_hell_image_regression madmodem_hell_image_extended PROPERTIES TIMEOUT 90)

    add_executable(madmodem_weatherfax_image_regression
        tests/WeatherFaxImageRegression.cpp
        modems/weatherfax/WeatherFaxDecoder.cpp modems/weatherfax/WeatherFaxDecoder.h
        modems/weatherfax/WeatherFaxIqFilter.h dsp/FrequencyTracker.cpp)
    target_include_directories(madmodem_weatherfax_image_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_weatherfax_image_regression PRIVATE ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_weatherfax_image_regression COMMAND madmodem_weatherfax_image_regression)
    add_test(NAME madmodem_weatherfax_image_extended COMMAND madmodem_weatherfax_image_regression --extended)
    set_tests_properties(madmodem_weatherfax_image_regression madmodem_weatherfax_image_extended PROPERTIES TIMEOUT 30)
endif()

if(BUILD_TESTING)
    add_executable(madmodem_sstv_vis_regression tests/SstvVisRegression.cpp
        modems/sstv/SstvDecoder.cpp modems/sstv/tx/SstvTransmitter.cpp
        third_party/mmsstv_lgpl/MmsstvRxCore.cpp)
    target_include_directories(madmodem_sstv_vis_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_sstv_vis_regression PRIVATE ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_sstv_vis_regression COMMAND madmodem_sstv_vis_regression)
    set_tests_properties(madmodem_sstv_vis_regression PROPERTIES TIMEOUT 60)
endif()

if(BUILD_TESTING)
    add_executable(madmodem_sstv_editor_regression tests/SstvEditorRegression.cpp
        dialogs/SstvImageEditorDialog.cpp utils/RuntimeI18n.cpp modems/sstv/tx/SstvTransmitter.cpp)
    target_include_directories(madmodem_sstv_editor_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_sstv_editor_regression PRIVATE ${QT}::Core ${QT}::Gui ${QT}::Widgets)
    add_test(NAME madmodem_sstv_editor_regression COMMAND madmodem_sstv_editor_regression)
    set_tests_properties(madmodem_sstv_editor_regression PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 30)
endif()

if(BUILD_TESTING)
    add_executable(madmodem_sstv_image_adjustment_regression
        tests/SstvImageAdjustmentRegression.cpp modems/sstv/SstvDecoder.cpp
        modems/sstv/tx/SstvTransmitter.cpp third_party/mmsstv_lgpl/MmsstvRxCore.cpp)
    target_include_directories(madmodem_sstv_image_adjustment_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_sstv_image_adjustment_regression PRIVATE ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_sstv_image_adjustment_regression COMMAND madmodem_sstv_image_adjustment_regression)
    set_tests_properties(madmodem_sstv_image_adjustment_regression PROPERTIES TIMEOUT 90)
endif()

if(BUILD_TESTING)
    add_executable(madmodem_sstv_archive_regression tests/SstvArchiveRegression.cpp runtime/SstvImageArchive.cpp)
    target_include_directories(madmodem_sstv_archive_regression PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(madmodem_sstv_archive_regression PRIVATE ${QT}::Core ${QT}::Gui)
    add_test(NAME madmodem_sstv_archive_regression COMMAND madmodem_sstv_archive_regression)
    set_tests_properties(madmodem_sstv_archive_regression PROPERTIES TIMEOUT 30)
endif()

if(TARGET madmodem_audio_flow_accounting)
    target_link_libraries(madmodem_audio_flow_accounting PRIVATE madmodem_diagnostics)
endif()
