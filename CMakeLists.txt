cmake_minimum_required(VERSION 3.24)

cmake_policy(SET CMP0091 NEW)
project(QtLiveKitMeet VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

option(MEET_WITH_LIVEKIT "Link the LiveKit SDK (room integration is not implemented yet)" OFF)
option(MEET_BUILD_UI "Build the Qt Quick application" ON)
set(MEET_LIVEKIT_SOURCE_DIR "" CACHE PATH "Optional livekit-client-cpp source directory")

find_package(Qt6 6.8 REQUIRED COMPONENTS Core)
qt_standard_project_setup(REQUIRES 6.8)

add_library(meet_core STATIC
  src/meeting/LiveKitSession.cpp
  src/meeting/LiveKitSession.h
  src/meeting/MeetingController.cpp
  src/meeting/MeetingController.h
  src/models/ParticipantModel.cpp
  src/models/ParticipantModel.h
)
target_include_directories(meet_core PUBLIC src)
target_link_libraries(meet_core PUBLIC Qt6::Core)

if(MEET_WITH_LIVEKIT)
  if(MEET_LIVEKIT_SOURCE_DIR)
    foreach(flag BUILD_EXAMPLES BUILD_TEST BUILD_FUNCTIONAL_TESTS BUILD_INTEGRATION_TESTS)
      set(${flag} OFF CACHE BOOL "" FORCE)
    endforeach()
    add_subdirectory("${MEET_LIVEKIT_SOURCE_DIR}" livekit-client-cpp EXCLUDE_FROM_ALL)
    target_link_libraries(meet_core PRIVATE livekitclient)
  else()
    find_package(LiveKitClient CONFIG REQUIRED)
    target_link_libraries(meet_core PRIVATE LiveKitClient::livekitclient)
  endif()
  target_compile_definitions(meet_core PRIVATE MEET_WITH_LIVEKIT=1)
endif()

if(MEET_BUILD_UI)
  find_package(Qt6 6.8 REQUIRED COMPONENTS Quick QuickControls2)
  qt_add_executable(qt_livekit_meet src/main.cpp)
  target_link_libraries(qt_livekit_meet PRIVATE meet_core Qt6::Quick Qt6::QuickControls2)
  qt_add_qml_module(qt_livekit_meet
    URI QtLiveKitMeet
    VERSION 1.0
    QML_FILES
      qml/Main.qml
      qml/pages/JoinPage.qml
      qml/pages/MeetingPage.qml
      qml/components/ParticipantTile.qml
  )
  set_target_properties(qt_livekit_meet PROPERTIES WIN32_EXECUTABLE TRUE)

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
  install(SCRIPT ${deploy_script})
endif()

include(CTest)
if(BUILD_TESTING)
  qt_add_executable(meet_core_tests tests/MeetingControllerTest.cpp)
  target_link_libraries(meet_core_tests PRIVATE meet_core)
  add_test(NAME meet_core_tests COMMAND meet_core_tests)
  if(MEET_BUILD_UI)
    add_test(NAME meet_ui_smoke COMMAND qt_livekit_meet --smoke-test)
    set_tests_properties(meet_ui_smoke PROPERTIES
      ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_QUICK_BACKEND=software"
      TIMEOUT 20)
  endif()
  if(WIN32)
    get_target_property(qt_core_dll Qt6::Core IMPORTED_LOCATION_RELEASE)
    get_filename_component(qt_bin_dir "${qt_core_dll}" DIRECTORY)
    set_tests_properties(meet_core_tests PROPERTIES
      ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${qt_bin_dir}")
    if(MEET_BUILD_UI)
      set_tests_properties(meet_ui_smoke PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:${qt_bin_dir}")
    endif()
  endif()
endif()
