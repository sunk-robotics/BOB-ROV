Hardware configuration and topic routing
========================================

Hardware launch files resolve parameter YAML from the installed ``bringup``
share directory. Edit the source files under ``src/bringup/config/hardware``.
A symlink install exposes source edits through the installed paths. Rebuild
``bringup`` after editing if the install contains copied files. A parameter
file's node key must match the node's fully qualified name. For example,
``depth_node:`` applies to ``/depth_node`` in the root namespace.

Sensors
-------

All three hardware sensor configurations select ``i2c_bus: 1``. Set that
parameter to match the Linux I²C device for each sensor. If you rename a topic
that feeds WebRTC, update the matching WebRTC topic parameter as well.

.. list-table::
   :header-rows: 1
   :widths: 22 40 38

   * - File
     - Current settings
     - Outputs and caveats
   * - ``imu.yaml``
     - 100 Hz, primary BNO055 address, acceleration, gyro, and magnetometer
       enabled. Fused orientation disabled.
     - ``/imu/imu`` and ``/imu/mag`` with node defaults. The YAML is scoped
       to ``/sensors/imu_node``, while the launch creates ``/imu_node``.
       Use a matching YAML node key for overrides. The IMU publishes with
       the fixed frame ID ``imu_link``.
   * - ``temp_humid.yaml``
     - 10 Hz trigger rate, 100 ms conversion timeout, and 5 ms polling.
     - ``/temphumid/temp`` in °C and ``/temphumid/humid`` as a fraction.
       Its YAML key matches the composed name ``temp_humid_sensor_node``.
   * - ``depth.yaml``
     - 100 Hz trigger rate, ``depth_sensor_link`` frame, and zero configured
       pressure and temperature variance.
     - ``/pressure/pressure`` in Pa and ``/pressure/temp`` in °C. The node
       publishes those two measurements and leaves depth conversion to a
       consumer.

WebRTC and the browser
----------------------

``webrtc.yaml`` sets the telemetry publish rate to 100 Hz and the operator
command timeout to 250 ms. The HTTP listener uses port 8080 by default. The
browser assets and controller bindings come from the installed ``topside``
package. The editable browser configuration is
``src/topside/config/input.yaml``, outside this package's ROS parameter YAML.

.. list-table:: WebRTC telemetry inputs
   :header-rows: 1
   :widths: 33 29 38

   * - WebRTC parameter
     - Topic in hardware bring-up
     - Source
   * - ``pressure_topic``
     - ``/pressure/pressure``
     - Keller LD pressure node.
   * - ``exterior_temp_topic``
     - ``/pressure/temp``
     - Keller LD temperature output.
   * - ``interior_temp_topic``
     - ``/temphumid/temp``
     - AHT20 temperature output.
   * - ``relative_humidity_topic``
     - ``/temphumid/humid``
     - AHT20 humidity output.
   * - ``motor_rpm_topic``, ``motor_status_topic``
     - ``/motor/RPM``, ``/motor/status``
     - Motor controller telemetry read over SPI.
   * - ``pose_topic``, ``twist_topic``, ``accel_topic``
     - ``/rov/pose``, ``/rov/twist``, ``/rov/accel``
     - Expected from an external state estimator. This hardware launch
       starts no estimator. The IMU topics carry different message types.

Arm configuration
-----------------

``arm.launch.py`` loads the end-effector component even when the remote arm
input is disabled. To allow browser arm commands, set ``arm_enabled`` in both
``webrtc.yaml`` and the topside ``input.yaml``. Both ship with the flag off.
The WebRTC YAML sets a maximum tool speed of 0.05 m/s for gamepad inputs.

``arm.yaml`` contains an example four-joint chain. Replace its joint names,
origins, axes, limits, and tool offset with values for the installed arm
before powered operation. The frame uses x forward, y left, and z up. Keep
the leader controller's joint order aligned with ``joint_names``. The other
settings define maximum joint speed, solver damping, and command timeout.
The axis convention follows `REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_.

WebRTC publishes the selected operator command to ``/arm/operator_command``.
The component uses ``/arm/joint_states`` feedback to convert gamepad tool
velocity into joint velocities. Leader arm joint targets use the configured
position limits. Both modes publish to ``/arm/joint_command``. This launch
starts no actuator driver to consume those commands or provide joint feedback.

Camera and motor controller
---------------------------

``camera.yaml`` selects camera index 0, the video role, a 2560 × 1440 YUYV
stream, and ``front_camera`` as its frame ID. The YAML also sets the
``image_raw.ffmpeg`` parameters for ``h264_v4l2m2m``, including bit rate, GOP
size, and encoder buffer options. Check camera capture independently of the
browser. The WebRTC component currently has no ROS camera subscriber to pass
frames from this node to its video track.

``motor_controller.yaml`` selects ``/dev/spidev0.0`` at 100 kHz, a 100 Hz SPI
exchange rate, and a 500 ms timeout for upstream ROS throttle commands. It
also supplies motor pole pairs, per-channel caps, firmware ramp and
soft-current settings, and ROS current-sensor calibration. Zero
``volts_per_amp`` denotes an uncalibrated telemetry channel. Inspect
``/motor/status`` for limit acknowledgement and rearm state.

The motor controller subscribes to ``/motor/throttle`` for eight per-motor
values. The browser sends a vehicle command with surge, sway, heave, and yaw.
The current launch supplies no mixer, and WebRTC currently does not forward
the vehicle command to the motor controller. Receiving telemetry in the
browser does not indicate that vehicle motion is connected.
