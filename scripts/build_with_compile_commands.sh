#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."
cmake_arguments=(-DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DPython3_EXECUTABLE=/usr/bin/python3)
if [[ -n "${CONDA_PREFIX:-}" ]]; then
  cmake_arguments+=("-DCMAKE_IGNORE_PREFIX_PATH=${CONDA_PREFIX}")
fi
colcon build --cmake-args "${cmake_arguments[@]}" "$@"
rm compile_commands.json
jq -s 'add' build/*/compile_commands.json >compile_commands.json
