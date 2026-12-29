Vendor package reference
========================

Dependency selection
--------------------

``CMakeLists.txt`` uses ``find_package(LibDataChannel 0.25.0 CONFIG QUIET)``.
CMake checks the version compatibility declared by the installed
configuration package. The request does not use ``EXACT``.

* The wrapper passes the lookup result as ``SATISFIED`` to
  ``ament_vendor``. When CMake finds a compatible configuration,
  ``ament_vendor`` normally skips the external build.
* When no compatible configuration is found, ``ament_vendor`` fetches
  tag ``v0.25.0`` from the upstream
  `libdatachannel Git repository
  <https://github.com/paullouisageneau/libdatachannel>`_ and builds it.
  The wrapper passes ``USE_GNUTLS=0``, ``USE_NICE=0``, and
  ``CMAKE_BUILD_TYPE=Release`` to that external build. A fresh fallback
  build needs network access to fetch its sources.

Installed CMake interface
-------------------------

In a source-fallback install, the external project is installed under
``opt/libdatachannel_vendor`` relative to the vendor package's install
prefix. Its vendor CMake configuration prepends that location to
``CMAKE_PREFIX_PATH``.

The workspace consumer ``comms`` loads the vendor configuration first,
then resolves the upstream imported target in CONFIG mode.

.. code-block:: cmake

   find_package(libdatachannel_vendor REQUIRED)
   find_package(LibDataChannel 0.25.0 CONFIG REQUIRED)
   target_link_libraries(webrtc_node PRIVATE LibDataChannel::LibDataChannel)

The wrapper also installs ``cmake/Modules/Findlibdatachannel.cmake`` in
``share/libdatachannel_vendor``. Neither the wrapper's discovery check
nor the ``comms`` lookup uses that module. The example above shows the
lookup used by the workspace.
