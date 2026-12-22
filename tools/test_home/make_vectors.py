#!/usr/bin/env python3
"""Generuje vectors.h: wzorcowe pakiety z bibliotek referencyjnych (tinytuya, greeclimate, python-miio, zeroconf).

Klucze i identyfikatory są zmyślone. Uruchamiać tylko przy zmianie zestawu:
  python3 -m venv v && v/bin/pip install tinytuya greeclimate python-miio zeroconf
  v/bin/python tools/test_home/make_vectors.py > tools/test_home/vectors.h
"""
import datetime
import hmac
import json
from hashlib import sha256

import tinytuya
from greeclimate.cipher import CipherV1, CipherV2
from miio.protocol import Message
from tinytuya.core import header as H
from tinytuya.core.crypto_helper import AESCipher
from tinytuya.core.message_helper import TuyaMessage, pack_message
from tinytuya.core.udp_helper import udpkey
from zeroconf import DNSOutgoing, DNSPointer, DNSText

KEY = b"0123456789abcdef"
NONCE = bytes(range(16, 32))
REMOTE = bytes(range(64, 80))
IV = b"ABCDEFGHIJKL"
TOKEN = bytes.fromhex("00112233445566778899aabbccddeeff")


def emit(name, data):
    if isinstance(data, str):
        data = data.encode()
    print(f"static const unsigned char {name}[] = {{" + ",".join(map(str, data)) + "};")


def dev55(cmd, body, key=None, ret=b"\0\0\0\0"):
    """Ramka 55AA wysłana przez urządzenie (z kodem wyniku)."""
    return pack_message(TuyaMessage(7, cmd, 0, ret + body, 0, True, H.PREFIX_55AA_VALUE, None), hmac_key=key)


def dev66(cmd, body, key, ret=b"\0\0\0\0"):
    return pack_message(TuyaMessage(7, cmd, None, ret + body, 0, True, H.PREFIX_6699_VALUE, IV), hmac_key=key)


def req(ver, cmd, body, key):
    """Ramka zapytania dokładnie taka, jaką wysyła tinytuya."""
    d = tinytuya.Device("devid", "127.0.0.1", key.decode("latin1"), version=ver)
    d.local_key = key
    d.seqno = 5
    data = d._encode_message(tinytuya.MessagePayload(cmd, body))
    return data


