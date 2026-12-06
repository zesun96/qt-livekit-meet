# Read versions from the dependencies selected by this build, never from an
# unrelated checkout next to the application or from a network lookup.
set(MEET_MEDIA_CAPTURE_VERSION "")
set(MEET_CAMERA_CAPTURE_VERSION "")
set(MEET_SCREEN_CAPTURE_VERSION "")
set(MEET_WEBRTC_VERSION "")

function(meet_read_version_file output path pattern)
  if(EXISTS "${path}")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${path}")
    file(STRINGS "${path}" version_lines REGEX "${pattern}")
    if(version_lines)
      string(REGEX MATCH "${pattern}" matched "${version_lines}")
      set(${output} "${CMAKE_MATCH_1}" PARENT_SCOPE)
    endif()
  endif()
endfunction()

if(MEET_WITH_LIVEKIT)
  get_target_property(capture_imported media_capture::screen IMPORTED)
  if(NOT capture_imported)
    get_target_property(capture_source media_capture::screen SOURCE_DIR)
    get_directory_property(MEET_MEDIA_CAPTURE_VERSION DIRECTORY "${capture_source}" DEFINITION PROJECT_VERSION)
    get_directory_property(screen_source DIRECTORY "${capture_source}" DEFINITION MEDIA_CAPTURE_SCREEN_CAPTURE_LITE_SOURCE_DIR)
    meet_read_version_file(MEET_SCREEN_CAPTURE_VERSION "${screen_source}/CMakeLists.txt"
      "project\\([^\n]*VERSION[ \t]+([0-9]+[.][0-9]+([.][0-9]+)?)")
  elseif(DEFINED media-capture_VERSION)
    set(MEET_MEDIA_CAPTURE_VERSION "${media-capture_VERSION}")
  endif()
  if(TARGET ccap)
    get_target_property(camera_source ccap SOURCE_DIR)
    get_directory_property(MEET_CAMERA_CAPTURE_VERSION DIRECTORY "${camera_source}" DEFINITION PROJECT_VERSION)
  endif()

  if(MEET_LIVEKIT_SOURCE_DIR)
    get_directory_property(webrtc_source DIRECTORY "${MEET_LIVEKIT_SOURCE_DIR}" DEFINITION libwebrtc_SOURCE_DIR)
    set(webrtc_versions_file "${webrtc_source}/VERSIONS")
  elseif(LiveKitClient_DIR)
    get_filename_component(sdk_prefix "${LiveKitClient_DIR}/../../.." ABSOLUTE)
    set(webrtc_versions_file "${sdk_prefix}/share/livekit-client-cpp/WEBRTC_VERSIONS")
  endif()
  meet_read_version_file(MEET_WEBRTC_VERSION "${webrtc_versions_file}"
    "^WEBRTC_BUILD_VERSION=([0-9]+[.][0-9]+[.][0-9]+[.][0-9]+)")
endif()

configure_file("${CMAKE_CURRENT_LIST_DIR}/BuildVersions.h.in"
  "${CMAKE_CURRENT_BINARY_DIR}/generated/BuildVersions.h" @ONLY)
