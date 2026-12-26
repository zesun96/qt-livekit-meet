cmake_minimum_required(VERSION 3.24)

cmake_policy(SET CMP0091 NEW)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.txt" meet_version)
string(STRIP "${meet_version}" meet_version)
if(NOT meet_version MATCHES "^[0-9]+[.][0-9]+[.][0-9]+$")
  message(FATAL_ERROR "VERSION.txt must contain MAJOR.MINOR.PATCH")
endif()
project(QtLiveKitMeet VERSION ${meet_version} LANGUAGES CXX)
if(APPLE)
  enable_language(C OBJC OBJCXX)
endif()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION.txt")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

option(MEET_WITH_LIVEKIT "Enable LiveKit room connections" OFF)
option(MEET_BUILD_INTEGRATION_TESTS "Build opt-in local-server room lifecycle tests" OFF)
option(MEET_BUILD_UI "Build the Qt Quick application" ON)
set(MEET_LIVEKIT_SOURCE_DIR "" CACHE PATH "Optional livekit-client-cpp source directory")
set(MEET_MEDIA_CAPTURE_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../media-capture" CACHE PATH
  "media-capture source used for a shared camera publication/preview pipeline")

find_package(Qt6 6.8 REQUIRED COMPONENTS Core)
qt_standard_project_setup(REQUIRES 6.8)

