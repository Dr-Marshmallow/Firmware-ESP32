"""Su Windows collega i test in modo statico, così non dipendono dalle DLL di MinGW."""

import sys

Import("env")  # noqa: F821  (fornito da PlatformIO)

if sys.platform == "win32":
    env.Append(LINKFLAGS=["-static"])  # noqa: F821
