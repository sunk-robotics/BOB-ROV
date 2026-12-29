cmake_minimum_required(VERSION 3.8)
project(arm)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(ament_cmake REQUIRED)
find_package(Eigen3 REQUIRED)
find_package(rclcpp REQUIRED)
find_package(rclcpp_components REQUIRED)
find_package(geometry_msgs REQUIRED)
find_package(interfaces REQUIRED)
find_package(sensor_msgs REQUIRED)

add_library(end_effector_node SHARED src/end_effector_node.cpp)
target_include_directories(end_effector_node PRIVATE include)
target_link_libraries(end_effector_node Eigen3::Eigen)
ament_target_dependencies(end_effector_node rclcpp rclcpp_components geometry_msgs interfaces sensor_msgs)
rclcpp_components_register_nodes(end_effector_node "arm::EndEffectorNode")

install(TARGETS end_effector_node DESTINATION lib/)

ament_package()
