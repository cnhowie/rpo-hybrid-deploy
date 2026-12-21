#!/usr/bin/env bash
# Verify built-in V6 side-by-side assets and R2 stage configs (no hardware access).
set -euo pipefail
V6_DIR=$(cd "$(dirname "$0")" && pwd)
cd "$V6_DIR"
expect(){ local file="$1" exp="$2"; local act; act=$(sha256sum "$file" | awk '{print $1}'); if [ "$act" != "$exp" ]; then echo "HASH MISMATCH: $file expected=$exp actual=$act" >&2; exit 1; fi; echo "OK $file $act"; }
expect "robots/rpo/models/rpo_amp_v6_unified.onnx" "691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214"
expect "robots/rpo/models/policy_supermimic_v6_packed.onnx" "91e45b45d5f86cae212f6991492f5e6191027c2370f66687543dc12b955ce60b"
expect "robots/rpo/motions/official_wave_mjlab.npz" "586aef2af40c6ef38141b407ba0af0dabdfe19484252f25a3b9ecd449217d91b"
expect "robots/rpo/motions/official_reach_mjlab.npz" "fe522fecf713e22a0f5d4cea57313d074168734ab631792933c3fd4d82515f73"
expect "robots/rpo/motions/official_dance0_mjlab.npz" "3e3a62f3a37970dd75931a4323fa2d0577994ef73e20dbb3c7ac802dd8e75a92"
expect "robots/rpo/configs/rpo_amp_v6_fwd_only.yaml" "e1b137cd51b2cf395b1ba909ddddddeee83e557c26540e6b74bb9b4f6a1f586d"
expect "robots/rpo/configs/rpo_amp_v6_turn_only.yaml" "2417cb35b57bd0fdb7b395ad5392b17a838097399b62be3ec1ca947b39b3d627"
expect "robots/rpo/configs/rpo_supermimic_v6_safe.yaml" "fcb0dc0302b2646ba78d9dc6c9c8d60ff9f28d134e5371f232c00183271a975e"
expect "robots/rpo/configs/rpo_v6_hybrid_display_fwd_only.yaml" "98e3b08aada204c7246db32e17f842d3768f47861b9fbf36e46ca5f752fa5ffc"
for old in robots/rpo/configs/rpo_amp_v6_safe.yaml robots/rpo/configs/rpo_v6_hybrid_safe.yaml; do if [ -e "$old" ]; then echo "ERROR: removed legacy config still present: $old" >&2; exit 1; fi; done
if [ -e "robots/rpo/motions/official_dance1_mjlab.npz" ]; then echo "ERROR: dance1 must be excluded from V6 safe onboard set" >&2; exit 1; fi
echo "All V6 side-by-side hashes OK; legacy configs absent; dance1 excluded."
