# BOB ROV ROS 2 workspace

The workspace runs the ROV's sensors, motor controller, arm controller, and WebRTC bridge on ROS 2 Jazzy. The topside browser connects to the bridge for telemetry and operator input.

## Build the workspace

1. Open the `ros-jazzy` Distrobox and source ROS in its shell.

   ```bash
   distrobox enter ros-jazzy
   source /opt/ros/jazzy/setup.bash
   ```

2. From the workspace root, import the sources listed in [dependencies.repos](dependencies.repos) on a fresh checkout and install their system dependencies. If you are building the imported Raspberry Pi `libcamera` fork, follow the `libcamera` dependency handling in [scripts/setup_pi.sh](scripts/setup_pi.sh).

3. Build the workspace and source the overlay.

   ```bash
   colcon build --symlink-install --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3
   source install/setup.bash
   ```

For vehicle provisioning, deployment, and launch, see the [bring-up guide](src/bringup/docs/index.rst). The scripts under `scripts/` target the Raspberry Pi over SSH.

## Package guides

| Package | Documentation |
| --- | --- |
| `bringup` | [Vehicle launch, hardware parameters, and troubleshooting](src/bringup/docs/index.rst) |
| `sensors` | [Sensor topics, node configuration, and driver behavior](src/sensors/docs/index.rst) |
| `control` | [Motor controller interface, throttle interlock, and STM32 protocol](src/control/docs/index.rst) |
| `arm` | [Arm command modes, kinematic configuration, and ROS interfaces](src/arm/docs/index.rst) |
| `i2c` | [Linux transactions, transport API, and scripted testing](src/i2c/docs/index.rst) |
| `spi` | [Linux SPI configuration, transfers, and scripted testing](src/spi/docs/index.rst) |
| `interfaces` | [ROS messages for arm commands, motor throttle, and motor telemetry](src/interfaces/docs/index.rst) |
| `protocol` | [WebRTC control and telemetry schemas and binding generation](src/protocol/docs/index.rst) |
| `comms` | [WebRTC bridge, ROS interfaces, and connection troubleshooting](src/comms/docs/index.rst) |
| `topside` | [Browser operation, input mappings, and asset build](src/topside/docs/index.rst) |
| `bno055_vendor` | [Vendor package integration and callback context](docs/vendor/bno055_vendor/docs/index.rst) |
| `camera_ros` | [Imported package, build dependency, and launch entry points](docs/vendor/camera_ros/docs/index.rst) |
| `libdatachannel_vendor` | [Dependency selection, vendor build, and CMake verification](src/libdatachannel_vendor/docs/index.rst) |

From the workspace root in the `ros-jazzy` Distrobox, set up the documentation environment once. Install the Jazzy environment's `python3-venv` and `doxygen` packages if needed.

```bash
/usr/bin/python3 -m venv .cache/docs-venv
.cache/docs-venv/bin/python -m pip install -r docs/requirements.txt
```

The build script uses the workspace documentation environment automatically.
Package guides use Shibuya and link to native C++ reference pages styled with Doxygen Awesome.
In guides with a C++ reference, inline symbols and documented file paths link to Doxygen.
Inline names of other workspace packages link to their Sphinx landing pages.
Build the full workspace documentation to generate all link targets. Qualify names
such as `sensors::aht20::Driver` when several declarations share a short name.

```bash
source /opt/ros/jazzy/setup.bash
./scripts/build_docs.sh
python3 -m http.server 8000 --bind 127.0.0.1 --directory docs_output
```

Open the [workspace documentation homepage](http://127.0.0.1:8000/) to browse every package guide and the available C++ API references. To rebuild just one package, activate the environment with `source .cache/docs-venv/bin/activate` and run `rosdoc2 build --package-path src/topside`, replacing `topside` with the package name. See [Documentation conventions](docs/documentation.md) for writing and verification guidance.

The Documentation workflow builds and publishes the same site on pushes to `main`. To enable publishing, select **GitHub Actions** under **Settings → Pages → Build and deployment → Source**. Then run **Actions → Documentation → Run workflow** on `main`.

## External dependencies

Source imports are defined in [dependencies.repos](dependencies.repos). CMake selects `cpp-httplib` v0.72.0 in `comms` and requests `LibDataChannel` 0.25.0 in `comms` and `libdatachannel_vendor`. The browser dependency versions are recorded in [the topside npm lockfile](src/topside/web_build/package-lock.json).
