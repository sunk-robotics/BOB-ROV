Build and consume the vendor package
====================================

BOB imports this fork into ``src/bno055_vendor`` using ``dependencies.repos``.
The vendor project is a separate Git checkout. The dependency entry follows
the fork's ``master`` branch, so the checked-out revision determines the
exact library and callback interface used by the workspace.

Package exports
---------------

.. list-table::
   :header-rows: 1

   * - Item
     - Value
   * - ROS package
     - ``bno055_vendor``
   * - CMake target
     - ``bno055_vendor::bno055``
   * - Build output
     - A position-independent static C99 library built from ``bno055.c``.
       ``bno055_support.c`` is example code and stays outside the build.
   * - Installed public header
     - ``bno055.h``
   * - ROS runtime interfaces
     - The package provides a library. The consumer owns any ROS nodes,
       topics, parameters, and transport configuration.

Link a consumer
---------------

#. In the consumer's ``package.xml``, declare a dependency on ``bno055_vendor``.
#. Find the package and link the exported target. Replace ``my_driver`` with
   the name of the consumer's CMake target.

   .. code-block:: cmake

      find_package(bno055_vendor REQUIRED)
      target_link_libraries(my_driver PRIVATE bno055_vendor::bno055)

#. Include the installed ``bno055.h``. In C++, wrap the include in an
   ``extern "C"`` block, as the BOB sensor wrapper does. Set up the bus
   callbacks and their context as described in :doc:`callback_context`.
#. In a Jazzy shell at the BOB workspace root, build the consumer and its
   dependencies. For BOB, a successful build of these packages verifies that
   the C library exports the symbols the wrapper uses.

   .. code-block:: bash

      colcon build --packages-up-to sensors \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3 -DBUILD_TESTING=ON

Verify BOB's callback wiring
----------------------------

After building the packages above, run the BNO055 test from the BOB workspace
root. CTest should report one passing test. It uses a scripted transport to
check the expected initialization and callback transactions without opening
an I²C device.

.. code-block:: bash

   ctest --test-dir build/sensors --output-on-failure -R '^bno055_driver$'

The documentation review verified the generated guide, the Jazzy package
build, and the scripted BNO055 check. Physical sensor operation was outside
this verification.
