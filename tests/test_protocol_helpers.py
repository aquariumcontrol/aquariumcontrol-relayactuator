"""Hardware-free self-tests for Controllino protocol helpers and running-daemon safety guards."""

from __future__ import annotations

import subprocess
from pathlib import Path

import pytest

from controllino_protocol import (
    CMD_GET_STATUS,
    CMD_SET_RELAY,
    FRAME_SIZE,
    SAFE_DEFAULT_BITMAP,
    assert_aquarium_control_not_running,
    assert_safe_serial_port,
    build_frame,
    corrupt_first_checksum,
    corrupt_second_checksum,
    relay_is_high,
    verify_checksums,
)


def test_safe_default_bitmap_decoding() -> None:
    for r in range(16):
        expected_high = 10 <= r <= 14
        assert relay_is_high(SAFE_DEFAULT_BITMAP, r) is expected_high
    # R4 = bit 3 of byte 0 (0x08), R6 = bit 1 of byte 0 (0x02)
    assert relay_is_high((0x0A, 0x3E), 4) is True
    assert relay_is_high((0x0A, 0x3E), 6) is True
    assert relay_is_high((0x0A, 0x3E), 0) is False
    with pytest.raises(ValueError):
        relay_is_high(SAFE_DEFAULT_BITMAP, 16)


def test_build_and_verify_frame() -> None:
    frame = build_frame(CMD_SET_RELAY, byte1=4, byte2=0, byte4=0x01, byte5=0xF4, byte6=ord("0"))
    assert len(frame) == FRAME_SIZE
    assert verify_checksums(frame)
    assert not verify_checksums(corrupt_first_checksum(frame))
    assert not verify_checksums(corrupt_second_checksum(frame))
    assert not verify_checksums(b"short")


def test_status_frame_checksums() -> None:
    frame = build_frame(CMD_GET_STATUS)
    assert frame[0] == ord("G")
    assert frame[3] == ord("G")
    assert frame[7] == ord("0")
    assert verify_checksums(frame)


def test_safe_serial_port_validation() -> None:
    assert assert_safe_serial_port("/dev/ttyACM0") == "/dev/ttyACM0"
    assert assert_safe_serial_port(" /dev/cu.usbmodem12201 ") == "/dev/cu.usbmodem12201"
    with pytest.raises(RuntimeError, match="No serial port specified"):
        assert_safe_serial_port("")
    with pytest.raises(RuntimeError, match="debug console"):
        assert_safe_serial_port("/dev/cu.debug-console")


def _fake_completed(returncode: int, stdout: str = "") -> subprocess.CompletedProcess[str]:
    return subprocess.CompletedProcess(args=[], returncode=returncode, stdout=stdout, stderr="")


def test_safety_guard_passes_when_stopped(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    pid_file = tmp_path / "aquarium-ctrl.pid"
    pid_file.write_text("0\n", encoding="utf-8")
    monkeypatch.setattr("controllino_protocol.shutil.which", lambda _: "/usr/bin/fake")
    monkeypatch.setattr(
        "controllino_protocol.subprocess.run",
        lambda *args, **kwargs: _fake_completed(1),
    )
    assert_aquarium_control_not_running(pid_file=pid_file)


def test_safety_guard_blocks_on_active_pid_file(tmp_path: Path) -> None:
    pid_file = tmp_path / "aquarium-ctrl.pid"
    pid_file.write_text("4242\n", encoding="utf-8")
    with pytest.raises(RuntimeError, match="PID lock file"):
        assert_aquarium_control_not_running(pid_file=pid_file)


def test_safety_guard_blocks_on_empty_pid_file(tmp_path: Path) -> None:
    pid_file = tmp_path / "aquarium-ctrl.pid"
    pid_file.write_text("", encoding="utf-8")
    with pytest.raises(RuntimeError, match="PID lock file"):
        assert_aquarium_control_not_running(pid_file=pid_file)


def test_safety_guard_blocks_on_pgrep_hit(tmp_path: Path, monkeypatch: pytest.MonkeyPatch) -> None:
    pid_file = tmp_path / "nonexistent.pid"
    monkeypatch.setattr(
        "controllino_protocol.shutil.which",
        lambda name: "/usr/bin/pgrep" if name == "pgrep" else None,
    )
    monkeypatch.setattr(
        "controllino_protocol.subprocess.run",
        lambda *args, **kwargs: _fake_completed(0, stdout="9876\n"),
    )
    with pytest.raises(RuntimeError, match="9876"):
        assert_aquarium_control_not_running(pid_file=pid_file)


def test_safety_guard_blocks_on_systemd_active(
    tmp_path: Path, monkeypatch: pytest.MonkeyPatch
) -> None:
    pid_file = tmp_path / "nonexistent.pid"
    monkeypatch.setattr(
        "controllino_protocol.shutil.which",
        lambda name: "/bin/systemctl" if name == "systemctl" else None,
    )
    monkeypatch.setattr(
        "controllino_protocol.subprocess.run",
        lambda *args, **kwargs: _fake_completed(0),
    )
    with pytest.raises(RuntimeError, match="aquarium_control.service"):
        assert_aquarium_control_not_running(pid_file=pid_file)
