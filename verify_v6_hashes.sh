#!/usr/bin/env bash
# Verify built-in V6 side-by-side assets and configs (no hardware access).
set -euo pipefail
V6_DIR=$(cd "$(dirname "$0")" && pwd)
cd "$V6_DIR"
expect(){ local file="$1" exp="$2"; local act; act=$(sha256sum "$file" | awk '{print $1}'); if [ "$act" != "$exp" ]; then echo "HASH MISMATCH: $file expected=$exp actual=$act" >&2; exit 1; fi; echo "OK $file $act"; }
expect "robots/rpo/models/rpo_amp_v6_unified.onnx" "691571c7e82f07a9833f5a61b4ae3e632eb52cbd0de81970e3d1fc82ec336214"
expect "robots/rpo/models/policy_supermimic_v6_packed.onnx" "91e45b45d5f86cae212f6991492f5e6191027c2370f66687543dc12b955ce60b"
expect "robots/rpo/motions/official_wave_mjlab.npz" "586aef2af40c6ef38141b407ba0af0dabdfe19484252f25a3b9ecd449217d91b"
expect "robots/rpo/motions/official_reach_mjlab.npz" "fe522fecf713e22a0f5d4cea57313d074168734ab631792933c3fd4d82515f73"
expect "robots/rpo/motions/official_dance0_mjlab.npz" "3e3a62f3a37970dd75931a4323fa2d0577994ef73e20dbb3c7ac802dd8e75a92"
expect "robots/rpo/configs/rpo_amp_v6_safe.yaml" "6467980790edec3e7c8fa6720083e99beb9e5d99d29b7a2f405c4d3fd8b6499a"
expect "robots/rpo/configs/rpo_supermimic_v6_safe.yaml" "af64717934c57166229ab586a5cb2f877c4084459cb6047a859ddb14810ab99d"
expect "robots/rpo/configs/rpo_v6_hybrid_safe.yaml" "87f41f075925e83fd4a353ad3a88b9bd7fedc0d98448f4a3dbed6d006e39f0fa"
if [ -e "robots/rpo/motions/official_dance1_mjlab.npz" ]; then echo "ERROR: dance1 must be excluded from V6 safe onboard set" >&2; exit 1; fi
echo "All V6 side-by-side hashes OK; dance1 excluded."
