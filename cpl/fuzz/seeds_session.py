#!/usr/bin/env python3
"""Seeds for fz_session (see the byte layout at the top of src/fz_session.c). Usage: seeds_session.py OUTDIR"""
import os
import plistlib
import struct
import sys

out = sys.argv[1]
os.makedirs(out, exist_ok=True)


def bp(obj):
    return plistlib.dumps(obj, fmt=plistlib.FMT_BINARY)


def req(method, path, cseq, body=b'', ctype='application/x-apple-binary-plist', extra=()):
    h = ['%s %s RTSP/1.0' % (method, path), 'CSeq: %d' % cseq]
    h += list(extra)
    if body:
        h += ['Content-Type: %s' % ctype, 'Content-Length: %d' % len(body)]
    return ('\r\n'.join(h) + '\r\n\r\n').encode() + body


def save(name, data):
    with open(os.path.join(out, name), 'wb') as f:
        f.write(data)


U = 'rtsp://192.168.1.2/3407163745'
session = {'name': 'iPhone', 'deviceID': '11:22:33:44:55:66', 'macAddress': '11:22:33:44:55:67',
           'model': 'iPhone17,1', 'osVersion': '27.2.1', 'sourceVersion': '950.7.1', 'timingPort': 7011,
           'keepAliveLowPower': True, 'features': ['mainBuffered', 'viewAreas']}
streams = {'streams': [
    {'type': 110, 'streamConnectionID': 1},
    {'type': 100, 'streamConnectionID': 2, 'audioFormat': 32768, 'audioLatencyMs': 40, 'controlPort': 7012,
     'audioType': 'default'},
    {'type': 101, 'streamConnectionID': 3, 'audioFormat': 32768, 'audioLatencyMs': 40, 'audioType': 'alert'},
    {'type': 102, 'streamConnectionID': 4, 'audioFormat': 0x800000, 'audioLatencyMs': 2000, 'controlPort': 7013,
     'audioType': 'media'},
    {'type': 103, 'shk': bytes(range(32)), 'audioFormat': 0x800000, 'ct': 4, 'spf': 1024,
     'streamConnectionID': 5, 'audioLatencyMs': 2000, 'clientID': 'x'},
    {'type': 130, 'streamConnectionID': 6, 'seed': 77, 'clientTypeUUID': '1910a70f-dbc0-4242-af95-115db30604e1'},
]}
c = 1
ctl = req('GET', '/info', c, bp({'qualifier': ['txtAirPlay']})); c += 1
ctl += req('POST', '/pair-setup', c, b'\x00\x01\x00\x06\x01\x01', 'application/octet-stream'); c += 1
ctl += req('POST', '/pair-verify', c, b'\x06\x01\x01\x03\x20' + bytes(32), 'application/octet-stream'); c += 1
ctl_after = req('SETUP', U, c, bp(session)); c += 1
ctl_after += req('SETUP', U, c, bp(streams)); c += 1
ctl_after += req('RECORD', U, c); c += 1
ctl_after += req('POST', '/command', c, bp({'type': 'modesChanged', 'params': {'appStates': [
    {'appStateID': 2, 'state': True}, {'appStateID': 3, 'state': 1}]}})); c += 1
ctl_after += req('POST', '/command', c, bp({'type': 'requestUI', 'params': {'url': 'maps:'}})); c += 1
ctl_after += req('POST', '/feedback', c); c += 1
ctl_after += req('SETRATEANCHORTIME', U, c, bp({'rate': 1.0, 'rtpTime': 4000, 'networkTimeSecs': 5})); c += 1
ctl_after += req('GETANCHOR', U, c); c += 1
ctl_after += req('FLUSHBUFFERED', U, c, bp({'flushUntilTS': 8000})); c += 1
ctl_after += req('SETRATE', U, c, bp({'rate': 0})); c += 1
ctl_after += req('TEARDOWN', U, c, bp({'streams': [{'type': 110}, {'type': 100}, {'type': 103}]})); c += 1
ctl_after += req('TEARDOWN', U, c); c += 1

save('ctl_verified', bytes([0x3c]) + ctl + ctl_after)
save('ctl_chunked', bytes([0x7c]) + ctl + ctl_after)
save('ctl_info_only', bytes([0x00]) + req('GET', '/info', 1))
save('ctl_auth', bytes([0x04]) + req('POST', '/auth-setup', 1, b'\x01' + bytes(32), 'application/octet-stream'))


def rtp(seq, ts, payload, pt=0x60, tag=b'\x11' * 16):
    return struct.pack('>BBHII', 0x80, pt, seq & 0xffff, ts & 0xffffffff, 0x1234) + payload + tag + struct.pack('<Q', seq)


def pkts(lst):
    b = b''
    for to_control, p in lst:
        b += struct.pack('<H', len(p) | (0x8000 if to_control else 0)) + p
    return b


def audio_seed(af, fmt_index, latency, control_port, packets):
    return bytes([0x11, af, fmt_index]) + struct.pack('<HH', latency, control_port) + pkts(packets)


lpcm = [(False, rtp(i, i * 352, bytes([i]) * 64)) for i in range(20)]
save('audio_lpcm', audio_seed(0x00, 11, 40, 0, lpcm))
aac = []
for i in [0, 1, 2, 4, 5, 3, 7, 9, 8, 6, 12, 10]:
    aac.append((False, rtp(i, i * 1024, bytes([0x21, i]) * 100)))
aac.append((True, bytes([0x80, 0xd6, 0, 1]) + rtp(11, 11 * 1024, b'\x21' * 100)))
aac.append((True, bytes([0x80, 0xd6, 0, 1]) + rtp(13, 13 * 1024, b'\x21' * 100)))
aac.append((False, rtp(14, 14 * 1024, b'\x21' * 100)))
save('audio_aac_hold_resend', audio_seed(0x1a, 13, 2000, 7013, aac))
opus = [(False, rtp(i, i * 320, bytes([0x78, i]) * 40)) for i in [0, 1, 3, 2, 5, 4, 6]]
save('audio_opus', audio_seed(0x24, 14, 60, 0, opus))
save('audio_badtag', audio_seed(0x00, 11, 40, 0, [(False, rtp(1, 1, b'x' * 32, tag=b'\xa5' * 16)), (False, b'\x80' * 10)]))


def frame(seq, ts, payload):
    body = struct.pack('>BBHII', 0x80, 0x60, seq, ts, 0x99) + payload + b'\x22' * 16 + struct.pack('<Q', seq)
    return struct.pack('>H', len(body) + 2) + body


controls = bytes([0]) + struct.pack('<H', len(bp({'rate': 1.0, 'rtpTime': 0}))) + bp({'rate': 1.0, 'rtpTime': 0})
controls += bytes([3]) + struct.pack('<H', 0)
tcp = b''.join(frame(i, i * 1024, bytes([0x21, i]) * 80) for i in range(30))
tcp += frame(30, 30 * 1024, b'')
save('buffered_aac', bytes([0x1a, 13]) + struct.pack('<H', 2000) + bytes([2]) + controls + tcp)
flush = bytes([2]) + struct.pack('<H', len(bp({'flushUntilTS': 5000}))) + bp({'flushUntilTS': 5000})
save('buffered_flush', bytes([0x1a, 13]) + struct.pack('<H', 500) + bytes([3]) + controls + flush + tcp[:2000])
print('seeds in', out, ':', len(os.listdir(out)))
