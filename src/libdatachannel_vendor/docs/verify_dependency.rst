Check which LibDataChannel installation comms uses
===================================================

Inspect CMake's recorded choices after building the workspace. Run
these commands in Bash from the workspace root inside the
``ros-jazzy`` Distrobox. The paths assume colcon's default build base.

1. Check whether the vendor's initial lookup found an installed
   configuration.

   .. code-block:: bash

      cmake -N -L build/libdatachannel_vendor | grep '^LibDataChannel_DIR:'

   ``LibDataChannel_DIR-NOTFOUND`` records a miss in the initial lookup.
   On a successful fallback build, that value can remain in this cache
   because the library was built separately.

2. Check the configuration the consumer resolved.

   .. code-block:: bash

      cmake -N -L build/comms | grep '^LibDataChannel_DIR:'

   A directory below ``opt/libdatachannel_vendor`` in the workspace
   install indicates that ``comms`` resolved the vendored configuration.
   A path outside that prefix identifies the other installation CMake
   selected. These commands read existing caches without configuring or
   building either package.
