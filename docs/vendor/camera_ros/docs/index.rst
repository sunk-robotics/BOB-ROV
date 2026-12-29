Camera ROS package integration
==============================

The workspace imports ``camera_ros`` at tag ``0.8.1`` through
``dependencies.repos``. The package provides the ROS executable and
component that connect vehicle bringup to the workspace's libcamera
dependency.

.. toctree::
   :maxdepth: 2

   verify_installation
   reference
   Package license <standards>

The guide separates the installation check from the package reference
following `Diátaxis <https://diataxis.fr/>`_. The check follows the
`Google procedure guide <https://developers.google.com/style/procedures>`_.
The wrapper reference covers the frame setting relevant to
`ROS REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_.
The wrapper exposes ROS entry points, so this guide uses Sphinx alone and
omits Doxygen generation for the upstream driver's C++ implementation.
See the `upstream README at tag 0.8.1
<https://github.com/christianrauch/camera_ros/blob/0.8.1/README.md>`_
for driver documentation.
