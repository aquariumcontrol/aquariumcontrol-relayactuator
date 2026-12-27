=====================
Firmware Requirements
=====================

Level-2 firmware requirements (``sw_req`` / ``SW_REQ__``) for
:need:`COMP__relayactuator__firmware`
(``AquariumControllino/AquariumControllino.ino``), owned by
``aquariumcontrol-relayactuator`` and derived from Level-1 system requirements
in ``aquariumcontrol-doc``.

.. sw_req:: Initialize Relays to Safe Default States with Staggered Switching
   :id: SW_REQ__relayactuator__safe_default_init
   :reqtype: Operational
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__controllino_heartbeat
   :mitigates: HAZ__controller_hang_relay_stuck
   :verification_method: demonstration
   :tags: needs_impl
   :version: 1

   On controller reset and upon silence-watchdog fallback, the firmware shall
   configure all 16 Controllino relay outputs (``R0..R15``) to their defined
   safe default states (``defStateR0..defStateR15``) with a 100 ms delay between
   relays to limit inrush peak currents, and reset internal ``relayState`` and
   ``unsafeStateCounter`` arrays.

.. sw_req:: Validate 8-Byte Serial Frame Dual XOR Checksums
   :id: SW_REQ__relayactuator__serial_frame_validation
   :reqtype: Interface
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__control_actuators
   :mitigates: HAZ__controller_hang_relay_stuck
   :verification_method: system_test
   :tags: needs_impl, needs_itest
   :version: 1

   The firmware shall receive fixed 8-byte serial frames at 9600 baud and verify
   both XOR checksums (``buf[3] == buf[0] ^ buf[1] ^ buf[2]`` and
   ``buf[7] == buf[4] ^ buf[5] ^ buf[6]``) prior to command execution, rejecting
   corrupted frames without changing actuator state and replying with checksum
   error code ``'C'`` (``answerChecksumsInvalid``).

.. sw_req:: Reject Unrecognized Serial Command Codes
   :id: SW_REQ__relayactuator__unknown_command_error
   :reqtype: Interface
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__control_actuators
   :verification_method: system_test
   :tags: needs_impl, needs_itest
   :version: 1

   When a checksum-valid serial frame contains an unrecognized command byte in
   ``buf[0]``, the firmware shall leave all outputs unchanged, set ``buf[0]`` to
   error code ``'E'`` (``answerError``), recompute the frame checksums, and
   transmit the 8-byte error response.

.. sw_req:: Set and Unset Controllino Relays
   :id: SW_REQ__relayactuator__relay_set_unset
   :reqtype: Functional
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__control_actuators
   :verification_method: system_test
   :tags: needs_impl
   :version: 1

   Upon receiving a valid set (``'S'``) or unset (``'U'``) relay command for
   relay index ``buf[1]`` (``R0..R15``), the firmware shall drive the mapped
   Controllino relay output ``HIGH`` or ``LOW`` respectively, update
   ``relayState[]``, and echo the 8-byte frame.

.. sw_req:: Pulse Controllino Relay for Requested Millisecond Duration
   :id: SW_REQ__relayactuator__relay_pulse
   :reqtype: Functional
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__control_actuators
   :verification_method: system_test
   :tags: needs_impl
   :version: 1

   Upon receiving a valid pulse command (``'P'``) for relay index ``buf[1]``
   (``R0..R15``), the firmware shall drive the relay ``HIGH``, hold for the
   big-endian 16-bit millisecond duration ``(buf[4] << 8) | buf[5]``, drive the
   relay ``LOW``, update ``relayState[]`` to ``false``, and echo the 8-byte
   frame.

.. sw_req:: Set and Unset Controllino Digital Outputs
   :id: SW_REQ__relayactuator__digital_io_control
   :reqtype: Functional
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__control_actuators
   :verification_method: system_test
   :tags: needs_impl
   :version: 1

   Upon receiving a valid digital output command (``'D'`` to set or ``'J'`` to
   unset) for index ``buf[1]`` (``D0..D23``), the firmware shall configure the
   mapped Controllino digital I/O pin as an output, drive it ``HIGH`` or ``LOW``
   respectively, and echo the 8-byte frame.

.. sw_req:: Report 16-Relay State Bitmap on Status Query
   :id: SW_REQ__relayactuator__relay_status_query
   :reqtype: Functional
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__control_actuators
   :verification_method: system_test
   :tags: needs_impl
   :version: 1

   Upon receiving a valid status query command (``'G'``), the firmware shall
   encode ``relayState[0..7]`` into ``buf[4]`` and ``relayState[8..15]`` into
   ``buf[5]``, recompute the XOR checksums, and transmit the 8-byte response
   frame.

.. sw_req:: Communication Silence Watchdog Safe-State Fallback
   :id: SW_REQ__relayactuator__silence_watchdog
   :reqtype: Operational
   :safety: livestock
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__controllino_heartbeat
   :mitigates: HAZ__controller_hang_relay_stuck
   :verification_method: demonstration
   :tags: needs_impl, needs_itest
   :version: 1

   The firmware shall reset ``silenceCounter`` to ``0`` whenever any valid
   checksummed serial frame (including one-way heartbeat ``'H'``, which
   transmits no response frame) is received, increment ``silenceCounter`` once
   per ``pauseTimeMillis`` (10 ms) main-loop cycle, and invoke ``initPins()`` to
   force all relays back to safe default states if ``silenceCounter`` exceeds
   ``silenceCounterMax`` (18,000 cycles, ~3 minutes).

.. sw_req:: Independent Maximum Runtime Guard for Feeder and Refill Pump
   :id: SW_REQ__relayactuator__unsafe_state_timeout
   :reqtype: Operational
   :safety: property
   :security: NO
   :status: valid
   :repo: aquariumcontrol-relayactuator
   :satisfied_by: COMP__relayactuator__firmware
   :derived_from: SYS_REQ__relays__actuator_max_runtime_guard
   :mitigates: HAZ__water_overfill, HAZ__controller_hang_relay_stuck
   :verification_method: demonstration
   :tags: needs_impl, needs_itest
   :version: 1

   Independently of the host controller and heartbeat status, the firmware shall
   supervise continuous active runtime of the fresh water refill pump relay
   (``R4``) and feeder relay (``R6``) and force the relay back to its configured
   safe default state whenever its active duration exceeds
   ``unsafeStateCounterMax`` (6,000 cycles, ~1 minute).
