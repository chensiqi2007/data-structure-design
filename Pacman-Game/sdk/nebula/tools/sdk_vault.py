#!/usr/bin/env python3
"""
NebulaSparkEngine SDK 加密封包与解包工具
使用随机 16 字节 Salt + SHA-256 CTR 密钥流加密 + SHA-256 完整性校验头。
"""
import argparse
import hashlib
import hmac
import os
import secrets
import struct
import sys

MAGIC = b"NSEV1\x00\x00\x00"
DEFAULT_KEY = "NebulaSpark-ClosedSDK-2026"


def derive_keystream(key_bytes: bytes, salt: bytes, length: int) -> bytes:
    out = bytearray()
    counter = 0
    while len(out) < length:
        block = hashlib.sha256(key_bytes + salt + struct.pack("<I", counter)).digest()
        out.extend(block)
        counter += 1
    return bytes(out[:length])


def xor_bytes(data: bytes, stream: bytes) -> bytes:
    return bytes(a ^ b for a, b in zip(data, stream))


def seal_file(src_path: str, dst_path: str, key: str) -> None:
    with open(src_path, "rb") as f:
        plaintext = f.read()
    salt = secrets.token_bytes(16)
    key_bytes = key.encode("utf-8")
    enc_key = hashlib.sha256(b"ENC:" + key_bytes).digest()
    mac_key = hashlib.sha256(b"MAC:" + key_bytes).digest()

    keystream = derive_keystream(enc_key, salt, len(plaintext))
    ciphertext = xor_bytes(plaintext, keystream)
    header = MAGIC + salt + struct.pack("<Q", len(plaintext))
    tag = hmac.new(mac_key, header + ciphertext, hashlib.sha256).digest()

    os.makedirs(os.path.dirname(os.path.abspath(dst_path)), exist_ok=True)
    with open(dst_path, "wb") as f:
        f.write(header + tag + ciphertext)
    print(f"[SEAL] {src_path} -> {dst_path} ({len(ciphertext)} bytes)")


def unseal_file(src_path: str, dst_path: str, key: str) -> None:
    with open(src_path, "rb") as f:
        blob = f.read()
    min_len = len(MAGIC) + 16 + 8 + 32
    if len(blob) < min_len or blob[: len(MAGIC)] != MAGIC:
        raise ValueError(f"Invalid SDK vault format: {src_path}")

    pos = len(MAGIC)
    salt = blob[pos : pos + 16]
    pos += 16
    (orig_len,) = struct.unpack("<Q", blob[pos : pos + 8])
    pos += 8
    tag = blob[pos : pos + 32]
    pos += 32
    ciphertext = blob[pos:]
    if len(ciphertext) != orig_len:
        raise ValueError("Corrupted SDK vault payload length")

    key_bytes = key.encode("utf-8")
    enc_key = hashlib.sha256(b"ENC:" + key_bytes).digest()
    mac_key = hashlib.sha256(b"MAC:" + key_bytes).digest()

    header = blob[: len(MAGIC) + 16 + 8]
    expected_tag = hmac.new(mac_key, header + ciphertext, hashlib.sha256).digest()
    if not hmac.compare_digest(tag, expected_tag):
        raise ValueError("SDK vault HMAC verification failed (wrong key or tampered file)")

    keystream = derive_keystream(enc_key, salt, orig_len)
    plaintext = xor_bytes(ciphertext, keystream)

    os.makedirs(os.path.dirname(os.path.abspath(dst_path)), exist_ok=True)
    with open(dst_path, "wb") as f:
        f.write(plaintext)
    print(f"[UNSEAL] {src_path} -> {dst_path} ({len(plaintext)} bytes)")


def main() -> int:
    parser = argparse.ArgumentParser(description="Nebula SDK Vault")
    parser.add_argument("action", choices=["seal", "unseal"])
    parser.add_argument("src")
    parser.add_argument("dst")
    parser.add_argument("--key", default=os.environ.get("NSE_SDK_KEY", DEFAULT_KEY))
    args = parser.parse_args()

    if args.action == "seal":
        seal_file(args.src, args.dst, args.key)
    else:
        unseal_file(args.src, args.dst, args.key)
    return 0


if __name__ == "__main__":
    sys.exit(main())
