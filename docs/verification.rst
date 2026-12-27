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

#. **Automated Hardware-in-the-Loop (HIL) Protocol & Failsafe Tests** (``tests/``):
   A ``pytest`` + ``pyserial`` suite automatically verifying:

   * Non-actuating protocol fault injection (``tests/test_serial_protocol.py``):
     8-byte dual-XOR checksum rejection (``'C'``) and unrecognized command
     rejection (``'E'``) while asserting that the 16-relay bitmap (``'G'``)
     remains unchanged.
   * Autonomous hardware failsafe timers (``tests/test_failsafe_timers.py``,
     opt-in via ``--allow-actuation``): the independent 1-minute runtime cutoff
     on refill pump (``R4``) and feeder (``R6``) while heartbeats continue, and
     the 3-minute communication silence watchdog fallback to safe defaults
     (including >3-minute ``'H'`` heartbeat hold).
#. **Manual Hardware Bench / HIL Cases:** Target-hardware verification cases
   for safe-default relay startup, physical relay/digital-IO LED/contact
   verification, timed pulsing, and 16-relay status bitmap inspection.

Test Methodologies & Tools
==========================

* **Automated Serial Fault Injection & Failsafe HIL** (``pytest`` + ``pyserial``):
  Sends deliberately corrupted checksum frames (bytes ``[3]`` and ``[7]``),
  undefined command bytes (``'X'``), and timed relay/heartbeat/silence sequences
  over 9600-baud USB serial, validating responses and 16-relay ``'G'`` bitmaps.
  Annotated with ``# [itest->SW_REQ__relayactuator__*]`` for automatic
  extraction into :doc:`generated_traces` and optional JUnit XML ingestion.
* **Running-Daemon & Actuation Safety Guards** (``tests/controllino_protocol.py``,
  ``tests/conftest.py``): Opening an AVR USB serial port triggers a DTR reset
  and disrupts any active controller. Before opening the port, the session
  fixture aborts immediately if ``/var/local/aquarium-ctrl.pid`` is not ``0``,
  ``pgrep -x aquarium_control`` finds a live process, or
  ``aquarium_control.service`` is active in systemd. An explicit ``--port``
  flag is required (macOS ``/dev/cu.debug-console`` is rejected), and
  relay-actuating failsafe tests are skipped unless ``--allow-actuation`` is
  explicitly passed.
* **Build Verification:** Compiling and flashing the sketch in the Arduino IDE
  targeting ``CONTROLLINO_Boards:avr:controllino_mega`` (:doc:`firmware_build`).

Test Environment & Execution
============================

#. Flash the updated sketch via the Arduino IDE (:doc:`firmware_build`).
#. Connect the CONTROLLINO MEGA via USB serial with live aquarium pumps,
   feeder, and heater **physically disconnected** (verify using relay indicator
   LEDs and multimeter / bench load).
#. Ensure ``aquarium_control`` is stopped (``sudo systemctl stop aquarium_control.service``
   on the Raspberry Pi).
#. Install the lightweight Python test dependencies once and run the automated
   HIL tests:

   .. code-block:: bash

      cd aquariumcontrol-relayactuator
      python3 -m venv .venv
      .venv/bin/pip install -r tests/requirements.txt

      # Hardware-free self-tests (protocol framing, bitmap decoding & safety guard)
      .venv/bin/pytest -m "not hil"

      # Fast non-actuating HIL protocol tests (~5 s; failsafe actuation tests skipped)
      # On Raspberry Pi / Linux:
      .venv/bin/pytest --port=/dev/ttyACM0 tests/test_serial_protocol.py
      # On macOS (list attached ports with `ls /dev/cu.usbmodem*`, e.g. /dev/cu.usbmodem12401):
      .venv/bin/pytest --port=/dev/cu.usbmodem12401 tests/test_serial_protocol.py

      # Full automated HIL suite incl. 1-min runtime guard & 3-min silence watchdog (~8 min)
      # WARNING: Run ONLY with live pumps, feeder, and heater physically disconnected!
      .venv/bin/pytest --port=/dev/ttyACM0 --allow-actuation
      # On macOS:
      .venv/bin/pytest --port=/dev/cu.usbmodem12401 --allow-actuation

      # Optional: export JUnit XML for live pass/fail ingestion by aquariumcontrol-doc
      .venv/bin/pytest --port=/dev/cu.usbmodem12401 --allow-actuation --junitxml=junit.xml
      cd ../aquariumcontrol-doc
      make strict RELAYACTUATOR_JUNIT_XML=../aquariumcontrol-relayactuator/junit.xml

   .. tip::

      Always use ``--port=<device>`` with ``=`` (or set ``CONTROLLINO_PORT=<device>``)
      so ``pytest`` does not mistake the ``/dev/...`` device path for a test
      directory before loading ``pytest.ini`` and ``tests/conftest.py``.

#. Execute the remaining manual bench verification cases below in sequence.

Quality Gates & Known Limitations
=================================

* **Firmware release gate:** Every firmware modification must compile cleanly
  in the Arduino IDE, pass the full automated ``pytest`` HIL suite (with
  ``--allow-actuation`` on the disconnected bench), and pass the remaining
  manual hardware bench cases below before reconnecting live aquarium
  equipment.
* **Known limitations:** Automated HIL tests require a physically attached
  CONTROLLINO MEGA and therefore execute locally rather than in GitHub Actions
  CI; physical contact/LED checks for staggered startup, relay/digital-IO
  switching, and timed pulsing remain manual bench cases.

Traceable Test Cases
====================

Automated HIL Protocol & Failsafe Tests (``pytest``)
----------------------------------------------------

.. needtable::
   :filter: type == 'test_case' and repo == 'aquariumcontrol-relayactuator' and test_level == 'integration'
   :columns: id; title; file; result; fully_verifies
   :style: table

.. note::

   Running ``pytest`` across ``tests/`` executes **13 tests** in total: the
   **4 traceable firmware HIL tests** listed above
   (``tests/test_serial_protocol.py`` and ``tests/test_failsafe_timers.py``)
   plus **9 hardware-free self-tests** in ``tests/test_protocol_helpers.py``
   that verify the Python test harness itself (frame/checksum helpers, bitmap
   decoding, serial-port validation, and the running-daemon safety guard).
   Because the harness self-tests do not verify firmware requirements, they are
   not included in the traceability table. Pass ``-m hil`` to run only the 4
   firmware HIL tests.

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
