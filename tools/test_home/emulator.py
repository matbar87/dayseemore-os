#!/usr/bin/env python3
"""Emulator urządzeń domowych dla test_e2e.cpp. Szyfrowanie i ramki robią biblioteki referencyjne
(tinytuya, greeclimate, python-miio, zeroconf), więc test sprawdza zgodność home.cpp z nimi, a nie z samym sobą."""
import datetime
import hmac
import json
import os
import socket
import struct
import threading
import time
from hashlib import sha256

from greeclimate.cipher import CipherV1, CipherV2
from miio.protocol import Message
from tinytuya.core import header as H
from tinytuya.core.crypto_helper import AESCipher
from tinytuya.core.message_helper import TuyaMessage, pack_message, parse_header, unpack_message
from tinytuya.core.udp_helper import decrypt_udp, udpkey
from zeroconf import DNSAddress, DNSIncoming, DNSOutgoing, DNSPointer, DNSQuestion, DNSText

KEY = b"0123456789abcdef"
TOKEN = bytes.fromhex("00112233445566778899aabbccddeeff")
BCAST = "127.255.255.255"
S = {"alive": True, "changed": False}
problems = []


def udp(ip, port, group=None):
    s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    s.setsockopt(socket.SOL_SOCKET, socket.SO_BROADCAST, 1)
    s.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF, socket.inet_aton("127.0.0.1"))
    s.bind((ip, port))
    if group:
        s.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP, socket.inet_aton(group) + socket.inet_aton("127.0.0.1"))
    return s


def run(fn, *a):
    def loop():
        while True:
            try:
                fn(*a)
            except Exception as e:  # noqa: BLE001 - emulator ma działać dalej, a test pokazać przyczynę
                problems.append(f"{fn.__name__}{a[:1]}: {e!r}")
                print("emulator:", problems[-1], flush=True)
                time.sleep(0.05)
    threading.Thread(target=loop, daemon=True).start()


# ---------------------------------------------------------------- Tuya
class Tuya:
    def __init__(self, ip, did, ver, dps, announce=True, dev22=False, key=KEY):
        self.ip, self.id, self.ver, self.dps, self.dev22, self.key = ip, did, ver, dps, dev22, key
        self.srv = None
        self.out = udp(ip, 0)
        run(self.serve)
        if announce:
            run(self.announce)

    def announce(self):
        time.sleep(0.4)
        if not S["alive"]:
            return
        body = json.dumps({"ip": self.ip, "gwId": self.id, "active": 2, "encrypt": True, "version": str(self.ver)}).encode()
        if self.ver < 3.5:
            pkt = pack_message(TuyaMessage(0, 0x13, 0, b"\0\0\0\0" + AESCipher(udpkey).encrypt(body, False), 0, True, H.PREFIX_55AA_VALUE, None))
        else:
            pkt = pack_message(TuyaMessage(0, 0x13, None, b"\0\0\0\0" + body, 0, True, H.PREFIX_6699_VALUE, os.urandom(12)), hmac_key=udpkey)
        self.out.sendto(pkt, (BCAST, 6667))

    def serve(self):
        if not S["alive"]:  # wyłączone z prądu: port zamknięty
            if self.srv:
                self.srv.close()
            self.srv = None
            time.sleep(0.02)
            return
        if not self.srv:
            self.srv = socket.create_server((self.ip, 6668))
            self.srv.settimeout(0.05)
        try:
            c, _ = self.srv.accept()
        except TimeoutError:
            return
        threading.Thread(target=self.guard, args=(c,), daemon=True).start()

    def guard(self, c):
        try:
            with c:
                self.client(c)
        except ConnectionError:
            pass
        except Exception as e:  # noqa: BLE001
            problems.append(f"tuya {self.id}: {e!r}")
            print("emulator:", problems[-1], flush=True)

    def send(self, c, seq, cmd, body, key):
        if self.ver >= 3.5:
            pkt = pack_message(TuyaMessage(seq, cmd, None, b"\0\0\0\0" + body, 0, True, H.PREFIX_6699_VALUE, os.urandom(12)), hmac_key=key)
        else:
            enc = AESCipher(key).encrypt(body, False)
            pkt = pack_message(TuyaMessage(seq, cmd, 0, b"\0\0\0\0" + enc, 0, True, H.PREFIX_55AA_VALUE, None),
                               hmac_key=key if self.ver >= 3.4 else None)
        half = len(pkt) // 2  # w dwóch kawałkach: odbiór musi złożyć ramkę
        c.sendall(pkt[:half])
        time.sleep(0.02)
        c.sendall(pkt[half:])

    def client(self, c):
        if not S["alive"]:
            return
        c.settimeout(5)
        buf, key, remote = b"", self.key, os.urandom(16)
        while True:
            while len(buf) < 18 or len(buf) < parse_header(buf).total_length:
                d = c.recv(2048)
                if not d:
                    return
                buf += d
            n = parse_header(buf).total_length
            raw, buf = buf[:n], buf[n:]
            v35 = raw[:4] == H.PREFIX_6699_BIN
            if v35 != (self.ver >= 3.5):
                return  # prawdziwe urządzenie nie rozumie obcej wersji protokołu
            m = unpack_message(raw, hmac_key=key if self.ver >= 3.4 else None, no_retcode=True)
            if not m.crc_good:
                return
            body = m.payload
            if self.ver < 3.5:
                if body[:3] == b"3.3":
                    body = body[15:]
                try:
                    body = AESCipher(key).decrypt(body, False, decode_text=False)
                except ValueError:  # zapytanie zaszyfrowane złym kluczem
                    return
            if m.cmd == 3:
                nonce = body
                self.send(c, 1, 4, remote + hmac.new(self.key, nonce, sha256).digest(), key)
            elif m.cmd == 5:
                assert body == hmac.new(self.key, remote, sha256).digest(), "NEG_FINISH"
                xor = bytes(a ^ b for a, b in zip(nonce, remote))
                a = AESCipher(self.key)
                key = a.encrypt(xor, False, pad=False) if self.ver < 3.5 else a.encrypt(xor, use_base64=False, pad=False, iv=nonce[:12])[12:28]
            elif m.cmd in (0x0A, 0x10):
                q = json.loads(body)
                if self.ver < 3.4:
                    assert q["gwId"] == q["devId"] == self.id and int(q["t"]) > 1e9, q
                assert (m.cmd == 0x10) == (self.ver >= 3.4), "polecenie zapytania"
                if self.dev22:
                    self.send(c, 2, m.cmd, b"json obj data unvalid", key)
                else:
                    self.send(c, 2, m.cmd, json.dumps({"devId": self.id, "dps": self.now()}).encode(), key)
            elif m.cmd == 0x0D:
                q = json.loads(body if self.ver < 3.4 else body[15:])
                assert q["devId"] == self.id and "1" in q["dps"], q
                self.send(c, 3, 0x08, json.dumps({"devId": self.id, "dps": self.now()}).encode(), key)
            elif m.cmd == 0x12:
                assert json.loads(body) == {"dpId": [18, 19, 20]}, body

    def now(self):
        return {**self.dps, "1": False} if S["changed"] else self.dps


