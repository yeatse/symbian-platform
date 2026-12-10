# Symbian SDK 0.3.3

The SDL3 application backend names its window group from the title the
application passes to `SDL_CreateWindow`. SDL assigns the window title only
after the backend has created the window, so the window group had no AppArc
name and the Avkon task switcher, opened by holding the Menu (Home) key, left the
application out.

**Coverage remains incomplete.** The task switcher fix was tested on a Nokia
808 PureView with one application. DevSound and Avkon features depend on the
selected firmware. Firmware and emulator state are distributed separately.
