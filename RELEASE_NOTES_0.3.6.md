# Symbian SDK 0.3.6

`WindowSurfaceOptions::prefer_landscape`, and `LANDSCAPE` of
`symbian_configure_sdl3_app`, now turn the phone to landscape. The request to
Avkon did not name a status pane layout, and the system passes over such window
groups, so the window stayed in portrait and programs had to draw a rotated
picture.

The SDL3 application backend creates its EGL surface again when the window
changes its shape.

Rebuild applications to get both fixes. A window can still open in portrait
and turn a moment later, reported by `kDisplayChanged`. Programs with their own
`GlesWindowContext` have to call `RefreshSurface` then.

**Coverage remains incomplete.** The same request was checked on a Nokia 808
PureView in another program; this release was run in the emulator only.
DevSound and Avkon features depend on the selected firmware. Firmware and
emulator state are distributed separately.
