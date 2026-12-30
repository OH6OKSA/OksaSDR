# OksaSDR on an Apple Watch (roadmap 531): a project of its own, as the iPhone
# app's is made for iOS alone and has no Swift. mobile/watch/apple/build.sh
# makes OksaWatch.app; the iOS workflow puts it into the archived iPhone app
# (OksaSDR.app/Watch) before that is signed.
cmake_minimum_required(VERSION 3.28)
project(OksaWatch LANGUAGES Swift)

set(AETHER_MOBILE_BUNDLE_ID "com.aethersdr.mobile" CACHE STRING "The iPhone app's bundle id; the watch app's is this and .watchkitapp")
set(AETHER_MOBILE_BUILD_NUMBER "1" CACHE STRING "CFBundleVersion: the same as the iPhone app's, or App Store Connect refuses both")
# The version is the iPhone app's own line.
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/../../CMakeLists.txt" _parts REGEX "^set\\(OKSASDR_VERSION_(MAJOR|MINOR) [0-9]+\\)")
string(REGEX MATCHALL "[0-9]+" _numbers "${_parts}")
list(JOIN _numbers "." OKSASDR_VERSION)

add_executable(OksaWatch MACOSX_BUNDLE
    OksaWatchApp.swift Ear.swift PhoneLink.swift RadioView.swift Talk.swift Voice.swift VoiceSender.swift
    Assets.xcassets)
set_source_files_properties(Assets.xcassets PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
target_link_libraries(OksaWatch PRIVATE "-framework SwiftUI" "-framework WatchKit" "-framework WatchConnectivity" "-framework AVFoundation")
set_target_properties(OksaWatch PROPERTIES
    MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
    XCODE_ATTRIBUTE_PRODUCT_BUNDLE_IDENTIFIER "${AETHER_MOBILE_BUNDLE_ID}.watchkitapp"
    XCODE_ATTRIBUTE_PRODUCT_NAME "OksaWatch"
    XCODE_ATTRIBUTE_TARGETED_DEVICE_FAMILY "4"
    XCODE_ATTRIBUTE_ASSETCATALOG_COMPILER_APPICON_NAME "AppIcon"
    XCODE_ATTRIBUTE_CURRENT_PROJECT_VERSION "${AETHER_MOBILE_BUILD_NUMBER}"
    XCODE_ATTRIBUTE_MARKETING_VERSION "${OKSASDR_VERSION}"
    XCODE_ATTRIBUTE_SWIFT_VERSION "5.0"
    XCODE_ATTRIBUTE_ENABLE_PREVIEWS NO
    XCODE_ATTRIBUTE_ARCHS "$(ARCHS_STANDARD)"
)
