Bus callback context in the fork
================================

The original Bosch SensorAPI already delegates bus I/O to application-supplied
callbacks. Each callback receives the device address, register address, data
buffer, and byte count. The fork passes one additional argument so a callback
can reach the caller's bus object. The change is in the fork's
`userdata commit <https://github.com/Rtificer/BNO055_SensorAPI/commit/d4803daacc6c52f6c2df27c56188abd89edf7ef8>`_.

.. list-table:: Changes in ``bno055.h``
   :header-rows: 1

   * - Item
     - Fork behavior
   * - ``struct bno055_t``
     - Adds ``void *userdata``. The caller stores an opaque context pointer
       here before initialization and keeps its pointee alive while the
       library can call back.
   * - ``BNO055_WR_FUNC_PTR`` and ``BNO055_RD_FUNC_PTR``
     - Add a final ``void *`` parameter to the write and read callback types.
   * - ``BNO055_BUS_WRITE_FUNC`` and ``BNO055_BUS_READ_FUNC``
     - Pass ``p_bno055->userdata`` as the final argument to the callback.
       Existing call sites in ``bno055.c`` still invoke the macros with the
       original arguments.

The library forwards the pointer without allocating, freeing, or interpreting
it. The delay callback retains its original signature. Build the application
and C library against the same fork header because the struct layout and
callback signatures differ from the pre-fork API. Adapt old callback examples
to include the added argument before using them with the fork.

How BOB supplies the bus object
-------------------------------

BOB's ``sensors::bno055::Driver`` in
``src/sensors/include/sensors/bno055/driver.hpp`` retains a
``std::shared_ptr<i2c::Transport>`` and stores ``bus_.get()`` as
``device_.userdata``. The static C-compatible callbacks cast the opaque
pointer back to ``i2c::Transport*``. The write callback sends the register
address with its data in one write. The read callback sends the register
address and reads the reply in one combined transfer. The same wrapper
therefore works with Linux ``I2cBus`` and the scripted test transport.

``bno055_init()`` still saves a process-global pointer to the active device
structure. The context field provides access to the selected transport but
does not remove that shared state. BOB enforces one live driver per process,
keeps the device structure and bus alive for calls, and expects calls into
the vendor library to be serialized.
