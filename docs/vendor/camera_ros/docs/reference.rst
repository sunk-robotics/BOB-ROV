Package reference
=================

Build and installation
----------------------

``camera_ros`` is an imported ``ament_cmake`` package. Its CMake
configuration resolves ``libcamera >= 0.1`` through pkg-config. The
workspace imports the ArduCAM libcamera fork separately to select the
Raspberry Pi build used by this project. The manifest version bound
alone does not select that fork. Use the source pins in
``dependencies.repos`` and the workspace setup in ``scripts/setup_pi.sh``
when building for the vehicle.

.. list-table::
   :header-rows: 1

   * - Entry point
     - Package behavior
   * - ``ros2 run camera_ros camera_node``
     - Runs the registered camera component as a standalone node.
   * - ``camera::CameraNode``
     - Component registered in ``camera_ros`` by the ``camera_component``
       shared library.
   * - ``ros2 launch camera_ros camera.launch.py``
     - Starts ``camera_container``, loads the component, and adds the
       image viewer component if ``image_view`` is registered.

The package launch accepts ``camera`` (camera ID or name, default
``0``) and ``format`` (pixel format, default empty). It passes dimensions
of 640 by 480 pixels. These are settings for this launch entry point.

Vehicle integration
-------------------

The vehicle uses the separate ``bringup`` camera launch included by
``hardware.launch.py``. It loads ``camera::CameraNode`` with the name
``camera_node`` into the existing ``rov_container`` and passes the
installed ``bringup/config/hardware/camera.yaml``. This launch takes
``container`` as its argument, with ``rov_container`` as the default.

That YAML sets the image header frame ID to ``front_camera``. The
launch passes the name as a parameter and creates no TF transform.
The name lacks the REP 103 ``_optical`` suffix. When defining an optical
frame for downstream geometry, use the REP 103 convention of x right,
y down, and z forward and supply the corresponding TF transform.
