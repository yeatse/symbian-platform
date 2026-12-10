# Symbian SDK 0.3.2

ARMv6 builds can select VFPv2 code generation with
`SYMBIAN_TARGET_FPU=vfpv2`. The code keeps the soft-float calling convention
and links with the existing SDK libraries and system DLLs. The E32 converter
accepts ARMv6 images that use VFPv2 and records the requirement in the image
header. The graphics, native surface and Qt Mobility checks accept this
profile and still reject the hard-float calling convention.

The SDL3 application backend adds an `AUDIO_RATE` setting. SDL opens playback
devices at 44.1 kHz or more, so an application that mixes at a lower rate can
open DevSound at that rate and avoid resampling every buffer.

**Coverage remains incomplete.** VFPv2 code was tested on a Nokia 808 PureView
with one application. DevSound and Avkon features depend on the selected
firmware. Firmware and emulator state are distributed separately.
