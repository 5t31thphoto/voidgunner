#!/bin/sh
# Regenerates website screenshots (website/img/) and dev-guide images (docs/guide_img/) from the
# deterministic autopilot. Shot times come from the event log of seed 3 (and seed 7, clumsy pilot,
# for the core-overload save). If gameplay changes shift the timing, re-pick the times from:
#   tools/host/vghost - 600 3 | grep -E "quest start|LOCKED|BOSS|WARP|last stand"
cd "$(dirname "$0")/../.." || exit 1
sh tools/host/build.sh || exit 1
rm -rf /tmp/vg_shots
VG_SHOTS="20.6,52,70,74,91.3,92.6,118,157,200,206,363,433.6,580" tools/host/vghost /tmp/vg_shots 585 3 0 1 > /dev/null
VG_NODODGE=1 VG_SHOTS="485.1,485.4" tools/host/vghost /tmp/vg_shots 486 7 0 3 > /dev/null
python3 tools/host/make_shots.py /tmp/vg_shots
