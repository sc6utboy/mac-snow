cmake_minimum_required(VERSION 3.20)
project(MacSnow LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB CORE_SOURCES CONFIGURE_DEPENDS core/*.cpp)
add_library(snow_core STATIC ${CORE_SOURCES})
target_include_directories(snow_core PUBLIC core)
target_compile_options(snow_core PRIVATE -Wall -Wextra)

enable_testing()
file(GLOB TEST_SOURCES CONFIGURE_DEPENDS tests/*.cpp)
add_executable(snow_tests ${TEST_SOURCES})
target_link_libraries(snow_tests PRIVATE snow_core)
add_test(NAME snow_tests COMMAND snow_tests)

if(APPLE)
  enable_language(OBJCXX)
  set(CMAKE_OSX_DEPLOYMENT_TARGET 13.0)
  set(APP_ICON ${CMAKE_SOURCE_DIR}/mac/AppIcon.icns)
  add_executable(MacSnow MACOSX_BUNDLE
    mac/main.mm mac/app_delegate.mm mac/overlay_view.mm mac/scenery_draw.mm mac/window_source.mm mac/spaces.mm)
  set_target_properties(MacSnow PROPERTIES
    LINK_DEPENDS ${APP_ICON}
    MACOSX_BUNDLE_INFO_PLIST ${CMAKE_SOURCE_DIR}/mac/Info.plist)
  target_compile_options(MacSnow PRIVATE -fobjc-arc -Wall -Wextra)
  target_link_libraries(MacSnow PRIVATE snow_core
    "-framework AppKit" "-framework CoreGraphics" "-framework QuartzCore"
    "-framework ApplicationServices" "-framework ColorSync")
  # Add the icon, then sign the whole bundle (ad-hoc). Both happen in one step
  # so the signature always covers the resources.
  add_custom_command(TARGET MacSnow POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory $<TARGET_BUNDLE_CONTENT_DIR:MacSnow>/Resources
    COMMAND ${CMAKE_COMMAND} -E copy ${APP_ICON} $<TARGET_BUNDLE_CONTENT_DIR:MacSnow>/Resources/
    COMMAND codesign --force --sign - $<TARGET_BUNDLE_DIR:MacSnow>
    VERBATIM)
  # `cmake --install build` puts the app into /Applications.
  set(MACSNOW_APP_DIR /Applications CACHE PATH "Where `cmake --install` puts MacSnow.app")
  install(TARGETS MacSnow BUNDLE DESTINATION ${MACSNOW_APP_DIR})
endif()
