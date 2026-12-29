LibDataChannel vendor package guide
===================================

``libdatachannel_vendor`` makes LibDataChannel available to the
workspace's CMake consumers. It checks for a compatible installation
and can build a pinned upstream release with ``ament_vendor``.

.. toctree::
   :maxdepth: 2

   reference
   verify_dependency
   Package license <standards>

The guide separates reference from procedure according to
`Diátaxis <https://diataxis.fr/>`_. The procedure follows the
`Google developer documentation style guide
<https://developers.google.com/style/procedures>`_. This build-only
package defines no ROS data interfaces or frames to document under
`REP 103 <https://github.com/ros-infrastructure/rep/blob/master/rep-0103.rst>`_
and contains no wrapper C++ API for Doxygen.
