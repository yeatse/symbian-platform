"""Exercise repeated toolchain selection without requiring a target linker."""

import subprocess
from pathlib import Path

TOOLCHAIN = (
    Path(__file__).parents[1] / "toolchain/cmake/symbian-arm.cmake"
)


def test_reconfigure_fpu_flags(tmp_path):
    """Refresh SDK flags in an existing cache, preserving consumer flags."""
    (tmp_path / "CMakeLists.txt").write_text(
        """cmake_minimum_required(VERSION 3.28)
project(check NONE)
foreach(lang C CXX ASM)
  set(CMAKE_${lang}_FLAGS "-DKEEP ${CMAKE_${lang}_FLAGS_INIT} -g"
      CACHE STRING "Simulate flags initialized by CMake")
  file(WRITE "${CMAKE_BINARY_DIR}/${lang}.txt" "${CMAKE_${lang}_FLAGS}")
endforeach()
"""
    )
    build = tmp_path / "build"
    for profile in ("none", "vfpv2", "vfpv2", "none"):
        subprocess.run(
            [
                "cmake",
                "-S",
                str(tmp_path),
                "-B",
                str(build),
                "-G",
                "Ninja",
                f"-DCMAKE_TOOLCHAIN_FILE={TOOLCHAIN}",
                f"-DSYMBIAN_SDK_PREFIX={tmp_path}",
                f"-DSYMBIAN_TARGET_FPU={profile}",
                "-DCMAKE_LINKER=unused",
            ],
            check=True,
        )
        abi = "softfp" if profile == "vfpv2" else "soft"
        for lang in ("C", "CXX", "ASM"):
            flags = (build / f"{lang}.txt").read_text().split()
            assert flags[0] == "-DKEEP" and flags[-1] == "-g"
            assert flags.count(f"-mfpu={profile}") == 1
            assert flags.count(f"-mfloat-abi={abi}") == 1
