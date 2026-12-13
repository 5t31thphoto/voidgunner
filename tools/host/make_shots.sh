#!/bin/sh
# Regenerates website screenshots (website/img/) and Field Guide images (docs/guide_img/).
# Gameplay shots: seed 5 with a fresh profile (deterministic autopilot). Title + hangar: a demo
# veteran profile. If gameplay changes shift the timing, re-pick times from:
#   tools/host/vghost - 2700 5 | grep -E "quest start|LOCKED|BOSS|WARP|LEVEL|last stand|EVOLVE"
cd "$(dirname "$0")/../.." || exit 1
sh tools/host/build.sh || exit 1
rm -rf /tmp/vg_shots /tmp/vg_shots_sd
export VG_SD=/tmp/vg_shots_sd/voidgunner   # a fresh profile every time
VG_PORTAL=0 VG_SHOTS="19.5,52,91,92.8,119,150,196,238,365,380.8,610,800,1044.8,1076,1250" \
  tools/host/vghost /tmp/vg_shots 1260 5 0 1 > /dev/null
# the late game from seed 6, which lives longest on a fresh profile (sub-space portals ignored)
VG_SD=/tmp/vg_shots_sd/late/voidgunner VG_PORTAL=0 VG_SHOTS="1705,1770,2000,2054,2055.6,2185" \
  tools/host/vghost /tmp/vg_shots/late 2380 6 0 2 > /dev/null
mkdir -p /tmp/vg_shots/demo
VG_DEMO_PROFILE=1 tools/host/vghost /tmp/vg_shots/demo 1 5 0 1 > /dev/null
# sub-space: the portal (seed 6 reaches it at ~1578 s), then layers 1 / 3 / 6 dropped in at 800 s
VG_SD=/tmp/vg_shots_sd/p1/voidgunner VG_SHOTS=1579.8 tools/host/vghost /tmp/vg_shots/portal_tow 1580 6 0 1 > /dev/null
VG_SD=/tmp/vg_shots_sd/p2/voidgunner VG_PORTAL=0 VG_SHOTS=1589 tools/host/vghost /tmp/vg_shots/portal_open 1590 6 0 1 > /dev/null
for L in 1 3 6; do
  VG_SD=/tmp/vg_shots_sd/l$L/voidgunner VG_LAYER=$L VG_LAYER_AT=800 VG_SHOTS=803.5 tools/host/vghost /tmp/vg_shots/sub_l$L 804 3 0 1 > /dev/null
done
python3 tools/host/make_shots.py /tmp/vg_shots
