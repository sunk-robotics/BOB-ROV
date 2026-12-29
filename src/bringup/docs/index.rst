Bring-up package guide
======================

``bringup`` assembles the vehicle's ROS graph. It installs the launch files
and hardware parameter YAML shipped with this workspace. The component
implementations live in ``sensors``, ``comms``, ``arm``, ``camera_ros``, and
``control``. The ``topside`` package supplies the browser assets served by
``comms``.

Use :doc:`launching` for the full vehicle launch or for loading individual
components into a development container. See :doc:`hardware_configuration`
for the YAML settings and topic connections that must agree across packages.

.. toctree::
   :maxdepth: 2

   launching
   hardware_configuration
   Package license <standards>
