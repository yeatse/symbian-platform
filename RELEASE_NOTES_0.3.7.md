# Symbian SDK 0.3.7

This release fixes a cause of **Feature not supported** when launching
applications on first-generation Symbian^3 phones. Older loaders can mistake
the address adjustment on a C++ type information import for part of its
ordinal. They can also reject a valid import when the next ROM export is empty.

The EKA2 converter now requests the module version of known platform DLLs in
both executables and shared libraries. It preserves the original ordinals and
address adjustments. Inspection still reports plain DLL names and accepts
images built with previous SDKs. EKA1 images and custom DLL imports are
unchanged.

Rebuild applications with the updated converter and repackage them. The fix
does not supply APIs missing from older firmware.

**Coverage remains incomplete.** Compatibility was checked
statically against firmware images. No physical device was tested.
