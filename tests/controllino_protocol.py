# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Uwe Martin
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

"""Serial protocol framing helpers and running-daemon safety guards for CONTROLLINO MEGA HIL tests."""

from __future__ import annotations

import shutil
import subprocess
from pathlib import Path

BAUD_RATE = 9600
FRAME_SIZE = 8
STARTUP_RESET_WAIT_SECS = 3.0
DEFAULT_PID_FILE = Path("/var/local/aquarium-ctrl.pid")

CMD_SET_RELAY = ord("S")
CMD_UNSET_RELAY = ord("U")
CMD_PULSE_RELAY = ord("P")
CMD_GET_STATUS = ord("G")
CMD_HEARTBEAT = ord("H")
CMD_SET_DIGITAL_IO = ord("D")
CMD_UNSET_DIGITAL_IO = ord("J")

ANS_CHECKSUMS_INVALID = ord("C")
ANS_ERROR = ord("E")

# Safe default states defined in AquariumControllino.ino (initPins):
# R0..R9 = LOW, R10..R14 = HIGH, R15 = LOW
# Bitmap encoding in getCharFromStateArray() is MSB-first per 8-relay group:
#   R0..R7  = 0b00000000 = 0x00
#   R8..R15 = 0b00111110 = 0x3E
SAFE_DEFAULT_BITMAP = (0x00, 0x3E)

# Relays guarded by the autonomous 1-minute unsafe-state runtime cutoff
RELAY_REFILL_PUMP = 4
RELAY_FEEDER = 6


def relay_is_high(bitmap: tuple[int, int], relay_id: int) -> bool:
    """Return True if relay_id (0..15) is HIGH in a ('G' response) 2-byte bitmap."""
    if not 0 <= relay_id <= 15:
        raise ValueError(f"relay_id must be in 0..15, got {relay_id}")
    byte_val = bitmap[0] if relay_id < 8 else bitmap[1]
    bit_pos = 7 - (relay_id % 8)
    return bool(byte_val & (1 << bit_pos))


def build_frame(
    cmd: int,
    byte1: int = 0,
    byte2: int = 0,
    byte4: int = 0,
    byte5: int = 0,
    byte6: int = ord("0"),
) -> bytes:
    """Build a checksum-valid 8-byte Controllino serial protocol frame."""
    b0 = cmd & 0xFF
    b1 = byte1 & 0xFF
    b2 = byte2 & 0xFF
    b3 = b0 ^ b1 ^ b2
    b4 = byte4 & 0xFF
    b5 = byte5 & 0xFF
    b6 = byte6 & 0xFF
    b7 = b4 ^ b5 ^ b6
    return bytes((b0, b1, b2, b3, b4, b5, b6, b7))


def verify_checksums(frame: bytes) -> bool:
    """Verify both XOR checksums ([3] and [7]) of an 8-byte Controllino frame."""
    if len(frame) != FRAME_SIZE:
        return False
    return ((frame[0] ^ frame[1] ^ frame[2]) == frame[3]) and (
        (frame[4] ^ frame[5] ^ frame[6]) == frame[7]
    )


def corrupt_first_checksum(frame: bytes) -> bytes:
    """Return a copy of an 8-byte frame with checksum byte [3] corrupted."""
    if len(frame) != FRAME_SIZE:
        raise ValueError(f"Expected {FRAME_SIZE}-byte frame, got {len(frame)} bytes")
    buf = bytearray(frame)
    buf[3] ^= 0xFF
    return bytes(buf)


def corrupt_second_checksum(frame: bytes) -> bytes:
    """Return a copy of an 8-byte frame with checksum byte [7] corrupted."""
    if len(frame) != FRAME_SIZE:
        raise ValueError(f"Expected {FRAME_SIZE}-byte frame, got {len(frame)} bytes")
    buf = bytearray(frame)
    buf[7] ^= 0xFF
    return bytes(buf)


def assert_safe_serial_port(port: str | None) -> str:
    """Validate that an explicit, safe serial port was supplied."""
    if not port or not port.strip():
        raise RuntimeError(
            "No serial port specified. Pass --port=<device> (e.g. --port=/dev/ttyACM0 "
            "or --port=/dev/cu.usbmodem12401) or set CONTROLLINO_PORT."
        )
    cleaned = port.strip()
    if "debug-console" in cleaned:
        raise RuntimeError(
            f"Refusing to open macOS kernel debug console ({cleaned}). "
            "Select the Controllino USB modem port (e.g. /dev/cu.usbmodem...)."
        )
    return cleaned


def assert_aquarium_control_not_running(pid_file: Path = DEFAULT_PID_FILE) -> None:
    """Abort if an aquarium_control daemon instance appears to be active.

    Opening the Controllino USB serial port toggles DTR and resets the AVR
    microcontroller, which would disrupt a running aquarium_control daemon and
    re-initialize all relays. Three lightweight checks are performed:

    1. PID lock file (``/var/local/aquarium-ctrl.pid``): must not exist or must
       contain ``0``.
    2. Process table check via ``pgrep -x aquarium_control`` (if ``pgrep`` is
       installed).
    3. systemd service status via ``systemctl is-active --quiet
       aquarium_control.service`` (on Linux when ``systemctl`` is installed).
    """
    if pid_file.exists():
        try:
            content = pid_file.read_text(encoding="utf-8").strip()
        except OSError as exc:
            raise RuntimeError(
                f"Cannot read PID lock file {pid_file}: {exc}. "
                "Stop aquarium_control.service before running Controllino HIL tests."
            ) from exc
        if content != "0":
            raise RuntimeError(
                f"Refusing to run Controllino HIL tests: PID lock file {pid_file} "
                f"contains {content!r} (expected '0'). Stop aquarium_control first "
                "(e.g. `sudo systemctl stop aquarium_control.service`)."
            )

    pgrep_bin = shutil.which("pgrep")
    if pgrep_bin:
        proc = subprocess.run(
            [pgrep_bin, "-x", "aquarium_control"],
            capture_output=True,
            text=True,
            check=False,
        )
        if proc.returncode == 0:
            pids = ", ".join(proc.stdout.split())
            raise RuntimeError(
                f"Refusing to run Controllino HIL tests: aquarium_control process "
                f"is running (PID: {pids}). Stop it first "
                "(e.g. `sudo systemctl stop aquarium_control.service`)."
            )

    systemctl_bin = shutil.which("systemctl")
    if systemctl_bin:
        svc = subprocess.run(
            [systemctl_bin, "is-active", "--quiet", "aquarium_control.service"],
            capture_output=True,
            text=True,
            check=False,
        )
        if svc.returncode == 0:
            raise RuntimeError(
                "Refusing to run Controllino HIL tests: aquarium_control.service "
                "is active in systemd. Stop it first with "
                "`sudo systemctl stop aquarium_control.service`."
            )
