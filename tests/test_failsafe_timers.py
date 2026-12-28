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

"""Hardware-in-the-loop (HIL) autonomous failsafe timer tests for CONTROLLINO MEGA.

WARNING: These tests actively energize physical relays (R0, R4, R6) and toggle R10.
Run ONLY on a test bench with live aquarium pumps, feeder, and heater physically
disconnected, and with ``aquarium_control`` stopped:

    pytest --port=/dev/ttyACM0 --allow-actuation tests/test_failsafe_timers.py
    # or on macOS:
    pytest --port=/dev/cu.usbmodem12401 --allow-actuation tests/test_failsafe_timers.py

Expected duration:
  * ``test_unsafe_state_timeout``: ~1–1.5 minutes
  * ``test_silence_watchdog``:     ~6.5–7 minutes (3 min heartbeat hold + 3 min silence)
"""

from __future__ import annotations

import time

import pytest

from controllino_protocol import (
    RELAY_FEEDER,
    RELAY_REFILL_PUMP,
    SAFE_DEFAULT_BITMAP,
    relay_is_high,
)


# [itest->SW_REQ__relayactuator__unsafe_state_timeout]
@pytest.mark.hil
@pytest.mark.actuation
@pytest.mark.slow
def test_unsafe_state_timeout(controllino, request: pytest.FixtureRequest) -> None:
    """R4 (refill pump) and R6 (feeder) autonomously return to LOW after ~1 min despite heartbeats."""
    max_wait = request.config.getoption("--unsafe-timeout-max")
    min_active_check_secs = 40.0

    try:
        controllino.set_relay(RELAY_REFILL_PUMP)
        controllino.set_relay(RELAY_FEEDER)
        start = time.monotonic()

        bitmap = controllino.query_relay_bitmap()
        assert relay_is_high(bitmap, RELAY_REFILL_PUMP), "Expected R4 (refill pump) HIGH after 'S'"
        assert relay_is_high(bitmap, RELAY_FEEDER), "Expected R6 (feeder) HIGH after 'S'"

        # Keep the 3-minute silence watchdog satisfied with periodic 'H' heartbeats.
        # Verify both relays remain HIGH before the 1-minute cutoff (at 40 s), then
        # verify both autonomously drop to LOW before max_wait (default 85 s).
        checked_midway = False
        cutoff_observed_at: float | None = None

        while True:
            elapsed = time.monotonic() - start
            if elapsed > max_wait:
                break

            time.sleep(5.0)
            controllino.send_heartbeat()
            elapsed = time.monotonic() - start
            bitmap = controllino.query_relay_bitmap()
            r4_high = relay_is_high(bitmap, RELAY_REFILL_PUMP)
            r6_high = relay_is_high(bitmap, RELAY_FEEDER)

            if not checked_midway and elapsed >= min_active_check_secs:
                checked_midway = True
                assert r4_high, f"R4 dropped prematurely at {elapsed:.1f}s (< 60s)"
                assert r6_high, f"R6 dropped prematurely at {elapsed:.1f}s (< 60s)"

            if not r4_high and not r6_high:
                cutoff_observed_at = elapsed
                break

        assert cutoff_observed_at is not None, (
            f"R4/R6 did not return to safe default LOW within {max_wait:.1f}s "
            f"(last bitmap: {bitmap!r})"
        )
        assert cutoff_observed_at >= 50.0, (
            f"Unsafe-state cutoff fired too early at {cutoff_observed_at:.1f}s (expected ~60s)"
        )
    finally:
        # Ensure guarded relays are explicitly returned to LOW if the test aborted early
        try:
            controllino.unset_relay(RELAY_REFILL_PUMP)
            controllino.unset_relay(RELAY_FEEDER)
        except Exception:
            pass


# [itest->SW_REQ__relayactuator__silence_watchdog]
@pytest.mark.hil
@pytest.mark.actuation
@pytest.mark.slow
def test_silence_watchdog(controllino, request: pytest.FixtureRequest) -> None:
    """Periodic 'H' heartbeats hold non-default relays >3 min; ~3 min silence restores safe defaults."""
    heartbeat_hold = request.config.getoption("--heartbeat-hold")
    silence_wait = request.config.getoption("--silence-wait")
    heartbeat_interval = 15.0

    # Use R0 (safe default LOW) and R10 (safe default HIGH) — neither is subject to
    # the 1-minute unsafe-state guard, so only the 3-minute silence watchdog can revert them.
    test_relay_def_low = 0
    test_relay_def_high = 10

    try:
        controllino.set_relay(test_relay_def_low)
        controllino.unset_relay(test_relay_def_high)

        bitmap = controllino.query_relay_bitmap()
        assert relay_is_high(bitmap, test_relay_def_low), "Expected R0 HIGH after 'S'"
        assert not relay_is_high(bitmap, test_relay_def_high), "Expected R10 LOW after 'U'"

        # Phase 1: Send ONLY one-way 'H' heartbeats for >3 minutes and confirm non-default
        # relays stay in their commanded states (proving 'H' resets silenceCounter).
        hold_deadline = time.monotonic() + heartbeat_hold
        while time.monotonic() < hold_deadline:
            remaining = hold_deadline - time.monotonic()
            time.sleep(min(heartbeat_interval, max(0.0, remaining)))
            controllino.send_heartbeat()

        bitmap_after_hold = controllino.query_relay_bitmap()
        assert relay_is_high(bitmap_after_hold, test_relay_def_low), (
            f"R0 reverted during {heartbeat_hold:.0f}s heartbeat hold "
            f"(bitmap: {bitmap_after_hold!r})"
        )
        assert not relay_is_high(bitmap_after_hold, test_relay_def_high), (
            f"R10 reverted during {heartbeat_hold:.0f}s heartbeat hold "
            f"(bitmap: {bitmap_after_hold!r})"
        )

        # Phase 2: Keep serial port open (avoiding DTR reset) and remain completely silent
        # for >3 minutes so silenceCounter exceeds silenceCounterMax and triggers initPins().
        time.sleep(silence_wait)

        bitmap_after_silence = controllino.query_relay_bitmap()
        assert bitmap_after_silence == SAFE_DEFAULT_BITMAP, (
            f"Expected safe default bitmap {SAFE_DEFAULT_BITMAP!r} after "
            f"{silence_wait:.0f}s silence, got {bitmap_after_silence!r}"
        )
    finally:
        # Best-effort restoration to safe defaults if test failed or was interrupted
        try:
            controllino.unset_relay(test_relay_def_low)
            controllino.set_relay(test_relay_def_high)
        except Exception:
            pass