add_library(meet_core STATIC
  src/app/ApplicationInfo.cpp
  src/app/ApplicationInfo.h
  src/media/ScreenPreviews.cpp
  src/media/ScreenPreviews.h
  src/media/VideoFrames.cpp
  src/media/VideoFrames.h
  src/meeting/LiveKitSession.cpp
  src/meeting/LiveKitSession.h
  src/meeting/MeetingController.cpp
  src/meeting/MeetingController.h
  src/meeting/RtcStatistics.cpp
  src/meeting/RtcStatistics.h
  src/models/ParticipantModel.cpp
  src/models/ParticipantModel.h
  src/models/ChatModel.cpp
  src/models/ChatModel.h
)
target_include_directories(meet_core PUBLIC src)
target_include_directories(meet_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/generated")
target_link_libraries(meet_core PUBLIC Qt6::Core)

if(MEET_WITH_LIVEKIT)
  if(MEET_LIVEKIT_SOURCE_DIR)
    foreach(flag BUILD_EXAMPLES BUILD_TEST BUILD_FUNCTIONAL_TESTS BUILD_INTEGRATION_TESTS)
      set(${flag} OFF CACHE BOOL "" FORCE)
    endforeach()
    function(meet_add_source_sdk)
      set(CMAKE_AUTOMOC OFF)
      set(CMAKE_AUTOUIC OFF)
      add_subdirectory("${MEET_LIVEKIT_SOURCE_DIR}" livekit-client-cpp EXCLUDE_FROM_ALL)
    endfunction()
    meet_add_source_sdk()
    target_link_libraries(meet_core PRIVATE livekitclient)
    set(meet_sdk_target livekitclient)
  else()
    find_package(LiveKitClient 0.7 CONFIG REQUIRED)
    target_link_libraries(meet_core PRIVATE LiveKitClient::livekitclient)
    set(meet_sdk_target LiveKitClient::livekitclient)
    get_target_property(meet_sdk_configs ${meet_sdk_target} IMPORTED_CONFIGURATIONS)
    foreach(sdk_config IN LISTS meet_sdk_configs)
      get_target_property(meet_sdk_location ${meet_sdk_target} IMPORTED_LOCATION_${sdk_config})
      if(meet_sdk_location)
        get_filename_component(meet_sdk_bin "${meet_sdk_location}" DIRECTORY)
        file(GLOB sdk_dlls "${meet_sdk_bin}/*.dll")
        set(sdk_consumer_configs ${sdk_config})
        if(sdk_config STREQUAL "RELEASE")
          set(sdk_consumer_configs "Release,RelWithDebInfo,MinSizeRel")
        endif()
        foreach(sdk_dll IN LISTS sdk_dlls)
          list(APPEND meet_sdk_runtime_dlls "$<$<CONFIG:${sdk_consumer_configs}>:${sdk_dll}>")
        endforeach()
      endif()
    endforeach()
  endif()
  if(ANDROID OR IOS)
    # Mobile SDK packages include platform media adapters in livekitclient.
    # Linking a second copy would split the screen-source registry.
    if(ANDROID AND NOT MEET_LIVEKIT_SOURCE_DIR AND LiveKitClient_VERSION VERSION_LESS 0.8.1)
      message(FATAL_ERROR "Android requires the Android build of LiveKit Client C++ 0.8.1 or later")
    endif()
    if(IOS AND MEET_LIVEKIT_SOURCE_DIR)
      target_link_libraries(meet_core PRIVATE media_capture::camera media_capture::screen)
    endif()
  elseif(NOT TARGET media_capture::camera OR NOT TARGET media_capture::screen)
    if(TARGET media_capture::camera)
      message(FATAL_ERROR "Enable MEDIA_CAPTURE_BUILD_SCREEN in the source SDK configuration")
    endif()
    if(MEET_MEDIA_CAPTURE_SOURCE_DIR)
      set(MEDIA_CAPTURE_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
      set(MEDIA_CAPTURE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
      set(MEDIA_CAPTURE_BUILD_CAMERA ON CACHE BOOL "" FORCE)
      set(MEDIA_CAPTURE_BUILD_SCREEN ON CACHE BOOL "" FORCE)
      if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../others/miniaudio/miniaudio.h")
        set(MEDIA_CAPTURE_MINIAUDIO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../others/miniaudio" CACHE PATH "")
      endif()
      if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../others/CameraCapture/CMakeLists.txt")
        set(MEDIA_CAPTURE_CAMERA_CAPTURE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../others/CameraCapture" CACHE PATH "")
      endif()
      if(NOT MEDIA_CAPTURE_SCREEN_CAPTURE_LITE_ROOT AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../others/screen_capture_lite/CMakeLists.txt")
        set(MEDIA_CAPTURE_SCREEN_CAPTURE_LITE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../others/screen_capture_lite" CACHE PATH "" FORCE)
      endif()
      add_subdirectory("${MEET_MEDIA_CAPTURE_SOURCE_DIR}" media-capture EXCLUDE_FROM_ALL)
    else()
      find_package(media-capture CONFIG REQUIRED)
    endif()
  endif()
  if(NOT ANDROID AND NOT IOS)
    target_link_libraries(meet_core PRIVATE media_capture::camera media_capture::screen)
    include(cmake/ScreenCaptureDesktopSettings.cmake)
    meet_preserve_desktop_settings()
  endif()
  target_compile_definitions(meet_core PRIVATE MEET_WITH_LIVEKIT=1)
  if(WIN32)
    get_target_property(meet_sdk_type ${meet_sdk_target} TYPE)
    if(meet_sdk_type STREQUAL "SHARED_LIBRARY")
      list(APPEND meet_sdk_runtime_dlls $<TARGET_FILE:${meet_sdk_target}>)
      if(MEET_LIVEKIT_SOURCE_DIR)
        list(APPEND meet_sdk_runtime_dlls $<TARGET_RUNTIME_DLLS:${meet_sdk_target}>)
      endif()
    endif()
  endif()
endif()

include(cmake/DependencyVersions.cmake)

if(MEET_BUILD_UI)
  find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2)
  qt_add_executable(qt_livekit_meet src/main.cpp src/media/VideoView.cpp src/media/VideoView.h
    src/platform/MobileActions.cpp src/platform/MobileActions.h)
  if(ANDROID OR IOS)
    include(cmake/Mobile.cmake)
    if(MEET_WITH_LIVEKIT)
      target_link_libraries(qt_livekit_meet PRIVATE ${meet_sdk_target})
      if(IOS AND MEET_LIVEKIT_SOURCE_DIR)
        target_link_libraries(qt_livekit_meet PRIVATE media_capture::camera)
      endif()
      if(IOS AND MEET_BUILD_INTEGRATION_TESTS)
        target_compile_definitions(qt_livekit_meet PRIVATE MEET_IOS_OBSERVER_TEST)
        target_sources(qt_livekit_meet PRIVATE tests/apple/DeviceRoom.cpp)
      endif()
      target_compile_definitions(qt_livekit_meet PRIVATE MEET_MOBILE_MEDIA)
    endif()
  endif()
  target_link_libraries(qt_livekit_meet PRIVATE meet_core Qt6::Quick Qt6::QuickControls2)
  qt_add_resources(qt_livekit_meet branding
    PREFIX "/branding"
    BASE resources
    FILES resources/app-icon.png
  )
  if(WIN32)
    enable_language(RC)
    configure_file(resources/app.rc.in "${CMAKE_CURRENT_BINARY_DIR}/app.rc" @ONLY)
    target_sources(qt_livekit_meet PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/app.rc")
    set_property(SOURCE "${CMAKE_CURRENT_BINARY_DIR}/app.rc" APPEND PROPERTY
      OBJECT_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/app-icon.ico")
  endif()
  qt_add_qml_module(qt_livekit_meet
    URI QtLiveKitMeet
    VERSION 1.0
    QML_FILES
      qml/Main.qml
      qml/mobile/MobileMain.qml
      qml/mobile/MobileJoin.qml
      qml/mobile/MobileMeeting.qml
      qml/mobile/CallControl.qml
      qml/mobile/PersonTile.qml
      qml/pages/JoinPage.qml
      qml/pages/MeetingPage.qml
      qml/components/ParticipantTile.qml
      qml/components/ConnectionQuality.qml
      qml/components/RoomStatistics.qml
      qml/components/ParticipantStatisticsDialog.qml
      qml/components/StatisticsRow.qml
      qml/components/StatisticsFormat.js
      qml/components/ChatPanel.qml
      qml/components/ScreenSourceDialog.qml
      qml/components/MeetingIcon.qml
      qml/components/MeetingButton.qml
      qml/components/DeviceSelector.qml
      qml/components/MeetingToolbar.qml
      qml/components/AboutDialog.qml
  )
  set_target_properties(qt_livekit_meet PROPERTIES WIN32_EXECUTABLE TRUE)
  if(APPLE AND NOT IOS)
    set_target_properties(qt_livekit_meet PROPERTIES
      MACOSX_BUNDLE TRUE
      MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/cmake/macOS.plist.in"
      MACOSX_BUNDLE_GUI_IDENTIFIER "io.livekitcpp.meet.dev"
      MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
  endif()
  if(WIN32 AND meet_sdk_runtime_dlls)
    add_custom_command(TARGET qt_livekit_meet POST_BUILD
      COMMAND ${CMAKE_COMMAND} -E copy_if_different
        ${meet_sdk_runtime_dlls}
        $<TARGET_FILE_DIR:qt_livekit_meet>
      COMMAND_EXPAND_LISTS)
  endif()

  if(NOT ANDROID AND NOT IOS)
    include(GNUInstallDirs)
    install(TARGETS qt_livekit_meet
      BUNDLE DESTINATION .
      RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
    )
    qt_generate_deploy_qml_app_script(
      TARGET qt_livekit_meet
      OUTPUT_SCRIPT deploy_script
      NO_UNSUPPORTED_PLATFORM_ERROR
    )
    if(WIN32 AND meet_sdk_runtime_dlls)
      install(FILES ${meet_sdk_runtime_dlls}
        DESTINATION ${CMAKE_INSTALL_BINDIR})
    endif()
    install(SCRIPT ${deploy_script})
    # The deployment tool selects only qwindows. Keep the installed smoke tests usable
    # with the same offscreen platform configured for CTest.
    if(WIN32 AND TARGET Qt6::QOffscreenIntegrationPlugin)
      install(FILES "$<TARGET_FILE:Qt6::QOffscreenIntegrationPlugin>" DESTINATION plugins/platforms)
    endif()
  endif()
endif()

include(CTest)
if(BUILD_TESTING AND NOT ANDROID AND NOT IOS)
  qt_add_executable(meet_core_tests tests/MeetingControllerTest.cpp)
  target_link_libraries(meet_core_tests PRIVATE meet_core)
  add_test(NAME meet_core_tests COMMAND meet_core_tests)
  if(MEET_BUILD_INTEGRATION_TESTS)
    if(NOT MEET_WITH_LIVEKIT)
      message(FATAL_ERROR "MEET_BUILD_INTEGRATION_TESTS requires MEET_WITH_LIVEKIT=ON")
    endif()
    qt_add_executable(meet_room_integration tests/RoomIntegrationTest.cpp)
    target_link_libraries(meet_room_integration PRIVATE meet_core)
    add_test(NAME meet_room_integration COMMAND meet_room_integration)
    qt_add_executable(meet_media_integration tests/MediaIntegrationTest.cpp)
    target_link_libraries(meet_media_integration PRIVATE meet_core ${meet_sdk_target})
    add_test(NAME meet_media_integration COMMAND meet_media_integration)
    qt_add_executable(meet_chat_integration tests/ChatIntegrationTest.cpp)
    target_link_libraries(meet_chat_integration PRIVATE meet_core ${meet_sdk_target})
    add_test(NAME meet_chat_integration COMMAND meet_chat_integration)
    qt_add_executable(meet_hardware_integration tests/HardwareMediaTest.cpp)
    target_link_libraries(meet_hardware_integration PRIVATE meet_core ${meet_sdk_target})
    add_test(NAME meet_hardware_integration COMMAND meet_hardware_integration)
    if(MEET_BUILD_UI)
      qt_add_executable(meet_screen_integration tests/ScreenIntegrationTest.cpp)
      target_link_libraries(meet_screen_integration PRIVATE meet_core Qt6::Quick)
      add_test(NAME meet_screen_integration COMMAND meet_screen_integration)
      set_tests_properties(meet_screen_integration PROPERTIES
        LABELS "integration;screen" SKIP_RETURN_CODE 77 TIMEOUT 90)
    endif()
    set_tests_properties(meet_room_integration meet_media_integration meet_chat_integration PROPERTIES
      LABELS integration SKIP_RETURN_CODE 77 TIMEOUT 120)
    set_tests_properties(meet_hardware_integration PROPERTIES
      LABELS "integration;hardware" SKIP_RETURN_CODE 77 TIMEOUT 120)
  endif()
  if(MEET_BUILD_UI)
    add_test(NAME meet_ui_smoke COMMAND qt_livekit_meet --smoke-test)
    add_test(NAME meet_preview_smoke COMMAND qt_livekit_meet --preview --smoke-test)
    add_test(NAME meet_mobile_join COMMAND qt_livekit_meet --mobile --smoke-test)
    add_test(NAME meet_mobile_preview COMMAND qt_livekit_meet --mobile --preview --smoke-test)
    add_test(NAME meet_version_cli COMMAND qt_livekit_meet --version)
    add_test(NAME meet_help_cli COMMAND qt_livekit_meet --help)
    add_test(NAME meet_dependency_versions_cli COMMAND qt_livekit_meet --dependency-versions)
    set_tests_properties(meet_version_cli PROPERTIES PASS_REGULAR_EXPRESSION "Qt LiveKit Meet ${PROJECT_VERSION}")
    set_tests_properties(meet_help_cli PROPERTIES PASS_REGULAR_EXPRESSION "dependency-versions")
    set_tests_properties(meet_dependency_versions_cli PROPERTIES PASS_REGULAR_EXPRESSION "Qt: [0-9]+[.][0-9]+[.][0-9]+")
    set(meet_ui_tests meet_ui_smoke meet_preview_smoke meet_mobile_join meet_mobile_preview
      meet_version_cli meet_help_cli meet_dependency_versions_cli)
    set_tests_properties(${meet_ui_tests} PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
      TIMEOUT 20)
  endif()
  if(WIN32)
    get_target_property(qt_core_dll Qt6::Core IMPORTED_LOCATION_RELEASE)
    get_filename_component(qt_bin_dir "${qt_core_dll}" DIRECTORY)
    set(meet_test_environment "PATH=path_list_prepend:${qt_bin_dir}")
    if(MEET_WITH_LIVEKIT)
      list(APPEND meet_test_environment "PATH=path_list_prepend:$<TARGET_FILE_DIR:${meet_sdk_target}>")
    endif()
    set_tests_properties(meet_core_tests PROPERTIES ENVIRONMENT_MODIFICATION "${meet_test_environment}")
    if(MEET_BUILD_INTEGRATION_TESTS)
      set_tests_properties(meet_room_integration meet_media_integration meet_chat_integration meet_hardware_integration PROPERTIES
        ENVIRONMENT_MODIFICATION "${meet_test_environment}")
      if(MEET_BUILD_UI)
        set_tests_properties(meet_screen_integration PROPERTIES
          ENVIRONMENT_MODIFICATION "${meet_test_environment}")
      endif()
    endif()
    if(MEET_BUILD_UI)
      set_tests_properties(${meet_ui_tests} PROPERTIES
        ENVIRONMENT_MODIFICATION "${meet_test_environment}")
    endif()
  endif()
endif()
