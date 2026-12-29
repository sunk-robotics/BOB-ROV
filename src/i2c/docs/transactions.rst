I²C transaction reference
=========================

Bus selection and lifetime
--------------------------

``I2cBus::get_instance()`` accepts ``I2cBus::BusNum::bus_0`` and ``bus_1``,
corresponding to ``/dev/i2c-0`` and ``/dev/i2c-1``. The wrapper indexes a
two-entry table directly, so validate any external bus number before casting
it to ``BusNum``. The vehicle sensor nodes enforce that range on their
``i2c_bus`` parameters and default to bus 1.

The first caller opens the selected device with read/write access. Later
callers in the same process share the live handle for that bus. The registry
keeps only a weak reference, so releasing the last owner closes the file
descriptor and a later call can reopen it. A mutex protects each bus handle
for the duration of an individual transaction. A sequence of separate calls
can interleave with calls from another driver. Use a combined transfer when
the device expects a write followed by a read without an intervening stop.

Transaction API
---------------

.. list-table::
   :header-rows: 1
   :widths: 38 62

   * - Call
     - Operation
   * - ``read(address, receive_buffer)``
     - Reads the requested number of bytes using one I²C message.
   * - ``write(address, transmit_buffer)``
     - Sends the supplied bytes using one I²C message.
   * - ``transfer(address, transmit_buffer, receive_buffer)``
     - Sends a write and then a read to the same address in one ``I2C_RDWR``
       call with a repeated start between the messages.
   * - ``I2cBus::transaction(messages)``
     - Submits a caller-built span of Linux ``i2c_msg`` structures in one
       ioctl. This Linux-specific method is outside ``i2c::Transport``.

Pass the seven-bit device address without a read/write bit. The transmit and
receive spans supply the storage and byte counts. Keep the storage valid
until the call returns. The convenience methods store message lengths in
16-bit fields and do not validate span sizes against the adapter's limits.
Use buffers that fit both the field and the Linux adapter's limits. The
adapter must support plain I²C transactions for ``I2C_RDWR``. See the
`Linux I²C userspace interface <https://docs.kernel.org/i2c/dev-interface.html>`_.

Failure behavior
----------------

An ``open`` or ``ioctl`` failure returns an error code from the system
category. The wrapper treats a nonnegative ioctl result as success and does
not check how many messages were completed. Retries, response validation,
and device timing are the driver's responsibility. Destruction logs a close
failure to stderr by default. The CMake option ``I2C_ROS_LOGGING`` selects
the ROS dependency and defines ``I2C_ROS_LOGGING`` on the exported target,
while the header currently checks ``I2C_UTILS_ROS_LOGGING``. Setting the
CMake option alone therefore still selects stderr.
