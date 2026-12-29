Update and verify the schemas
=============================

Edit the canonical ``.proto`` files in ``src/protocol/proto/``. The package
installs them under ``share/protocol/proto/``. The ``comms`` CMake build uses
``protoc`` to generate C++ classes via ``protobuf_generate_cpp``. The
``topside`` CMake build uses the locked npm toolchain and ``pbjs`` to generate
``protocol_pb.js`` along with the web assets. Neither consumer keeps generated
bindings in the source tree.

Rebuild both consumers
----------------------

Use a Jazzy shell with the ROS underlay sourced. Run these steps from the
workspace root.

#. Make the schema change. Preserve existing field numbers and meanings.
   Reserve the number and name of any removed field. Apply the Protobuf
   compatibility rules when changing types, enums, or ``oneof`` alternatives.
   Updating a schema does not implement an unwired command or provide an
   older receiver with the semantics of a new field. See the
   `proto3 guide on updating message types <https://protobuf.dev/programming-guides/proto3/#updating>`_.
#. Build both consumers so they regenerate bindings from the same installed
   schemas.

   .. code-block:: bash

      colcon build --packages-up-to comms topside \
        --cmake-args -DPython3_EXECUTABLE=/usr/bin/python3

#. Source the overlay and verify the two installed schema files and the
   browser bindings. Each ``test -f`` returns zero if that file exists.

   .. code-block:: bash

      source install/setup.bash
      protocol_share=$(ros2 pkg prefix --share protocol)
      topside_share=$(ros2 pkg prefix --share topside)
      test -f "$protocol_share/proto/control.proto"
      test -f "$protocol_share/proto/telemetry.proto"
      test -f "$topside_share/webgui/protocol_pb.js"

#. Verify both directions with the generated bindings. Encode a control
   frame with the browser bindings and decode it with the C++ bindings.
   Encode telemetry in C++ and decode it in the browser runtime. Check
   values and field presence, including the arm ``oneof`` and an absent
   sample. Check timestamp handling with the shipped browser runtime, which
   can round 64-bit integers above JavaScript's safe integer range.

The documentation review built both consumers in Jazzy and checked binary
interoperability with their generated bindings in both directions. It did
not start a WebRTC session or operate hardware.
