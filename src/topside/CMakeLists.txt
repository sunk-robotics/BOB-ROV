cmake_minimum_required(VERSION 3.11)
project(topside)

find_package(ament_cmake REQUIRED)
find_package(protocol REQUIRED)
set(telemetry_schema "${protocol_DIR}/../proto/telemetry.proto")
set(control_schema "${protocol_DIR}/../proto/control.proto")

find_program(NPM_EXECUTABLE npm)
if(NOT NPM_EXECUTABLE)
  message(FATAL_ERROR "npm is required to generate the browser telemetry bindings")
endif()

set(web_toolchain_dir "${CMAKE_CURRENT_BINARY_DIR}/web_toolchain")
set(web_assets_dir "${CMAKE_CURRENT_BINARY_DIR}/webgui")
foreach(manifest IN ITEMS package.json package-lock.json)
  configure_file("web_build/${manifest}" "${web_toolchain_dir}/${manifest}" COPYONLY)
endforeach()

add_custom_command(
  OUTPUT "${web_toolchain_dir}/dependencies.stamp"
  COMMAND "${NPM_EXECUTABLE}" ci --ignore-scripts --no-audit --no-fund
  COMMAND "${CMAKE_COMMAND}" -E touch "${web_toolchain_dir}/dependencies.stamp"
  WORKING_DIRECTORY "${web_toolchain_dir}"
  DEPENDS "${web_toolchain_dir}/package.json" "${web_toolchain_dir}/package-lock.json"
  VERBATIM
)

# Stage all files in one directory so static file serving also works with ament symlink installs.
add_custom_command(
  OUTPUT "${web_assets_dir}/protocol_pb.js" "${web_assets_dir}/protobuf.min.js"
         "${web_assets_dir}/index.html" "${web_assets_dir}/telemetry.js"
         "${web_assets_dir}/protobuf-LICENSE"
         "${web_assets_dir}/gamepad_source.js" "${web_assets_dir}/control_link.js"
         "${web_assets_dir}/leader_arm_source.js"
         "${web_assets_dir}/input_config.js" "${web_assets_dir}/js-yaml.min.js"
         "${web_assets_dir}/js-yaml-LICENSE"
  COMMAND "${CMAKE_COMMAND}" -E make_directory "${web_assets_dir}"
  COMMAND "${web_toolchain_dir}/node_modules/.bin/pbjs"
          --target static-module --wrap closure --force-long --no-comments
          --out "${web_assets_dir}/protocol_pb.js" "${telemetry_schema}" "${control_schema}"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${web_toolchain_dir}/node_modules/protobufjs/dist/minimal/protobuf.min.js"
          "${web_assets_dir}/protobuf.min.js"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${web_toolchain_dir}/node_modules/protobufjs/LICENSE" "${web_assets_dir}/protobuf-LICENSE"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/webgui/index.html" "${web_assets_dir}/index.html"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/webgui/telemetry.js" "${web_assets_dir}/telemetry.js"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/webgui/gamepad_source.js" "${web_assets_dir}/gamepad_source.js"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/webgui/control_link.js" "${web_assets_dir}/control_link.js"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/webgui/leader_arm_source.js" "${web_assets_dir}/leader_arm_source.js"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${web_toolchain_dir}/node_modules/js-yaml/dist/js-yaml.min.js" "${web_assets_dir}/js-yaml.min.js"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${web_toolchain_dir}/node_modules/js-yaml/LICENSE" "${web_assets_dir}/js-yaml-LICENSE"
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${CMAKE_CURRENT_SOURCE_DIR}/webgui/input_config.js" "${web_assets_dir}/input_config.js"
  DEPENDS "${telemetry_schema}" "${control_schema}" "${web_toolchain_dir}/dependencies.stamp"
          webgui/index.html webgui/telemetry.js
          webgui/gamepad_source.js webgui/control_link.js
          webgui/leader_arm_source.js webgui/input_config.js
  VERBATIM
)
add_custom_target(telemetry_web_assets ALL DEPENDS "${web_assets_dir}/protocol_pb.js")
install(DIRECTORY "${web_assets_dir}/" DESTINATION share/${PROJECT_NAME}/webgui)
install(
  DIRECTORY config/
  DESTINATION share/${PROJECT_NAME}/config
)

ament_package()
