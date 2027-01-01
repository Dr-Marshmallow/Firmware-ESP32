"""Adatta la compilazione dei test a Windows."""

import sys

Import("env")  # noqa: F821  (fornito da PlatformIO)

if sys.platform == "win32":
    # Collegamento statico: i test non dipendono dalle DLL di MinGW.
    env.Append(LINKFLAGS=["-static"])  # noqa: F821
    # PNGdec usa `uint`, che gli header di MinGW non definiscono.
    env.Append(CPPDEFINES=[("uint", "unsigned")])  # noqa: F821
