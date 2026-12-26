if(ANDROID)
  set(MEET_ANDROID_VERSION_CODE 303 CACHE STRING "Android versionCode for APK updates")
  if(NOT MEET_ANDROID_VERSION_CODE MATCHES "^[1-9][0-9]*$" OR MEET_ANDROID_VERSION_CODE GREATER 2100000000)
    message(FATAL_ERROR "MEET_ANDROID_VERSION_CODE must be an integer from 1 to 2100000000")
  endif()
  if(CMAKE_BUILD_TYPE STREQUAL "Release")
    set(meet_android_package "io.livekitcpp.meet")
    set(meet_android_label "Qt LiveKit Meet")
    # Inspect the packaged libraries, including prebuilt Qt plugins and the SDK.
    find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
    set(meet_apk_dir "${CMAKE_CURRENT_BINARY_DIR}/android-build")
    if(QT_USE_TARGET_ANDROID_BUILD_DIR)
      string(APPEND meet_apk_dir "-qt_livekit_meet")
    endif()
    add_custom_target(meet_checked_apk
      COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/tests/check_android_apk.py"
        "${meet_apk_dir}/qt_livekit_meet.apk" --abi "${CMAKE_ANDROID_ARCH_ABI}"
      VERBATIM)
    add_dependencies(meet_checked_apk apk)
  else()
    set(meet_android_package "io.livekitcpp.meet.dev")
    set(meet_android_label "Meet Dev")
  endif()

  # Stage a single manifest for this build tree. Qt fills its version and library placeholders.
  set(meet_android_dir "${CMAKE_CURRENT_BINARY_DIR}/meet-android")
  configure_file(android/AndroidManifest.xml.in "${meet_android_dir}/AndroidManifest.xml" @ONLY)
  foreach(asset IN ITEMS res/drawable-nodpi/meet_icon.png src/io/livekitcpp/meet/MeetActivity.java
      src/io/livekitcpp/meet/MeetingService.java)
    configure_file("android/${asset}" "${meet_android_dir}/${asset}" COPYONLY)
  endforeach()

  if(QT_ANDROID_SDK_BUILD_TOOLS_REVISION)
    set_property(TARGET qt_livekit_meet PROPERTY QT_ANDROID_SDK_BUILD_TOOLS_REVISION
      "${QT_ANDROID_SDK_BUILD_TOOLS_REVISION}")
  endif()
  set_target_properties(qt_livekit_meet PROPERTIES
    QT_ANDROID_PACKAGE_SOURCE_DIR "${meet_android_dir}"
    QT_ANDROID_PACKAGE_NAME "${meet_android_package}"
    QT_ANDROID_MIN_SDK_VERSION 26
    QT_ANDROID_TARGET_SDK_VERSION 35
    QT_ANDROID_VERSION_CODE "${MEET_ANDROID_VERSION_CODE}"
    QT_ANDROID_VERSION_NAME "${PROJECT_VERSION}")
  if(MEET_WITH_LIVEKIT)
    get_target_property(meet_sdk_so ${meet_sdk_target} IMPORTED_LOCATION_RELEASE)
    if(meet_sdk_so)
      set_property(TARGET qt_livekit_meet APPEND PROPERTY QT_ANDROID_EXTRA_LIBS "${meet_sdk_so}")
    endif()
  endif()
elseif(IOS)
  if(MEET_WITH_LIVEKIT)
    enable_language(OBJCXX)
    target_sources(qt_livekit_meet PRIVATE src/platform/MeetingBackground.mm)
    set_source_files_properties(src/platform/MeetingBackground.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    target_link_libraries(qt_livekit_meet PRIVATE "-framework AVFoundation" "-framework UserNotifications")
  endif()
  set_target_properties(qt_livekit_meet PROPERTIES
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_GUI_IDENTIFIER "io.livekitcpp.meet.dev"
    MACOSX_BUNDLE_BUNDLE_NAME "Meet Dev"
    MACOSX_BUNDLE_BUNDLE_VERSION "300"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/ios/Info.plist"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "io.livekitcpp.meet.dev"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "1,2")
endif()
