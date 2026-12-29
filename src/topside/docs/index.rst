Topside package guide
=====================

``topside`` installs the ROV telemetry page and its operator input
configuration. The ``comms`` node serves the page and bridges WebRTC
messages to ROS. Open the page at the bridge's HTTP address.

.. toctree::
   :maxdepth: 2

   tutorial
   operations
   input_reference
   browser_behavior
   Package metadata <standards>

The pages follow `Diátaxis <https://diataxis.fr/>`_ and the
`Google procedure guide <https://developers.google.com/style/procedures>`_.
The input and telemetry references distinguish
`ROS REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_
units and axes from wire conventions. The package contains browser
JavaScript and CMake rules, so rosdoc2 uses Sphinx for the guide.
