# Fuzzing

libFuzzer harnesses with ASan and UBSan for the code that parses what the phone or another Bluetooth device sends.
`fz_session` and `fz_mirror` include the C file they test, so they can call its static functions; the others link it.
The stubs replace sockets, threads, the clock, NTP and the crypto (ChaCha20-Poly1305 keeps the bytes and checks only a
tag; AES, SHA-512, X25519 and Ed25519 are simple stand-ins). In `fz_session`, pairing, the screen stream and the iAP
channel are stubs too. Everything else is the real code. No QNX toolchain needed.

So far this has only run on macOS (Apple silicon, Homebrew clang 23). Apple's own clang has no libFuzzer, so install
Homebrew's: `brew install llvm`. `build.sh` finds it by itself; set `CC` to use another clang. `fz_mirror` and
`fz_session` also need the mbed TLS headers from the submodule: `git submodule update --init aa/third_party/mbedtls`.

## Running

From `cpl/fuzz/`:

```sh
./build.sh                                     # all harnesses into out/, or name some: ./build.sh fz_session fz_h264
python3 seeds_session.py corpus/fz_session     # seeds for fz_session; the others start from nothing
FORK=2 ./run.sh 3600 fz_session fz_h264        # SECONDS, then harnesses; FORK workers each (default 2)
```

`run.sh` keeps growing the corpus in `corpus/<name>/`, puts crashes in `crashes/<name>/` and the output in
`logs/<name>.log`, and prints a line for each harness at the end. Ctrl-C stops it. It runs in fork mode with a 5 s
timeout, a 2 GB memory limit and leak detection on (`lsan.supp` hides one leak report that comes from libFuzzer
itself). It keeps going after a crash, so one problem can leave several files.

To look at one input, run the harness on the file: `out/fz_h264 crashes/fz_h264/crash-...`. A `leak-...` file only
shows its leak with `ASAN_OPTIONS=detect_leaks=1 LSAN_OPTIONS=suppressions=lsan.supp`. `FZ_LOG=1 out/fz_session FILE`
also prints the session's log.

## Harnesses

| Harness | Code | Input |
|---|---|---|
| `fz_session` | `ap_session.c` (RTSP, plists, `/info`, SETUP of the session and every stream type, the buffered audio methods, TEARDOWN), `ap_audio.c` (RTP, reorder, playout, resend), `ap_buffered.c` | the control connection, a UDP audio stream or the buffered audio stream; byte 0 picks which (layout at the top of `src/fz_session.c`) |
| `fz_mirror` | `ap_mirror.c` with the real plist, RTSP and FairPlay code | the RTSP connection, the video stream or the sound packets (byte 0) |
| `fz_h264` | `dsp_h264.c` (avcC, SPS, frames) | the avcC and frames from mirroring and the main screen |
| `fz_bplist` | `ap_bplist.c` | a binary plist (every plist body from the phone goes through it) |
| `fz_plistxml` | `plist_xml.c` | lockdown and usbmux replies |
| `fz_rtsp` | `ap_rtsp.c` | RTSP requests |
| `fz_fairplay` | `ap_fairplay.c` | fp-setup messages 1 and 2, then the SETUP ekey |
| `fz_iap2link` | `iap2_link.c` | iAP2 link packets |
| `fz_iap2msg` | `iap2_wire.c`, `iap2_messages.c` | iAP2 messages |
| `fz_l2cap` | `bt_l2cap.c` | L2CAP signalling and data |
| `fz_rfcomm` | `bt_rfcomm.c` | RFCOMM frames |
| `fz_sdp` | `bt_sdp.c` | SDP requests from any device in range, and the phone's replies |

Until #113 is merged, `fz_h264` finds the signed overflow in `scaling_list` (`dsp_h264.c`) within seconds, and
`fz_session` and `fz_mirror` find, after a while, a floating point value that `ap_pl_get_uint` (`ap_bplist.c`)
converts out of range. The runs so far and what they found are in #136.
