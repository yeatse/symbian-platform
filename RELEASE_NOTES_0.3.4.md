# Symbian SDK 0.3.4

Standard VFPv2 executables link 34 single-precision math functions, such as
`sinf`, `sqrtf` and `powf`, that run on the VFP unit instead of the soft-float
system libraries. Set `SYMBIAN_DISABLE_VFP_MATH=ON` to keep the OpenC versions.
The guest runtime no longer ships math entry points, such as `log2f`, that
called themselves.

The guest runtime scans strings and compares memory by words. On ARMv6 its
64-bit division uses the VFP unit, so ARMv6 applications need a CPU with VFP.
ARMv5T libraries keep the integer division.

`WindowSurface` can capture keys with `CaptureKey` and release them with
`ReleaseCapturedKeys`. It reports the close event that Avkon sends for the End
key as `WindowInputKind::kEndKeyClose`.

Projects can declare the `UserEnvironment` capability, which recording from the
microphone needs.

Changing `SYMBIAN_TARGET_FPU` in an existing build directory now updates the
compiler flags. Rebuild applications after updating both the SDK and the
Python package, because the toolchain file comes from the package.

This release no longer supports Macs with an Intel CPU. Version 0.3.3 is the
last one with packages for them.

**Coverage remains incomplete.** The runtime and math changes were tested on a
Nokia 808 PureView with one application, key capture only in the emulator.
DevSound and Avkon features depend on the selected firmware. Firmware and
emulator state are distributed separately.