def main():
    print("// WYGENEROWANE przez make_vectors.py z bibliotek referencyjnych - nie edytować ręcznie.\n#pragma once")
    ecb = AESCipher(KEY)
    dps = b'{"dps":{"1":true,"9":0,"18":123,"19":455,"20":2310}}'
    hdr33 = b"3.3" + b"\0" * 12

    # --- Tuya 3.3 ---
    emit("T33_QUERY", req(3.3, 0x0A, b'{"gwId":"x"}', KEY))
    emit("T33_CONTROL", req(3.3, 0x0D, b'{"devId":"x"}', KEY))
    emit("T33_REPLY", dev55(0x0A, ecb.encrypt(dps, False)))
    emit("T33_PUSH", dev55(0x08, hdr33 + ecb.encrypt(dps, False)))
    emit("T33_PUSH_NORET", dev55(0x08, hdr33 + ecb.encrypt(dps, False), ret=b""))
    emit("T33_ACK", dev55(0x0D, b""))
    emit("T33_UNVALID", dev55(0x0A, ecb.encrypt(b"json obj data unvalid", False)))
    emit("T33_BADKEY", dev55(0x0A, AESCipher(b"fedcba9876543210").encrypt(dps, False)))

    # --- Tuya 3.4 / 3.5: uzgodnienie klucza po stronie urządzenia ---
    proof = hmac.new(KEY, NONCE, sha256).digest()
    emit("T34_START", req(3.4, 0x03, NONCE, KEY))
    emit("T34_RESP", dev55(0x04, ecb.encrypt(REMOTE + proof, False), KEY))
    xor = bytes(a ^ b for a, b in zip(NONCE, REMOTE))
    s34 = ecb.encrypt(xor, False, pad=False)
    s35 = ecb.encrypt(xor, use_base64=False, pad=False, iv=NONCE[:12])[12:28]
    fin = hmac.new(KEY, REMOTE, sha256).digest()
    emit("T34_SESSION", s34)
    emit("T35_SESSION", s35)
    emit("T3X_FINISH", fin)
    emit("T34_QUERY", req(3.4, 0x10, b"{}", s34))
    emit("T34_REPLY", dev55(0x10, AESCipher(s34).encrypt(dps, False), s34))
    data34 = b'{"protocol":4,"t":1700000000,"data":{"dps":{"1":false,"2":true}}}'
    emit("T34_PUSH", dev55(0x08, AESCipher(s34).encrypt(b"3.4" + b"\0" * 12 + data34, False), s34))
    emit("T35_RESP", dev66(0x04, REMOTE + proof, KEY))
    emit("T35_REPLY", dev66(0x10, dps, s35))
    emit("T35_PUSH", dev66(0x08, b"3.5" + b"\0" * 12 + data34, s35))
    emit("T35_QUERY", pack_message(TuyaMessage(5, 0x10, None, b"{}", 0, True, H.PREFIX_6699_VALUE, IV), hmac_key=s35))
    emit("T35_CONTROL", pack_message(TuyaMessage(5, 0x0D, None, b"3.5" + b"\0" * 12 + b'{"a":1}', 0, True,
                                                 H.PREFIX_6699_VALUE, IV), hmac_key=s35))

    # --- Tuya: rozgłoszenia ---
    bc = json.dumps({"ip": "192.168.1.50", "gwId": "bf0123456789abcdefgh", "active": 2, "ablilty": 0, "encrypt": True,
                     "productKey": "keyabc", "version": "3.3"}, separators=(",", ":")).encode()
    emit("T_UDP33", dev55(0x13, AESCipher(udpkey).encrypt(bc, False)))
    emit("T_UDP35", dev66(0x13, bc.replace(b'"3.3"', b'"3.5"'), udpkey))
    emit("T_DISCOVER", pack_message(TuyaMessage(0, 0x25, None, b'{"from":"app","ip":"192.168.1.9"}', 0, True,
                                                H.PREFIX_6699_VALUE, IV), hmac_key=udpkey))

    # --- Gree ---
    mac = "f4911e000001"
    scan = {"t": "dev", "cid": mac, "bc": "gree", "brand": "gree", "mac": mac, "mid": "10001", "name": "Salon", "ver": "V1.2.1"}
    st = {"t": "dat", "mac": mac, "r": 200, "cols": ["Pow", "Mod", "SetTem", "TemSen"], "dat": [1, 1, 24, 66]}
    p1, _ = CipherV1().encrypt(scan)
    emit("G_SCAN1", json.dumps({"t": "pack", "i": 1, "uid": 0, "cid": mac, "tcid": "", "pack": p1}))
    p2, t2 = CipherV2().encrypt(scan)
    emit("G_SCAN2", json.dumps({"t": "pack", "i": 1, "uid": 0, "cid": mac, "tcid": "", "tag": t2, "pack": p2}))
    p1, _ = CipherV1(KEY).encrypt(st)
    emit("G_STATE1", json.dumps({"t": "pack", "i": 0, "uid": 0, "cid": mac, "tcid": "", "pack": p1}))
    p2, t2 = CipherV2(KEY).encrypt(st)
    emit("G_STATE2", json.dumps({"t": "pack", "i": 0, "uid": 0, "cid": mac, "tcid": "", "pack": p2, "tag": t2}))

    # --- Xiaomi ---
    def miio(obj, ts=1000):
        return Message.build({"data": {"value": obj}, "header": {"value": {
            "length": 0, "unknown": 0, "device_id": (0x0ABBCCDD).to_bytes(4, "big"),
            "ts": datetime.datetime(1970, 1, 1) + datetime.timedelta(seconds=ts)}}, "checksum": 0}, token=TOKEN)
    emit("M_STATUS", miio({"id": 3, "result": [{"msg_ver": 2, "msg_seq": 9, "state": 8, "battery": 100, "clean_time": 1}]}))
    emit("M_QUERY", miio({"id": 7, "method": "get_status", "params": []}, 1001))

    # --- mDNS: Chromecast i urządzenie Xiaomi ---
    out = DNSOutgoing(0x8400)
    svc, inst = "_googlecast._tcp.local.", "Chromecast-0123456789abcdef._googlecast._tcp.local."
    out.add_answer_at_time(DNSPointer(svc, 12, 1, 120, inst), 0)

    def txt(**kv):
        return b"".join(bytes([len(k) + 1 + len(v)]) + k.encode() + b"=" + v for k, v in kv.items())
    out.add_answer_at_time(DNSText(inst, 16, 1, 4500, txt(
        id=b"0123456789abcdef0123456789abcdef", rm=b"", ve=b"05", md=b"Google Nest Hub", fn="Kuchnia żółta".encode(),
        ca=b"231941", st=b"1", nf=b"1", rs="YouTube – zażółć".encode())), 0)
    out.add_answer_at_time(DNSPointer("_miio._udp.local.", 12, 1, 120,
                                      "zhimi-airpurifier-mb3_miio180145885._miio._udp.local."), 0)
    emit("D_CAST", out.packets()[0])


if __name__ == "__main__":
    main()