def tuya_probe(s):
    """Prośba o zgłoszenie się (port 7000, protokół 3.5) - ten sam port, na którym szuka się Gree."""
    d, _ = s.recvfrom(2048)
    if d[:4] == H.PREFIX_6699_BIN and b"gwId" not in d:
        q = json.loads(decrypt_udp(d))
        if "from" in q:
            assert q == {"from": "app", "ip": "127.0.0.1"}, q
            S["probed"] = True


# ---------------------------------------------------------------- Gree
class Gree:
    def __init__(self, ip, mac, ver, dat):
        self.mac, self.ver, self.dat = mac, ver, dat
        self.s, self.b = udp(ip, 7000), udp("", 7000)
        self.keys = {False: "KEYkeyKEYkey0001", True: "NEWnewNEWnew0002"}
        run(self.unicast)
        run(self.scan)

    def cipher(self, key=None):
        k = key.encode() if key else None
        if self.ver == 1:
            return CipherV1(k) if k else CipherV1()
        return CipherV2(k) if k else CipherV2()

    def reply(self, obj, i, to, key=None):
        pack, tag = self.cipher(key).encrypt(obj)
        env = {"t": "pack", "i": i, "uid": 0, "cid": self.mac, "tcid": "", "pack": pack}
        if tag:
            env["tag"] = tag
        self.s.sendto(json.dumps(env).encode(), to)

    def scan(self):
        d, a = self.b.recvfrom(2048)
        if d == b'{"t":"scan"}' and S["alive"]:
            self.reply({"t": "dev", "cid": self.mac, "mac": self.mac, "name": "Klima", "ver": "V1"}, 1, a)

    def unicast(self):
        d, a = self.s.recvfrom(2048)
        if not S["alive"]:
            return
        q = json.loads(d)
        assert q["t"] == "pack" and q["tcid"] == self.mac and q["cid"] == "app", q
        if ("tag" in q) != (self.ver == 2):
            return  # inne szyfrowanie: urządzenie milczy
        key = self.keys[S["changed"]]
        c = self.cipher(key if q["i"] == 0 else None)
        try:
            p = c.decrypt(q["pack"], q["tag"]) if "tag" in q else c.decrypt(q["pack"])
        except Exception:  # noqa: BLE001 - stary klucz po ponownym sparowaniu
            return
        if q["i"] == 1:
            assert p == {"mac": self.mac, "t": "bind", "uid": 0}, p
            self.reply({"t": "bindok", "mac": self.mac, "key": key, "r": 200}, 1, a)
        else:
            assert p["t"] == "status" and p["cols"] == ["Pow", "Mod", "SetTem", "TemSen"], p
            dat = [1, 4, 21, 60] if S["changed"] and self.ver == 1 else self.dat
            self.reply({"t": "dat", "mac": self.mac, "r": 200, "cols": p["cols"], "dat": dat}, 0, a, key)


