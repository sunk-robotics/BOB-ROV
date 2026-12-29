Protocol package guide
======================

``protocol`` installs the Protobuf schemas shared by the ROV and the topside
browser. Both use the Protobuf package name ``comms.wire``. The browser
sends ``ControlFrame`` messages to the ROV. The ROV sends ``TelemetryFrame``
messages back to the browser.

The package provides schemas. It builds no nodes or language bindings itself.
``comms`` generates C++ bindings and translates between the binary messages
and the ROS graph. ``topside`` generates the browser bindings. The ROS
messages and the STM32 SPI frames have their own definitions.

.. toctree::
   :maxdepth: 2

   wire_reference
   workflow
   schema_sources
   Package metadata <standards>
