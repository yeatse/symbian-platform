# Symbian SDK 0.3.5

`User::SetExceptionHandler` works in programs built with the SDK. The startup
code took the entry of the kernel after a fault for an error and ended the
program with a `USER 0` panic. It now calls the handler like the original
`uc_exe`, and the thread goes on with the registers that the handler leaves in
the frame.

The fix is in the startup code that is linked into each program, so rebuild
applications to get it.

**Coverage remains incomplete.** Access faults were caught and continued on a
Nokia 808 PureView and in the emulator. Other kinds of exceptions were not
tested on a phone. DevSound and Avkon features depend on the selected
firmware. Firmware and emulator state are distributed separately.