# ---------------------------------------------------------------- Xiaomi
class Miio:
    def __init__(self, ip, did, answer):
        self.did, self.answer, self.t0 = did, answer, time.time() - 5000
        self.s, self.b = udp(ip, 54321), udp("", 54321)
        run(self.recv, self.s)
        run(self.recv, self.b)

    def recv(self, s):
        d, a = s.recvfrom(2048)
        if not S["alive"]:
            return
        ts = int(time.time() - self.t0)
        if len(d) == 32:
            assert d == bytes.fromhex("21310020" + "ff" * 28)
            self.s.sendto(bytes.fromhex("2131002000000000") + struct.pack(">II", self.did, ts) + b"\0" * 16, a)
            return
        try:
            m = Message.parse(d, token=TOKEN)
        except Exception:  # noqa: BLE001 - zły token: urządzenie nie odpowiada
            return
        assert int.from_bytes(m.header.value.device_id, "big") == self.did
        q = m.data.value
        res = {"model": self.answer["model"], "life": 1, "fw_ver": "1"} if q["method"] == "miIO.info" else self.answer["fn"](q)
        out = Message.build({"data": {"value": {"id": q["id"], "result": res}}, "header": {"value": {
            "length": 0, "unknown": 0, "device_id": struct.pack(">I", self.did),
            "ts": datetime.datetime(1970, 1, 1) + datetime.timedelta(seconds=ts)}}, "checksum": 0}, token=TOKEN)
        self.s.sendto(out, a)


def purifier(q):
    assert q["method"] == "get_properties", q
    val = {(2, 2): not S["changed"], (3, 6): 12}
    return [{**{k: p[k] for k in ("did", "siid", "piid")}, "code": 0, "value": val[(p["siid"], p["piid"])]} for p in q["params"]]


def vacuum(q):
    assert q["method"] == "get_status", q
    return [{"msg_ver": 2, "state": 5 if S["changed"] else 8, "battery": 80 if S["changed"] else 100, "fan_power": 60}]


# ---------------------------------------------------------------- mDNS: Chromecast
CAST = "_googlecast._tcp.local."
NAME = "Google-Nest-Hub-cast0001." + CAST


def cast_packet():
    def txt(**kv):
        return b"".join(bytes([len(k) + 1 + len(v)]) + k.encode() + b"=" + v for k, v in kv.items())
    on = not S["changed"]
    o = DNSOutgoing(0x8400)
    o.add_answer_at_time(DNSPointer(CAST, 12, 1, 120, NAME), 0)
    o.add_answer_at_time(DNSText(NAME, 16, 0x8001, 4500, txt(
        id=b"cast0001", md=b"Google Nest Hub", fn=b"Kuchnia", st=b"1" if on else b"0", nf=b"1",
        rs="YouTube – zażółć".encode() if on else b"")), 0)
    return o.packets()[0]


def cast(s):
    d, a = s.recvfrom(2048)
    m = DNSIncoming(d)
    if m.is_query() and S["alive"] and any(q.name == CAST and q.type == 12 for q in m.questions):
        S["qu"] = S.get("qu", False) or any(q.unique for q in m.questions)
        s.sendto(cast_packet(), a if m.questions[0].unique else ("224.0.0.251", 5353))
    for r in m.answers():
        if isinstance(r, DNSAddress) and r.name.lower() == "geektest.local.":
            S["announced"] = socket.inet_ntoa(r.address)


def ask_host():
    """Pytanie o geektest.local jak z przeglądarki: port efemeryczny (Windows) i mDNS."""
    time.sleep(1)
    if S.get("host"):
        return
    s = udp("127.0.0.1", 0)
    s.settimeout(1)
    o = DNSOutgoing(0x0000, multicast=False)
    o.id = 77
    o.add_question(DNSQuestion("geektest.local.", 1, 1))
    s.sendto(o.packets()[0], ("224.0.0.251", 5353))
    try:
        m = DNSIncoming(s.recv(2048))
    except TimeoutError:
        return
    assert m.id == 77 and m.questions[0].name.lower() == "geektest.local."
    S["host"] = [socket.inet_ntoa(r.address) for r in m.answers()]


