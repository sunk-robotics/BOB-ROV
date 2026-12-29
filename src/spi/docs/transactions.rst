SPI transaction reference
=========================

Device selection and lifetime
-----------------------------

.. list-table:: Device names accepted by ``SpiBus``
   :header-rows: 1

   * - Bus selector
     - Chip selects
     - Linux device paths
   * - ``SpiBus::BusNum::spi_0``
     - 0 and 1
     - ``/dev/spidev0.0``, ``/dev/spidev0.1``
   * - ``SpiBus::BusNum::spi_1``
     - 0, 1, and 2
     - ``/dev/spidev1.0``, ``/dev/spidev1.1``, ``/dev/spidev1.2``

``SpiBus::get_path()`` maps a pair to its path without opening the device.
``SpiBus::get_instance()`` opens it for reading and writing. The wrapper
holds one live instance per bus and chip-select pair in a process. It rejects
a second acquisition while that instance is alive. Copies of the returned
``std::shared_ptr`` refer to the same instance. Releasing the last owner
closes the device and permits a later acquisition.

The wrapper shares one mutex per bus within the process. A configuration
call or a single transaction holds that lock across its ioctl operations.
Separate calls can interleave, and the userspace mutex does not coordinate
different processes. Issue related transfer segments in one ``SpiBus::transaction()``
call when they must stay together.

Configuration and transfer calls
--------------------------------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - Call
     - Contract
   * - ``SpiBus::configure(mode_flags, bits_per_word, speed_hertz)``
     - Sets the device's eight-bit Linux SPI mode flags, bits per word, and
       requested maximum speed in hertz. These are separate ioctls. An error
       can leave an earlier setting applied.
   * - ``SpiBus::transfer(receive_buffer, transmit_buffer)``
     - Clocks out the transmit bytes and receives bytes simultaneously in
       one transfer. Both spans must have the same length. Receive comes
       first in the C++ signature.
   * - ``SpiBus::read(receive_buffer)``
     - Submits one receive-only segment with no transmit buffer.
   * - ``SpiBus::write(transmit_buffer)``
     - Submits one transmit-only segment. Incoming data is discarded.
   * - ``SpiBus::transaction(messages)``
     - Submits a span of Linux ``spi_ioc_transfer`` segments through one
       SPI message ioctl. Each segment can specify settings such as
       per-transfer speed and chip-select behavior.

Keep transfer buffers alive until the call returns. The convenience methods
use the device configuration and store the byte count in a 32-bit field.
Use buffers within both that field and the kernel's SPI request limits.
The wrapper does not verify the number of bytes returned by the ioctl.
See the `Linux SPI userspace API <https://docs.kernel.org/spi/spidev.html>`_.

Failure behavior
----------------

Calls return ``std::expected``. Open and ioctl failures carry a system error
code. The SPI error category reports invalid bus and chip-select values,
duplicate acquisition, and unequal receive and transmit lengths. See the
generated reference for the exact ``SpiErrorCode`` enumerator names.

A close failure is logged to stderr by default. The ``SPI_ROS_LOGGING``
CMake option adds the ROS logging dependency and defines
``SPI_ROS_LOGGING``, but the header checks ``SPI_UTILS_ROS_LOGGING``. The
CMake option alone therefore leaves the stderr logger selected.
