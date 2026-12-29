cmake_minimum_required(VERSION 3.11)
project(comms)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(libdatachannel_vendor REQUIRED)
find_package(LibDataChannel 0.25.0 CONFIG REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(sensor_msgs REQUIRED)
find_package(interfaces REQUIRED)
find_package(ament_index_cpp REQUIRED)
find_package(Protobuf REQUIRED MODULE)
find_package(protocol REQUIRED)
set(protocol_schema_directory "${protocol_DIR}/../proto")
protobuf_generate_cpp(protocol_sources protocol_headers
  "${protocol_schema_directory}/telemetry.proto"
  "${protocol_schema_directory}/control.proto"
)
add_library(webrtc_node SHARED
  src/webrtc_node.cpp
  ${protocol_sources}
  ${protocol_headers}
)

target_include_directories(webrtc_node PUBLIC include)
target_include_directories(webrtc_node PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

include(FetchContent)
fetchcontent_declare(
  httplib
  GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
  GIT_TAG        v0.72.0
  EXCLUDE_FROM_ALL
)

# build independently please
set(HTTPLIB_INSTALL OFF CACHE BOOL "" FORCE)
fetchcontent_makeavailable(httplib)
target_compile_definitions(webrtc_node PRIVATE
  CPPHTTPLIB_THREAD_POOL_COUNT=1
  CPPHTTPLIB_THREAD_POOL_MAX_COUNT=1
)

target_link_libraries(webrtc_node LibDataChannel::LibDataChannel httplib::httplib protobuf::libprotobuf)

ament_target_dependencies(
  webrtc_node
  rclcpp
  rclcpp_components
  geometry_msgs
  sensor_msgs
  interfaces
  ament_index_cpp
)

rclcpp_components_register_node(
  webrtc_node
  PLUGIN "comms::WebRtcNode"
  EXECUTABLE webrtc_node_exe
)

install(TARGETS webrtc_node DESTINATION lib/)
install(TARGETS webrtc_node_exe DESTINATION lib/${PROJECT_NAME})


if(BUILD_TESTING)
  enable_testing()
  add_subdirectory(tests)

  find_package(ament_lint_auto REQUIRED)
  # the following line skips the linter which checks for copyrights
  # comment the line when a copyright and license is added to all source files
  set(ament_cmake_copyright_FOUND TRUE)
  # the following line skips cpplint (only works in a git repo)
  # comment the line when this package is in a git repo and when
  # a copyright and license is added to all source files
  set(ament_cmake_cpplint_FOUND TRUE)
  list(APPEND AMENT_LINT_AUTO_EXCLUDE ament_cmake_uncrustify)
  ament_lint_auto_find_test_dependencies()
endif()

ament_package()
