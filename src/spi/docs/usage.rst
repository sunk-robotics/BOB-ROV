Integrate and troubleshoot the SPI transport
============================================

Integrate a driver
------------------

Use the following steps in a ROS 2 package that needs Linux SPI support.

#. Declare an execution and build dependency on ``spi`` in the consuming
   package's ``package.xml``.
#. In the consuming ``CMakeLists.txt``, find the package and link its exported
   interface target. Replace ``my_driver`` with your target name. The
   headers use C++23 for ``std::expected``.

   .. code-block:: cmake

      find_package(spi REQUIRED)
      target_link_libraries(my_driver PRIVATE spi::spi)
      target_compile_features(my_driver PRIVATE cxx_std_23)

#. Give your driver a ``std::shared_ptr<spi::Transport>``. Open the device
   with ``SpiBus::get_instance()`` at the application boundary. Configure
   the mode, bits per word, and maximum speed expected by the peripheral
   before transferring bytes. Check the result of each call. See
   :doc:`transactions` for the valid bus and chip-select pairs.
#. Build the consuming package. Use the scripted example in :doc:`testing`
   to check your configuration and expected transfers without hardware.

The vehicle's motor controller selects the bus, chip select, and requested
clock speed through ``spi_bus``, ``cs``, and ``spi_speed`` in
``src/bringup/config/hardware/motor_controller.yaml``. The checked-in YAML
uses bus 0, chip select 0, and 100,000 Hz. The motor driver configures mode 0
and eight bits per word. These are motor controller settings. The SPI
wrapper does not select device-specific settings when opening the file.

Troubleshoot device access
--------------------------

.. list-table::
   :header-rows: 1
   :widths: 34 66

   * - Symptom
     - What to check
   * - The bus or chip select is rejected.
     - Check the supported pairs in :doc:`transactions`. The maximum chip
       select value differs by bus.
   * - Opening the device fails.
     - Check that the expected ``/dev/spidevB.C`` node exists and that the
       process has read and write access. Here ``B`` is the bus number and
       ``C`` is the chip select. Check visibility from inside any container
       where the process runs.
   * - The chip select is already in use.
     - Look for another live ``SpiBus`` handle for the same device in this
       process. Pass the existing shared handle to another caller when they
       are intended to share a device and use compatible settings.
   * - Transfers fail or the replies are invalid.
     - Check the system error, buffer sizes, SPI settings, and device
       connections. A completed SPI transfer only confirms that the host
       transaction completed. Check the peripheral's response at the
       protocol layer. The motor controller checks its frame CRC and rejects
       an all-zero reply.
