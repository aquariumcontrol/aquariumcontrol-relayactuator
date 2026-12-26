=======================================
Controllino Hardware Bench Verification
=======================================

Component Test Plan for :need:`MOD__relayactuator`
(``aquariumcontrol-relayactuator``). For the system-wide verification pyramid
and hazard verification matrix, see :doc:`/system/test_plan`.

Scope & Test Levels
===================

Because the firmware runs directly on AVR microcontroller hardware
(**CONTROLLINO MEGA**) controlling live 230 V/24 V relays and autonomous
safety timers, verification is performed as **Manual / Hardware-in-the-Loop
(HIL) Bench Testing** covering all 9 firmware requirements
(:doc:`requirements/index`).

Test Methodologies & Tools
==========================

* **Target-Hardware Protocol & Fault Injection:** Sending valid and
  deliberately corrupted 8-byte XOR-checksummed serial frames over USB serial
  at 9600 baud (via a serial script or ``aquarium_commissioning``) and
  observing echoed frames, error codes (``'C'``, ``'E'``), and physical relay
  LED/contact states.
* **Autonomous Failsafe Verification:** Unplugging USB serial (or silencing
  heartbeats) to prove the 3-minute communication silence watchdog, and holding
  relays ``R4`` / ``R6`` energized while transmitting valid ``'H'`` heartbeats
  to prove the independent 1-minute per-relay runtime guard.
* **Build Verification:** Compiling and flashing the sketch in the Arduino IDE
  targeting ``CONTROLLINO_Boards:avr:controllino_mega`` (:doc:`firmware_build`).

Test Environment & Execution
============================

#. Flash the updated sketch via the Arduino IDE (:doc:`firmware_build`).
#. Connect the CONTROLLINO MEGA via USB serial with live aquarium pumps and
   heaters **disconnected** (verify using relay indicator LEDs and multimeter /
   bench load).
#. Stop ``aquarium_control.service`` on the Raspberry Pi if testing via
   ``aquarium_commissioning`` (:doc:`/operations/commissioning`).
#. Execute every bench verification case below in sequence.

Quality Gates & Known Limitations
=================================

* **Firmware release gate:** Every firmware modification must compile cleanly
  in the Arduino IDE and pass all 9 hardware bench cases below before
  reconnecting live aquarium equipment.
* **Known limitations:** No automated AVR emulator/host unit-test harness is
  configured; all 9 firmware requirements rely on physical target bench
  verification.

Traceable Test Cases
====================

.. test_case:: Verify Safe Default Relay Initialization and Staggered Startup
   :id: TC__relayactuator_manual__safe_default_init
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__safe_default_init
   :tags: relayactuator_manual
   :version: 1

   Power-cycle or reset the CONTROLLINO MEGA and verify via relay indicator LEDs
   and a subsequent ``'G'`` status query that relays ``R0..R9`` and ``R15``
   initialize to ``LOW``, relays ``R10..R14`` initialize to ``HIGH``, and relay
   transitions are staggered by ~100 ms.

.. test_case:: Verify Serial Dual XOR Checksum Rejection
   :id: TC__relayactuator_manual__serial_frame_validation
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__serial_frame_validation
   :tags: relayactuator_manual
   :version: 1

   Send an 8-byte frame with a deliberately corrupted checksum byte (``[3]`` or
   ``[7]``) over USB serial at 9600 baud and confirm no relay changes state and
   the Controllino responds with error code ``'C'``.

.. test_case:: Verify Unrecognized Serial Command Error Response
   :id: TC__relayactuator_manual__unknown_command_error
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__unknown_command_error
   :tags: relayactuator_manual
   :version: 1

   Send an 8-byte frame with valid XOR checksums and an undefined command byte
   (e.g. ``'X'``) over USB serial and confirm no output changes state and the
   Controllino responds with a valid-checksum ``'E'`` error frame.

.. test_case:: Verify Relay Set and Unset Commands
   :id: TC__relayactuator_manual__relay_set_unset
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__relay_set_unset
   :tags: relayactuator_manual
   :version: 1

   Send ``'S'`` and ``'U'`` commands for relays ``R0..R15`` via
   ``aquarium_commissioning`` or a serial test script and verify physical relay
   states and echoed 8-byte responses.

.. test_case:: Verify Timed Relay Pulse Command
   :id: TC__relayactuator_manual__relay_pulse
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__relay_pulse
   :tags: relayactuator_manual
   :version: 1

   Send a ``'P'`` command with a known duration (e.g. 500 ms in bytes
   ``[4..5]``) and verify that the target relay energizes for ~500 ms, returns
   to ``LOW``, and echoes the checksummed 8-byte frame.

.. test_case:: Verify Digital Output Set and Unset Commands
   :id: TC__relayactuator_manual__digital_io_control
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__digital_io_control
   :tags: relayactuator_manual
   :version: 1

   Send ``'D'`` and ``'J'`` commands for digital outputs ``D0..D23`` and verify
   pin voltage levels and echoed 8-byte responses.

.. test_case:: Verify 16-Relay Status Bitmap Query
   :id: TC__relayactuator_manual__relay_status_query
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__relay_status_query
   :tags: relayactuator_manual
   :version: 1

   Set a known subset of relays across ``R0..R7`` and ``R8..R15``, send a
   ``'G'`` query frame, and verify that response bytes ``[4]`` and ``[5]`` match
   the exact relay state bitmap with valid XOR checksums.

.. test_case:: Verify 3-Minute Silence Watchdog Fallback to Safe State
   :id: TC__relayactuator_manual__silence_watchdog
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__silence_watchdog
   :tags: relayactuator_manual
   :version: 1

   Energize non-default relays (e.g. heater and refill pump), confirm periodic
   ``'H'`` heartbeat frames keep them energized for >3 minutes, then stop
   sending frames (or unplug USB serial) and verify that all relays return to
   their safe default states after ~3 minutes.

.. test_case:: Verify 1-Minute Independent Runtime Cutoff for Feeder and Refill Pump
   :id: TC__relayactuator_manual__unsafe_state_timeout
   :repo: aquariumcontrol-relayactuator
   :test_level: manual
   :framework: manual
   :result: not_run
   :fully_verifies: SW_REQ__relayactuator__unsafe_state_timeout
   :tags: relayactuator_manual
   :version: 1

   Energize the fresh water refill pump (``R4``) and feeder (``R6``) relays
   while continuing to transmit valid ``'H'`` heartbeats so the 3-minute silence
   watchdog does not fire, and verify that the Controllino autonomously forces
   each relay back to its safe default state after ~1 minute.
