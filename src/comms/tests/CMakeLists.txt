add_executable(test_http_server test_http_server.cpp)
target_include_directories(test_http_server PRIVATE ../include)
target_link_libraries(test_http_server PRIVATE
  LibDataChannel::LibDataChannel
  httplib::httplib
  ament_index_cpp::ament_index_cpp
)

foreach(asset_state IN ITEMS present missing)
  set(fixture_prefix "${CMAKE_CURRENT_BINARY_DIR}/assets-${asset_state}")
  file(WRITE "${fixture_prefix}/share/ament_index/resource_index/packages/topside" "")
  if(asset_state STREQUAL "present")
    file(WRITE "${fixture_prefix}/share/topside/webgui/index.html" "comms test index\n")
    file(WRITE "${fixture_prefix}/share/topside/config/input.yaml" "send_rate_hz: 50\n")
  endif()

  add_test(NAME http_server_assets_${asset_state} COMMAND test_http_server "${asset_state}")
  set_tests_properties(http_server_assets_${asset_state} PROPERTIES
    ENVIRONMENT "AMENT_PREFIX_PATH=${fixture_prefix}"
    TIMEOUT 20
  )
endforeach()
