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
safety timers, verification combines two tiers covering all 9 firmware
requirements (:doc:`requirements/index`):

#. **Automated Hardware-in-the-Loop (HIL) Protocol Tests** (``tests/test_serial_protocol.py``):
   A ``pytest`` + ``pyserial`` suite automatically verifying 8-byte dual-XOR
   checksum rejection (``'C'``) and unrecognized command rejection (``'E'``)
   while asserting that the 16-relay bitmap (``'G'``) remains unchanged.
#. **Manual Hardware Bench / HIL Cases:** Target-hardware verification cases
   for safe-default relay startup, relay/digital-IO switching, timed pulsing,
   3-minute communication silence fallback, and 1-minute per-relay runtime
   cutoffs.

Test Methodologies & Tools
==========================

* **Automated Serial Fault Injection** (``pytest`` + ``pyserial``): Sends
  deliberately corrupted checksum frames (bytes ``[3]`` and ``[7]``) and
  undefined command bytes (``'X'``) over 9600-baud USB serial, verifies the
  echoed error codes and response checksums, and confirms relay state
  invariance via ``'G'`` status queries. Annotated with
  ``# [itest->SW_REQ__relayactuator__*]`` for automatic extraction into
  :doc:`generated_traces` and optional JUnit XML ingestion.
* **Running-Daemon Safety Guard** (``tests/controllino_protocol.py``): Opening
  an AVR USB serial port triggers a DTR reset and disrupts any active
  controller. Before opening the port, the session fixture aborts immediately
  if ``/var/local/aquarium-ctrl.pid`` is not ``0``, ``pgrep -x aquarium_control``
  finds a live process, or ``aquarium_control.service`` is active in systemd.
  An explicit ``--port`` flag is required (and macOS ``/dev/cu.debug-console``
  is rejected).
* **Autonomous Failsafe Bench Verification:** Unplugging USB serial (or
  silencing heartbeats) to prove the 3-minute communication silence watchdog,
  and holding relays ``R4`` / ``R6`` energized while transmitting valid ``'H'``
  heartbeats to prove the independent 1-minute per-relay runtime guard.
* **Build Verification:** Compiling and flashing the sketch in the Arduino IDE
  targeting ``CONTROLLINO_Boards:avr:controllino_mega`` (:doc:`firmware_build`).

Test Environment & Execution
============================

#. Flash the updated sketch via the Arduino IDE (:doc:`firmware_build`).
#. Connect the CONTROLLINO MEGA via USB serial with live aquarium pumps and
   heaters **disconnected** (verify using relay indicator LEDs and multimeter /
   bench load).
#. Ensure ``aquarium_control`` is stopped (``sudo systemctl stop aquarium_control.service``
   on the Raspberry Pi).
#. Install the lightweight Python test dependencies once and run the automated
   protocol tests:

   .. code-block:: bash

      cd aquariumcontrol-relayactuator
      python3 -m venv .venv
      .venv/bin/pip install -r tests/requirements.txt

      # Hardware-free self-tests (protocol framing & safety guard)
      .venv/bin/pytest -m "not hil"

      # Automated HIL protocol tests against a connected CONTROLLINO MEGA
      .venv/bin/pytest --port /dev/ttyACM0 tests/test_serial_protocol.py
      # (On macOS use the Controllino USB modem port, e.g. --port /dev/cu.usbmodem12201)

      # Optional: export JUnit XML for live pass/fail ingestion by aquariumcontrol-doc
      .venv/bin/pytest --port /dev/ttyACM0 --junitxml=junit.xml tests/test_serial_protocol.py
      cd ../aquariumcontrol-doc
      make strict RELAYACTUATOR_JUNIT_XML=../aquariumcontrol-relayactuator/junit.xml

#. Execute the remaining manual bench verification cases below in sequence.

Quality Gates & Known Limitations
=================================

* **Firmware release gate:** Every firmware modification must compile cleanly
  in the Arduino IDE, pass the automated ``pytest`` protocol suite, and pass
  all manual hardware bench cases below before reconnecting live aquarium
  equipment.
* **Known limitations:** Automated HIL tests require a physically attached
  CONTROLLINO MEGA and therefore execute locally rather than in GitHub Actions
  CI; relay actuation and long-duration watchdog failsafes remain manual bench
  cases.

Traceable Test Cases
====================

Automated HIL Protocol Tests (``pytest``)
-----------------------------------------

.. needtable::
   :filter: type == 'test_case' and repo == 'aquariumcontrol-relayactuator' and test_level == 'integration'
   :columns: id; title; file; result; fully_verifies
   :style: table

Manual Hardware Bench Cases
---------------------------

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
