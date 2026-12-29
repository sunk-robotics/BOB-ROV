BNO055 vendor package guide
===========================

``bno055_vendor`` packages the Bosch BNO055 SensorAPI fork for a ROS 2
workspace. It exports the C library and its matching header. An application
provides bus and delay callbacks. In BOB, the ``sensors`` package adapts
those callbacks to an ``i2c::Transport`` and provides the ROS IMU node.

The guide covers the ROS package and the fork's callback context change.
For sensor API details, see the
`original library README <https://github.com/Rtificer/BNO055_SensorAPI/blob/d58d1b1/README.md>`_.

.. toctree::
   :maxdepth: 2

   integration
   callback_context
   Standard documents <standards>
