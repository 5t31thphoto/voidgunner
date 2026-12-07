#!/bin/sh
# Regenerates website screenshots (website/img/) and dev-guide images (docs/guide_img/).
# Gameplay shots: seed 5 with a fresh profile (deterministic autopilot). Title + hangar: a demo
# veteran profile. If gameplay changes shift the timing, re-pick times from:
#   tools/host/vghost - 2700 5 | grep -E "quest start|LOCKED|BOSS|WARP|LEVEL|last stand|EVOLVE"
cd "$(dirname "$0")/../.." || exit 1
sh tools/host/build.sh || exit 1
rm -rf /tmp/vg_shots
VG_SHOTS="19.5,52,91,92.8,119,150,196,238,365,380.8,610,800,1000.6,1048,1180,1311,1312.4,1445,1560,1700,1840,1955" \
  tools/host/vghost /tmp/vg_shots 1960 5 0 2 > /dev/null
mkdir -p /tmp/vg_shots/demo
VG_DEMO_PROFILE=1 tools/host/vghost /tmp/vg_shots/demo 1 5 0 1 > /dev/null
python3 tools/host/make_shots.py /tmp/vg_shots
