"""Check the optimized math entry points shipped in the ARM archives."""

import os
import subprocess
from pathlib import Path

import pytest


@pytest.mark.parametrize("arch", ["armv5t", "armv6"])
def test_packaged_math_functions_have_code(arch):
    """Catch recursive libc++ overloads optimized into zero-byte functions."""
    prefix = os.environ.get("SYMBIAN_APP_SDK")
    if not prefix:
        pytest.skip("Set SYMBIAN_APP_SDK to the packaged SDK")
    sdk = Path(prefix)
    libraries = list((sdk / "lib" / arch).glob("libsymbian_guest_runtime*.a"))
    assert libraries
    for library in libraries:
        output = subprocess.check_output(
            [sdk / "bin/llvm-nm", "-S", library], text=True
        )
        symbols = output.split("math_c.cc.obj:\n", 1)[1].split("\n\n", 1)[0]
        sizes = {}
        for line in symbols.splitlines():
            parts = line.split()
            if len(parts) == 4 and parts[2] in ("T", "W"):
                sizes[parts[3]] = int(parts[1], 16)
        assert {"log2", "log2f", "log2l", "fmal", "scalbnl"} <= sizes.keys()
        assert all(sizes.values()), (library, sizes)


def test_vfp_math_selection(tmp_path):
    """Check VFP selection, OpenC fallbacks and live-section elimination."""
    prefix = os.environ.get("SYMBIAN_APP_SDK")
    if not prefix:
        pytest.skip("Set SYMBIAN_APP_SDK to the packaged SDK")
    sdk = Path(prefix)
    cmake = sdk / "bin/cmake"
    (tmp_path / "CMakeLists.txt").write_text(
        """cmake_minimum_required(VERSION 3.28)
project(math_selection LANGUAGES CXX ASM)
include(SymbianApp)
symbian_add_executable(math_selection app.cc)
"""
    )
    (tmp_path / "app.cc").write_text(
        """#include <cmath>
volatile float value = 0.875f;
int main() {
  float x = value;
  value = std::sqrt(x) + std::floor(x) + std::sin(x) + std::exp2(x);
  return 0;
}
"""
    )
    for profile in ("none", "vfpv2"):
        build = tmp_path / profile
        subprocess.run(
            [
                cmake,
                "-S",
                tmp_path,
                "-B",
                build,
                "-G",
                "Ninja",
                f"-DCMAKE_MAKE_PROGRAM={sdk}/bin/ninja",
                f"-DCMAKE_TOOLCHAIN_FILE={sdk}/cmake/symbian-arm.cmake",
                f"-DSYMBIAN_SDK_PREFIX={sdk}",
                "-DSYMBIAN_TARGET_ARCH=armv6",
                f"-DSYMBIAN_TARGET_FPU={profile}",
            ],
            check=True,
        )
        subprocess.run([cmake, "--build", build], check=True)
        output = subprocess.check_output(
            [sdk / "bin/llvm-nm", "-S", build / "math_selection.elf"],
            text=True,
        )
        assert "__real_" not in output
        assert "__wrap_acosf" not in output
        for name in ("sqrtf", "floorf", "sinf", "exp2f"):
            assert (f"__wrap_{name}" in output) == (profile == "vfpv2")
        assert " U sqrtf" in output
