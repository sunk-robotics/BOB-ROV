Interfaces package guide
========================

``interfaces`` defines four shared ROS 2 messages used by the arm, motor
controller, and WebRTC bridge. The ``msg/`` files are the source definitions.
ROS interface generation builds the language bindings from those definitions.
The package runs no nodes and defines no services or actions.

Use the message reference to check topic names, field contracts, and how the
receiving nodes handle each message. Use the generated definitions to see
the exact field types and constants from the ``.msg`` files.

.. toctree::
   :maxdepth: 2

   message_reference
   inspect
   Message definitions <interfaces/message_definitions>
   Package license <standards>
