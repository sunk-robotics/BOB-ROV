Integrate and troubleshoot the I²C transport
============================================

Build and link
--------------

#. Declare a dependency on ``i2c`` in the consuming package's ``package.xml``.
#. Find the package and link its exported target. Replace ``my_driver`` with
   your CMake target name. Select C++23 for ``std::expected``.

   .. code-block:: cmake

      find_package(i2c REQUIRED)
      target_link_libraries(my_driver PRIVATE i2c::i2c)
      target_compile_features(my_driver PRIVATE cxx_std_23)

#. Accept ``std::shared_ptr<i2c::Transport>`` in the driver. The caller can
   pass a real ``I2cBus`` or a scripted transport. Check the returned
   ``std::expected`` before using the bus or receive buffer.
#. Build the consuming package with its normal workspace command. To confirm
   that the driver can run without hardware, follow :doc:`testing`.

Troubleshoot bus access
-----------------------

.. list-table::
   :header-rows: 1
   :widths: 29 71

   * - Symptom
     - What to check
   * - The bus cannot be opened.
     - Check ``/dev/i2c-0`` or ``/dev/i2c-1`` on the machine running the
       process. Verify the chosen adapter is enabled, visible in the
       environment, and readable and writable by the process account.
   * - The bus opens but transactions fail.
     - Check the system error message, device address, device availability,
       and adapter support for plain I²C. An open handle only confirms that
       Linux opened the adapter.
   * - Two devices behave differently when polled together.
     - Check whether the device's protocol requires a combined transaction
       or a delay between operations. A bus mutex serializes individual ioctl
       calls and does not implement higher-level sensor timing.
