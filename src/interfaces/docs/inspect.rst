Inspect the installed interfaces
================================

Use a Jazzy shell at the workspace root with ``/opt/ros/jazzy/setup.bash``
sourced. These checks require no running ROS nodes or vehicle hardware.

#. Build the package and source the workspace overlay.

   .. code-block:: bash

      colcon build --packages-select interfaces \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3
      source install/setup.bash

#. Display the installed definitions. Check that ``MotorThrottle`` and
   ``MotorRpm`` each have an eight-element array, and that ``ArmCommand``
   exposes all three mode constants.

   .. code-block:: bash

      ros2 interface show interfaces/msg/ArmCommand
      ros2 interface show interfaces/msg/MotorThrottle
      ros2 interface show interfaces/msg/MotorRpm
      ros2 interface show interfaces/msg/MotorStatus

#. If the vehicle stack is already running, use ``ros2 topic info --verbose``
   with a topic from :doc:`message_reference` to check the actual publisher
   and subscriber endpoints. This is a read-only graph inspection.

To consume the generated types, add ``interfaces`` to the downstream
package manifest. In a C++ ament package, add ``find_package(interfaces REQUIRED)``
and add ``interfaces`` to the target's ``ament_target_dependencies`` list.
For example, the generated header for ``MotorThrottle`` is
``interfaces/msg/motor_throttle.hpp``. In Python, import the message by name
from ``interfaces.msg`` after sourcing the overlay.

The documentation review verified the generated message definitions, the
installed ROS interface descriptions, and a serialization round trip for
all four messages. It did not start a ROS publisher or exercise hardware.
