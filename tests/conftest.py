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

"""Pytest fixtures and CLI options for CONTROLLINO MEGA serial protocol HIL tests."""

from __future__ import annotations

import os
import time
from pathlib import Path

import pytest

from controllino_protocol import (
    BAUD_RATE,
    CMD_GET_STATUS,
    CMD_HEARTBEAT,
    CMD_SET_RELAY,
    CMD_UNSET_RELAY,
    DEFAULT_PID_FILE,
    FRAME_SIZE,
    STARTUP_RESET_WAIT_SECS,
    assert_aquarium_control_not_running,
    assert_safe_serial_port,
    build_frame,
    verify_checksums,
)


def pytest_addoption(parser: pytest.Parser) -> None:
    parser.addoption(
        "--port",
        action="store",
        default=os.environ.get("CONTROLLINO_PORT", ""),
        help="Serial port connected to CONTROLLINO MEGA (or set CONTROLLINO_PORT).",
    )
    parser.addoption(
        "--baud",
        action="store",
        type=int,
        default=BAUD_RATE,
        help=f"Serial baud rate (default: {BAUD_RATE}).",
    )
    parser.addoption(
        "--timeout",
        action="store",
        type=float,
        default=2.0,
        help="Serial read timeout in seconds (default: 2.0).",
    )
    parser.addoption(
        "--reset-wait",
        action="store",
        type=float,
        default=STARTUP_RESET_WAIT_SECS,
        help=(
            "Seconds to wait after opening the serial port for AVR DTR reset "
            f"and staggered 16-relay initPins() (default: {STARTUP_RESET_WAIT_SECS})."
        ),
    )
    parser.addoption(
        "--pid-file",
        action="store",
        default=str(DEFAULT_PID_FILE),
        help=f"Path to aquarium_control PID lock file (default: {DEFAULT_PID_FILE}).",
    )
    parser.addoption(
        "--allow-actuation",
        action="store_true",
        default=False,
        help=(
            "Opt-in flag enabling HIL tests that actively switch physical relays "
            "(ONLY use when live pumps, feeder, and heater are physically disconnected)."
        ),
    )
    parser.addoption(
        "--unsafe-timeout-max",
        action="store",
        type=float,
        default=85.0,
        help=(
            "Maximum seconds to wait for the 1-minute unsafe-state cutoff on R4/R6 "
            "(default: 85.0)."
        ),
    )
    parser.addoption(
        "--heartbeat-hold",
        action="store",
        type=float,
        default=195.0,
        help=(
            "Seconds to hold non-default relays alive using periodic 'H' heartbeats "
            "during the silence watchdog test (default: 195.0, > 3 minutes)."
        ),
    )
    parser.addoption(
        "--silence-wait",
        action="store",
        type=float,
        default=205.0,
        help=(
            "Seconds of complete serial silence to wait for the 3-minute silence "
            "watchdog fallback + initPins() stagger (default: 205.0)."
        ),
    )


def pytest_collection_modifyitems(
    config: pytest.Config, items: list[pytest.Item]
) -> None:
    if config.getoption("--allow-actuation"):
        return
    skip_actuation = pytest.mark.skip(
        reason=(
            "Requires --allow-actuation (run ONLY with live pumps, feeder, and heater "
            "physically disconnected from the CONTROLLINO MEGA)."
        )
    )
    for item in items:
        if "actuation" in item.keywords:
            item.add_marker(skip_actuation)


class ControllinoLink:
    """Thin wrapper around a pyserial connection speaking the 8-byte Controllino protocol."""

    def __init__(self, ser) -> None:
        self._ser = ser

    def exchange(self, frame: bytes) -> bytes:
        """Send an 8-byte frame and read back the 8-byte response."""
        if len(frame) != FRAME_SIZE:
            raise ValueError(f"Expected {FRAME_SIZE}-byte frame, got {len(frame)} bytes")
        self._ser.reset_input_buffer()
        written = self._ser.write(frame)
        self._ser.flush()
        assert written == FRAME_SIZE, f"Short write: {written}/{FRAME_SIZE} bytes"
        response = self._ser.read(FRAME_SIZE)
        assert len(response) == FRAME_SIZE, (
            f"Timed out waiting for {FRAME_SIZE}-byte response from Controllino "
            f"(received {len(response)} bytes: {response!r})"
        )
        return response

    def send_heartbeat(self) -> None:
        """Send a one-way keep-alive heartbeat ('H'); firmware transmits no reply."""
        frame = build_frame(CMD_HEARTBEAT)
        written = self._ser.write(frame)
        self._ser.flush()
        assert written == FRAME_SIZE, f"Short heartbeat write: {written}/{FRAME_SIZE} bytes"

    def set_relay(self, relay_id: int) -> bytes:
        """Energize relay_id (0..15) via 'S' and verify the echoed 8-byte frame."""
        req = build_frame(CMD_SET_RELAY, byte1=relay_id)
        resp = self.exchange(req)
        assert resp == req, f"Unexpected 'S' echo for R{relay_id}: expected {req!r}, got {resp!r}"
        return resp

    def unset_relay(self, relay_id: int) -> bytes:
        """De-energize relay_id (0..15) via 'U' and verify the echoed 8-byte frame."""
        req = build_frame(CMD_UNSET_RELAY, byte1=relay_id)
        resp = self.exchange(req)
        assert resp == req, f"Unexpected 'U' echo for R{relay_id}: expected {req!r}, got {resp!r}"
        return resp

    def query_relay_bitmap(self) -> tuple[int, int]:
        """Query the 16-relay status bitmap ('G') and return (R0..R7, R8..R15)."""
        req = build_frame(CMD_GET_STATUS)
        resp = self.exchange(req)
        assert resp[0] == CMD_GET_STATUS, f"Expected 'G' status response, got {resp!r}"
        assert verify_checksums(resp), f"Invalid checksums in 'G' response: {resp!r}"
        return resp[4], resp[5]


@pytest.fixture(scope="session")
def controllino(request: pytest.FixtureRequest) -> ControllinoLink:
    """Provide a live serial link to CONTROLLINO MEGA after verifying aquarium_control is stopped."""
    pid_file = Path(request.config.getoption("--pid-file"))
    try:
        assert_aquarium_control_not_running(pid_file=pid_file)
        port = assert_safe_serial_port(request.config.getoption("--port"))
    except RuntimeError as exc:
        pytest.exit(str(exc), returncode=2)

    try:
        import serial  # type: ignore[import-untyped]
    except ImportError as exc:
        pytest.exit(
            f"pyserial is required for HIL tests ({exc}). "
            "Install dependencies with `pip install -r tests/requirements.txt`.",
            returncode=2,
        )

    baud = request.config.getoption("--baud")
    timeout = request.config.getoption("--timeout")
    reset_wait = request.config.getoption("--reset-wait")

    ser = serial.Serial(port=port, baudrate=baud, timeout=timeout, write_timeout=timeout)
    try:
        # Opening USB serial asserts DTR and resets the AVR; wait for bootloader + initPins()
        time.sleep(reset_wait)
        ser.reset_input_buffer()
        ser.reset_output_buffer()
        yield ControllinoLink(ser)
    finally:
        ser.close()
