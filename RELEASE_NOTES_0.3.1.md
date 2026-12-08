# Symbian SDK 0.3.1

The Streams runtime adds Open C filesystem operations, floating-point
formatting, and C++ exception, RTTI and emulated TLS support for applications
that opt in. The ARMv5T older-EKA2 profile keeps its own libc++ configuration
and continues to use ESTLIB instead of Open C.

The E32 converter accepts application heap and stack sizes, handles larger
imported-data relocation tables and can encode an SVG as a MIF icon.

Source builds can select the SDL3 application backend for GLES 2 rendering,
touch and an on-screen keyboard, DevSound PCM playback, volume keys and
application paths. The SDK also exposes native guest helpers for threads,
private data paths, PCM and RemCon.

**Coverage remains incomplete.** Filesystem behavior depends on Open C.
Emulated TLS supports executable-owned objects. DevSound and Avkon features
depend on the selected firmware. This release has no physical-device
validation. Firmware and emulator state are distributed separately.
