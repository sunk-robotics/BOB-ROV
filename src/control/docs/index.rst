Motor controller package guide
==============================

The ``control`` package loads ``control::MotorControllerNode`` in the vehicle's
``rov_container``. It accepts eight timestamped, normalized motor commands,
keeps track of when the controller can accept throttle, and exchanges commands
and telemetry with the STM32F405 over SPI. The STM32 firmware applies the
limits and drives the ESCs using bidirectional DShot.

The ROS and firmware repositories define opposite ends of the same interface.
The ROS wire implementation is in ``include/control/motor_controller_driver.hpp``.
The companion ``stm32f405-motor-controller`` repository defines the frame in
``Core/Inc/spi_frame.h`` and processes it in ``Core/Src/spi_link.c``.

In this workspace, WebRTC decodes the topside vehicle command, but forwarding
it to motor control is still pending. The controller subscribes to explicit
per-motor commands on ``motor/throttle``. It has no surge, sway, heave, or yaw
mixer.

Open the `C++ API reference <generated/doxygen/html/index.html>`_.

.. toctree::
   :maxdepth: 2

   operation
   ros_interface
   interlock
   spi_protocol
   Package license <standards>
