#!/bin/bash
# deploy.sh

set -e # exit on any error

PI="sunk@192.168.0.62"
PI_WS="/home/sunk/ros2_ws"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

echo "==> Syncing files..."
rsync -avz --delete \
  --exclude build \
  --exclude install \
  --exclude log \
  --exclude .git \
  --exclude .cache \
  --exclude docs_build \
  --exclude docs_output \
  --exclude cross_reference \
  --exclude pi_img \
  "$SCRIPT_DIR/" "$PI:$PI_WS/"

echo "==> Building on Pi..."

ssh -t "$PI" "bash -c '
    source /opt/ros/jazzy/setup.bash &&
    cd $PI_WS &&
    colcon build --symlink-install
'"

echo "==> Done!"
