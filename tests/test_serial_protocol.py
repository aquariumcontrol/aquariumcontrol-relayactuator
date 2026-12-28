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

"""Hardware-in-the-loop (HIL) serial protocol tests for CONTROLLINO MEGA firmware.

Run against a connected CONTROLLINO MEGA with ``aquarium_control`` stopped:

    pytest --port=/dev/ttyACM0 tests/test_serial_protocol.py
    # or on macOS:
    pytest --port=/dev/cu.usbmodem12401 tests/test_serial_protocol.py
"""

from __future__ import annotations

import pytest

from controllino_protocol import (
    ANS_CHECKSUMS_INVALID,
    ANS_ERROR,
    CMD_SET_RELAY,
    build_frame,
    corrupt_first_checksum,
    corrupt_second_checksum,
    verify_checksums,
)


# [itest->SW_REQ__relayactuator__serial_frame_validation]
@pytest.mark.hil
def test_serial_frame_checksum_validation(controllino) -> None:
    """Corrupted XOR checksum bytes ([3] or [7]) are rejected with 'C' and leave relays unchanged."""
    before_bitmap = controllino.query_relay_bitmap()

    valid_set_r0 = build_frame(CMD_SET_RELAY, byte1=0)

    # 1. Corrupt first-half XOR checksum (byte [3])
    resp_bad_cs1 = controllino.exchange(corrupt_first_checksum(valid_set_r0))
    assert resp_bad_cs1[0] == ANS_CHECKSUMS_INVALID, (
        f"Expected 'C' ({ANS_CHECKSUMS_INVALID:#x}) for corrupted checksum [3], "
        f"got {resp_bad_cs1!r}"
    )
    assert verify_checksums(resp_bad_cs1), (
        f"Controllino error response has invalid checksums: {resp_bad_cs1!r}"
    )
    assert controllino.query_relay_bitmap() == before_bitmap, (
        "Relay state changed after rejecting frame with corrupted checksum [3]"
    )

    # 2. Corrupt second-half XOR checksum (byte [7])
    resp_bad_cs2 = controllino.exchange(corrupt_second_checksum(valid_set_r0))
    assert resp_bad_cs2[0] == ANS_CHECKSUMS_INVALID, (
        f"Expected 'C' ({ANS_CHECKSUMS_INVALID:#x}) for corrupted checksum [7], "
        f"got {resp_bad_cs2!r}"
    )
    assert verify_checksums(resp_bad_cs2), (
        f"Controllino error response has invalid checksums: {resp_bad_cs2!r}"
    )
    assert controllino.query_relay_bitmap() == before_bitmap, (
        "Relay state changed after rejecting frame with corrupted checksum [7]"
    )


# [itest->SW_REQ__relayactuator__unknown_command_error]
@pytest.mark.hil
def test_unknown_command_rejected(controllino) -> None:
    """A checksum-valid frame with an undefined command byte returns 'E' and leaves relays unchanged."""
    before_bitmap = controllino.query_relay_bitmap()

    unknown_cmd_frame = build_frame(ord("X"), byte1=0)
    assert verify_checksums(unknown_cmd_frame)

    resp = controllino.exchange(unknown_cmd_frame)
    assert resp[0] == ANS_ERROR, (
        f"Expected 'E' ({ANS_ERROR:#x}) for unknown command 'X', got {resp!r}"
    )
    assert verify_checksums(resp), (
        f"Controllino 'E' response has invalid checksums: {resp!r}"
    )
    assert controllino.query_relay_bitmap() == before_bitmap, (
        "Relay state changed after rejecting unknown command 'X'"
    )
