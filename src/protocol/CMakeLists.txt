cmake_minimum_required(VERSION 3.8)
project(protocol)

find_package(ament_cmake REQUIRED)

# Schemas only: each consumer generates bindings for its own language.
install(
  DIRECTORY proto/
  DESTINATION share/${PROJECT_NAME}/proto
)

ament_package()