# ---------------------------------------------------------------- Sonos
def ssdp(s):
    d, a = s.recvfrom(2048)
    if S["alive"] and b"M-SEARCH" in d and b"ZonePlayer:1" in d:
        sonos_udp.sendto(b"HTTP/1.1 200 OK\r\nST: urn:schemas-upnp-org:device:ZonePlayer:1\r\nLOCATION: http://127.0.0.51:1400/xml/device_description.xml\r\n"
                         b"USN: uuid:RINCON_000E58000001::urn:schemas-upnp-org:device:ZonePlayer:1\r\n\r\n", a)


def sonos(srv):
    c, _ = srv.accept()
    with c:
        if not S["alive"]:
            return
        c.settimeout(2)
        d = b""
        while b"</s:Envelope>" not in d:
            d += c.recv(4096)
        head, body = d.decode().split("\r\n\r\n", 1)
        assert f"Content-Length: {len(body)}\r\n" in head, head
        import xml.etree.ElementTree as ET
        call = ET.fromstring(body)[0][0]
        act = call.tag.split("}")[1]
        assert f"#{act}\"" in head and call.tag.split("}")[0][1:] in head, head
        args = {e.tag: e.text for e in call}
        if act == "GetZoneAttributes":
            assert not args and "/DeviceProperties/Control" in head
            r = "<CurrentZoneName>Salon &amp; kuchnia</CurrentZoneName><CurrentIcon></CurrentIcon>"
        elif act == "GetTransportInfo":
            assert args == {"InstanceID": "0"}
            r = f"<CurrentTransportState>{'PAUSED_PLAYBACK' if S['changed'] else 'PLAYING'}</CurrentTransportState><CurrentTransportStatus>OK</CurrentTransportStatus>"
        else:
            r = ("<Track>1</Track><TrackMetaData>&lt;DIDL-Lite xmlns:dc=&quot;x&quot;&gt;&lt;item&gt;&lt;r:streamContent&gt;&lt;/r:streamContent&gt;"
                 "&lt;dc:title&gt;Rock &amp;amp; Roll&lt;/dc:title&gt;&lt;/item&gt;&lt;/DIDL-Lite&gt;</TrackMetaData>")
        xml = f'<s:Envelope xmlns:s="http://schemas.xmlsoap.org/soap/envelope/"><s:Body><u:{act}Response xmlns:u="x">{r}</u:{act}Response></s:Body></s:Envelope>'
        c.sendall(f"HTTP/1.1 200 OK\r\nCONTENT-LENGTH: {len(xml)}\r\nCONTENT-TYPE: text/xml\r\n\r\n".encode())
        for i in range(0, len(xml), 100):  # w kawałkach
            c.sendall(xml[i:i + 100].encode())
            time.sleep(0.002)


def control(s):
    d, a = s.recvfrom(100)
    cmd = d.decode()
    if cmd == "change":
        S["changed"] = True
        mdns.sendto(cast_packet(), ("224.0.0.251", 5353))
    elif cmd in ("on", "off"):
        S["alive"] = cmd == "on"
    elif cmd == "report":
        s.sendto(json.dumps({**S, "problems": problems}).encode(), a)
        return
    s.sendto(b"ok", a)


Tuya("127.0.0.11", "plug33", 3.3, {"1": True, "9": 0, "18": 200, "19": 455, "20": 2301})
Tuya("127.0.0.12", "strip34", 3.4, {"1": True, "2": False, "9": 0})
Tuya("127.0.0.13", "plug35", 3.5, {"1": True, "18": 50, "19": 123, "20": 2310}, announce=False)
Tuya("127.0.0.14", "dev22", 3.3, {"1": False}, dev22=True)
Tuya("127.0.0.15", "zly33", 3.3, {"1": True})
Tuya("127.0.0.16", "zly34", 3.4, {"1": True})
Tuya("127.0.0.17", "nowe35", 3.5, {"1": True})
run(tuya_probe, udp("", 7000))
Gree("127.0.0.21", "f4911e000001", 1, [1, 1, 24, 66])
Gree("127.0.0.22", "f4911e000002", 2, [0, 1, 24, 66])
Miio("127.0.0.31", 3001, {"model": "zhimi.airpurifier.mb3", "fn": purifier})
Miio("127.0.0.32", 3002, {"model": "roborock.vacuum.s5", "fn": vacuum})
Miio("127.0.0.33", 3003, {"model": "roborock.vacuum.s5", "fn": vacuum})
mdns = udp("", 5353, "224.0.0.251")
run(cast, mdns)
run(ask_host)
sonos_udp = udp("127.0.0.51", 0)
run(ssdp, udp("", 1900, "239.255.255.250"))
run(sonos, socket.create_server(("127.0.0.51", 1400)))
run(control, udp("127.0.0.1", 50998))
print("gotowy", flush=True)
threading.Event().wait()
