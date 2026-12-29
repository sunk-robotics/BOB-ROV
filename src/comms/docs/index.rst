Comms package guide
===================

``comms`` serves the topside browser, answers WebRTC offers, and bridges
ROS telemetry and topside arm commands. The hardware launch loads
``comms::WebRtcNode`` into ``rov_container``. The package also installs
``webrtc_node_exe`` for standalone use.

Open the `C++ API reference <generated/doxygen/html/index.html>`_.

.. toctree::
   :maxdepth: 2

   tutorial
   operations
   reference
   architecture
   Package license <standards>

The guide follows `Diátaxis <https://diataxis.fr/>`_ and the
`Google procedure guide <https://developers.google.com/style/procedures>`_.
The interface reference uses
`ROS REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_,
and the C++ reference is generated from
`Doxygen comments <https://www.doxygen.nl/manual/commands.html>`_.
