#!/bin/bash
# Builds the fuzzers against the sources in this tree. Usage: ./build.sh [name ...] (no name: all of them)
# Needs a clang with libFuzzer: Apple's has none, so on macOS it takes Homebrew's (brew install llvm).
set -e
F="$(cd "$(dirname "$0")" && pwd)"
R="$(cd "$F/../src" && pwd)"
T="$(cd "$F/../third_party" && pwd)"
MB="$(cd "$F/../../aa/third_party/mbedtls" && pwd)"
if [ -z "$CC" ]; then
    CC=clang
    command -v brew >/dev/null && [ -x "$(brew --prefix llvm)/bin/clang" ] && CC="$(brew --prefix llvm)/bin/clang"
fi
FL=(-g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=undefined -std=gnu11 -w)
build() { echo "== $1"; "$CC" "${FL[@]}" "${@:2}" -o "$F/out/$1"; }
want() { [ ${#WANT[@]} -eq 0 ] && return 0; for w in "${WANT[@]}"; do [ "$w" = "$1" ] && return 0; done; return 1; }
WANT=("$@")
if { want fz_mirror || want fz_session; } && [ ! -f "$MB/include/mbedtls/aes.h" ]; then
    echo "aa/third_party/mbedtls is empty: git submodule update --init aa/third_party/mbedtls" >&2; exit 1
fi
mkdir -p "$F/out"
# playfair (third party) gets coverage and ASan but no UBSan.
playfair() {
    [ ${#PF[@]} -gt 0 ] && return 0
    for c in "$T"/playfair/*.c; do
        o="$F/out/pf_$(basename "$c" .c).o"
        "$CC" -g -O1 -fno-omit-frame-pointer -fsanitize=fuzzer-no-link,address -fno-strict-aliasing -w -c "$c" -o "$o"
        PF+=("$o")
    done
}
PF=()
want fz_bplist   && build fz_bplist   -I"$R/airplay" "$F/src/fz_bplist.c" "$R/airplay/ap_bplist.c"
want fz_plistxml && build fz_plistxml -I"$R/wired" "$F/src/fz_plistxml.c" "$R/wired/plist_xml.c"
want fz_iap2msg  && build fz_iap2msg  -I"$R/iap2" -I"$R/common" -I"$R/cic" "$F/src/fz_iap2msg.c" "$R/iap2/iap2_messages.c" "$R/iap2/iap2_wire.c"
want fz_rtsp     && build fz_rtsp     -I"$R/airplay" -I"$R/common" "$F/src/fz_rtsp.c" "$R/airplay/ap_rtsp.c" "$R/common/cp_mem.c" "$F/src/stub_ap_buf.c"
want fz_sdp      && build fz_sdp      -I"$R/bt" "$F/src/fz_sdp.c" "$R/bt/bt_sdp.c"
want fz_l2cap    && build fz_l2cap    -I"$R/bt" -I"$R/common" "$F/src/fz_l2cap.c" "$R/bt/bt_l2cap.c" "$R/common/cp_log.c"
want fz_rfcomm   && build fz_rfcomm   -include "$F/src/compat_macos.h" -I"$R/bt" -I"$R/common" "$F/src/fz_rfcomm.c" "$R/bt/bt_rfcomm.c" "$R/common/cp_log.c"
want fz_iap2link && build fz_iap2link -I"$R/iap2" "$F/src/fz_iap2link.c" "$R/iap2/iap2_link.c"
want fz_h264     && build fz_h264     -I"$R/cic" "$F/src/fz_h264.c" "$R/cic/dsp_h264.c"
if want fz_fairplay; then
    playfair
    build fz_fairplay -fno-strict-aliasing -I"$R/airplay" -I"$T/playfair" "$F/src/fz_fairplay.c" "$R/airplay/ap_fairplay.c" "${PF[@]}"
fi
if want fz_mirror; then
    playfair
    build fz_mirror -I"$F/src" -I"$R/airplay" -I"$R/common" -I"$R/cic" -I"$MB/include" \
        '-DMBEDTLS_USER_CONFIG_FILE=<mbedtls_user_config.h>' \
        "$F/src/fz_mirror.c" "$F/src/stub_mirror_env.c" "$F/src/stub_ap_buf.c" "$R/airplay/ap_bplist.c" \
        "$R/airplay/ap_rtsp.c" "$R/common/cp_mem.c" "$R/common/cp_log.c" "$R/airplay/ap_fairplay.c" "$R/cic/dsp_h264.c" "${PF[@]}"
fi
want fz_session && build fz_session -include "$F/src/compat_macos.h" -I"$F/src" -I"$R/airplay" -I"$R/common" -I"$R/cic" \
    -I"$MB/include" '-DMBEDTLS_USER_CONFIG_FILE=<mbedtls_user_config.h>' \
    "$F/src/fz_session.c" "$F/src/fz_session_ctl.c" "$F/src/fz_session_audio.c" "$F/src/fz_session_buf.c" \
    "$F/src/stub_session_env.c" "$F/src/stub_ap_buf.c" "$R/airplay/ap_bplist.c" "$R/airplay/ap_rtsp.c" \
    "$R/airplay/ap_info.c" "$R/airplay/ap_reorder.c" "$R/common/cp_mem.c" "$R/common/cp_log.c" "$R/common/cp_atomic.c"
true
