#!/usr/bin/env bash
set -eu
# Run from the checkout root on Linux. Host-only, with simulated input.
cd "$(git rev-parse --show-toplevel)"
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
mkdir -p /tmp/nbt-tests "$work/location" "$work/feed"
run_suite(){
 local name
 name=$(basename "$1")
 local bin="$work/${name%.*}"
 case "$name" in
 *.cpp) g++ -std=gnu++11 -I"$(dirname "$1")" -Isrc/android_auto/knob/ref "$@" -pthread -o "$bin" ;;
 *) gcc -O1 -std=gnu99 -I"$(dirname "$1")" "$@" -pthread -lm -ldl -lrt -o "$bin" ;;
 esac
 (cd "$work" && timeout 180 "$bin")
 echo "PASS $name"
}
for source in src/android_auto/knob/test_*host.cpp src/android_auto/decoder/test_{picture_stale,screen_nav_hang,sli,sn_gap,sn_readback}_host.c src/carplay/test_{iap2_nav,alt_card,input,annexb,audio_loss,audio_rate,hq_resample,acp,tcpseq}_host.c;do
 run_suite "$source"
done
c=src/carplay
run_suite "$c/test_codec_host.c" -I"$c/test_codec_stub"
run_suite "$c/test_callplan_host.c" "$c/cp_callplan.c"
run_suite "$c/test_bplist_host.c" "$c/cp_bplist.c"
run_suite "$c/test_location_host.c" "$c/cp_location.c" "$c/cp_dr.c"
run_suite "$c/test_iap2_location_host.c" -DBT_OTHER_HOLD_MS=4000 "$c/cp_iap2.c" "$c/cp_location.c" "$c/cp_dr.c" "$c/cp_loc_feed.c" "-DLOC_RAM=\"$work/location\"" "-DBT_TICK_DIR=\"$work/location/bt\""
run_suite "$c/test_loc_feed_host.c" "$c/cp_loc_feed.c" "$c/cp_location.c" "$c/cp_dr.c" "-DLOC_RAM=\"$work/feed\""
