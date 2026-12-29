# Target Device

Recorded on 2026-12-29 from Termux on the real target phone.

## Summary

- Model ID: `24094RAD4G` (Xiaomi Redmi Note 14 5G, Global)
- Android version: `16`
- SoC: MediaTek Dimensity 7025-Ultra (MT6855V/ATZA, 6 nm)
- CPU: 8-core ARMv8 (`0x41`): 6x Cortex-A55 (`0xd05`) + 2x Cortex-A78 (`0xd41`)
- SIMD / ML extensions: `fp`, `asimd` (NEON), `fphp`, `asimdhp` (FP16), `asimddp` (DotProd), `asimdrdm`, `atomics`
- Missing extensions (do not enable in compiler flags): `i8mm`, `bf16`, `sve`
- GPU: PowerVR BXM-8-256
- RAM: 7.3 GiB total (8 GB nominal), 8.0 GiB swap
- RAM budget hard ceiling (50% of 7.3 GiB): **3.65 GiB (~3,740 MB)**

## Raw measurements

```text
$ getprop ro.product.model
24094RAD4G

$ getprop ro.build.version.release
16

$ free -h
               total        used        free      shared  buff/cache   available
Mem:           7.3Gi       4.5Gi       146Mi        65Mi       2.7Gi       2.5Gi
Swap:          8.0Gi       2.3Gi       5.7Gi

$ cat /proc/cpuinfo (summary)
processors 0-5: ARM implementer 0x41, arch 8, variant 0x2, part 0xd05 (Cortex-A55), rev 0
processors 6-7: ARM implementer 0x41, arch 8, variant 0x1, part 0xd41 (Cortex-A78), rev 0
Features: fp asimd evtstrm aes pmull sha1 sha2 crc32 atomics fphp asimdhp cpuid asimdrdm lrcpc dcpop asimddp
```
