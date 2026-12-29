Arm package guide
=================

``arm`` provides ``arm::EndEffectorNode``, a ROS 2 component for a serial
chain of revolute joints. It accepts absolute joint targets from a leader
arm or linear tool velocity from a gamepad. It passes bounded position
targets through directly and solves inverse kinematics for velocity commands.

The ``topside`` browser chooses an operator input, ``comms`` forwards it to
the component, and the component publishes the resulting joint command.
The hardware launch loads the component. The workspace currently supplies
no actuator driver that consumes the joint commands or publishes joint
feedback. The installed entry point is a component plugin.

Open the `C++ API reference <generated/doxygen/html/index.html>`_.

.. toctree::
   :maxdepth: 2

   operations
   reference
   kinematics
   Package license <standards>
