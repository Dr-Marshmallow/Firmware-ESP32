"""Ricava la versione del firmware da git e la passa al compilatore come FW_VERSION."""

import subprocess

# projenv vale solo per src/: una nuova versione non fa ricompilare le librerie.
Import("env", "projenv")  # noqa: F821  (forniti da PlatformIO)


def git_version():
    try:
        return subprocess.check_output(
            ["git", "describe", "--tags", "--always", "--dirty"],
            cwd=env.subst("$PROJECT_DIR"),  # noqa: F821
            stderr=subprocess.DEVNULL,
            text=True,
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "dev"


projenv.Append(CPPDEFINES=[("FW_VERSION", env.StringifyMacro(git_version()))])  # noqa: F821
