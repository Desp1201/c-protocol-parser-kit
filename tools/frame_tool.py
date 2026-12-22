#!/usr/bin/env python3
"""Reference CLI tool for generating and verifying wire frames for c-protocol-parser-kit.

Wire format:
    [SOF0=0xAA][SOF1=0x55][LEN][CMD][PAYLOAD (LEN bytes)][CRC16_HI][CRC16_LO]

CRC-16/CCITT-FALSE (poly=0x1021, init=0xFFFF) over [LEN, CMD, PAYLOAD...], big-endian.
"""

from __future__ import annotations

import argparse
import sys
from dataclasses import dataclass

SOF0 = 0xAA
SOF1 = 0x55
MAX_PAYLOAD_LEN = 240


def crc16_ccitt(data: bytes, init: int = 0xFFFF) -> int:
    crc = init
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def encode_frame(cmd: int, payload: bytes) -> bytes:
    if not (0 <= cmd <= 0xFF):
        raise ValueError(f"cmd out of range: {cmd}")
    if len(payload) > MAX_PAYLOAD_LEN:
        raise ValueError(f"payload too large: {len(payload)} > {MAX_PAYLOAD_LEN}")
    body = bytes([len(payload), cmd]) + payload
    crc = crc16_ccitt(body)
    return bytes([SOF0, SOF1]) + body + crc.to_bytes(2, "big")


@dataclass
class DecodedFrame:
    cmd: int
    payload: bytes


def decode_stream(stream: bytes) -> tuple[list[DecodedFrame], dict[str, int]]:
    state = "WAIT_SOF0"
    expected_len = 0
    cmd = 0
    payload = bytearray()
    rx_crc_hi = 0
    running_crc = 0xFFFF

    frames: list[DecodedFrame] = []
    stats = {"frames_ok": 0, "err_crc": 0, "err_length": 0, "bytes_dropped": 0}

    for byte in stream:
        if state == "WAIT_SOF0":
            if byte == SOF0:
                state = "WAIT_SOF1"
            else:
                stats["bytes_dropped"] += 1
        elif state == "WAIT_SOF1":
            if byte == SOF1:
                state = "WAIT_LEN"
            elif byte == SOF0:
                stats["bytes_dropped"] += 1
            else:
                stats["bytes_dropped"] += 2
                state = "WAIT_SOF0"
        elif state == "WAIT_LEN":
            if byte > MAX_PAYLOAD_LEN:
                stats["err_length"] += 1
                stats["bytes_dropped"] += 3
                state = "WAIT_SOF0"
            else:
                expected_len = byte
                payload = bytearray()
                running_crc = crc16_ccitt(bytes([byte]))
                state = "WAIT_CMD"
        elif state == "WAIT_CMD":
            cmd = byte
            running_crc = crc16_ccitt(bytes([byte]), running_crc)
            state = "WAIT_CRC_HI" if expected_len == 0 else "WAIT_PAYLOAD"
        elif state == "WAIT_PAYLOAD":
            payload.append(byte)
            running_crc = crc16_ccitt(bytes([byte]), running_crc)
            if len(payload) >= expected_len:
                state = "WAIT_CRC_HI"
        elif state == "WAIT_CRC_HI":
            rx_crc_hi = byte
            state = "WAIT_CRC_LO"
        elif state == "WAIT_CRC_LO":
            rx_crc = (rx_crc_hi << 8) | byte
            if rx_crc == running_crc:
                stats["frames_ok"] += 1
                frames.append(DecodedFrame(cmd=cmd, payload=bytes(payload)))
            else:
                stats["err_crc"] += 1
            state = "WAIT_SOF0"

    return frames, stats


def run_self_test() -> int:
    assert crc16_ccitt(b"123456789") == 0x29B1, "CRC-16/CCITT-FALSE check value mismatch"

    f1 = encode_frame(0x10, bytes.fromhex("deadbeef"))
    f2 = encode_frame(0x01, b"")
    bad = bytearray(f1)
    bad[-1] ^= 0x01

    stream = bytes([0x00, 0xAA, 0x13, 0xAA]) + f1 + bytes(bad) + f2
    frames, stats = decode_stream(stream)

    assert len(frames) == 2
    assert frames[0] == DecodedFrame(cmd=0x10, payload=bytes.fromhex("deadbeef"))
    assert frames[1] == DecodedFrame(cmd=0x01, payload=b"")
    assert stats == {"frames_ok": 2, "err_crc": 1, "err_length": 0, "bytes_dropped": 4}

    print("frame_tool.py self-test: PASS")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Encode/decode frames for c-protocol-parser-kit")
    sub = parser.add_subparsers(dest="command", required=True)

    p_enc = sub.add_parser("encode", help="Encode a frame to hex")
    p_enc.add_argument("--cmd", required=True, help="Command byte (e.g. 0x10 or 16)")
    p_enc.add_argument("--payload", default="", help="Hex payload bytes (e.g. deadbeef)")

    p_dec = sub.add_parser("decode", help="Decode one or more frames from a hex stream")
    p_dec.add_argument("--hex", required=True, dest="hex_data", help="Hex byte stream")

    sub.add_parser("self-test", help="Run built-in reference vector checks")

    args = parser.parse_args()

    if args.command == "self-test":
        return run_self_test()

    if args.command == "encode":
        cmd = int(args.cmd, 0)
        payload = bytes.fromhex(args.payload.replace(" ", ""))
        wire = encode_frame(cmd, payload)
        print(wire.hex(" ").upper())
        return 0

    if args.command == "decode":
        raw = bytes.fromhex(args.hex_data.replace(" ", ""))
        frames, stats = decode_stream(raw)
        for idx, frame in enumerate(frames):
            print(f"[{idx}] CMD=0x{frame.cmd:02X} LEN={len(frame.payload)} PAYLOAD={frame.payload.hex(' ').upper()}")
        print(f"STATS: {stats}")
        return 0

    return 1


if __name__ == "__main__":
    sys.exit(main())
