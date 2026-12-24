========================================
aquariumcontrol-relayactuator Components
========================================

Software module (``sw_mod`` / ``MOD__``) and component inventory
(``comp`` / ``COMP__``) for the Controllino Maxi Arduino firmware repository
``aquariumcontrol-relayactuator``.

.. sw_mod:: Controllino Relay Actuator Firmware
   :id: MOD__relayactuator
   :repo: aquariumcontrol-relayactuator
   :language: cpp_arduino
   :status: valid
   :safety: livestock
   :security: NO
   :consists_of: COMP__relayactuator__firmware
   :implements: INT__controllino_serial
   :version: 1

   Arduino-based firmware deployed on the Controllino Maxi industrial PLC
   (``AquariumControllino/AquariumControllino.ino``) that executes relay switching commands received
   over USB serial and enforces autonomous local failsafe timers.

.. comp:: Controllino Main Loop & Relay Controller
   :id: COMP__relayactuator__firmware
   :repo: aquariumcontrol-relayactuator
   :language: cpp_arduino
   :status: valid
   :safety: livestock
   :security: NO
   :belongs_to: FEAT__relay_actuation
   :implements: INT__controllino_serial
   :version: 1

   Single-sketch Controllino Maxi firmware (``AquariumControllino/AquariumControllino.ino``)
   handling 8-byte checksummed serial framing, relay/digital-IO switching,
   safe-state initialization, communication silence watchdog, and per-relay
   maximum runtime supervision.
