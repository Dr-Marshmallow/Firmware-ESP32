"""Crea il programma per Windows e l'unità di installazione contenuta nella scheda.

Da eseguire su Windows, con requirements-build.txt installato:

    .venv\\Scripts\\python build.py

Produce in `dist` il file "Installa-PC-Deck.exe" e `installer.iso`, che
`pio run -t upload_installer` scrive nella scheda.
"""

import io
import subprocess
from pathlib import Path

import pycdlib
import PyInstaller.__main__

ROOT = Path(__file__).resolve().parent
DIST, WORK = ROOT / "dist", ROOT / "build"
EXECUTABLE = DIST / "Installa-PC-Deck.exe"  # Senza spazi: autorun.inf non li accetta.
ISO = DIST / "installer.iso"
# Dimensione della partizione `installer` in partitions.csv.
ISO_MAX_BYTES = 0x9C0000
VOLUME = "PC_DECK"

AUTORUN = f"""[autorun]
open={EXECUTABLE.name}
icon={EXECUTABLE.name}
label=PC Deck
action=Installa PC Deck
"""

README = f"""PC Deck

Questa unità si trova nella scheda ESP32 e contiene il programma che la collega
al PC. Per installarlo apri "{EXECUTABLE.name}" e conferma.

L'unità scompare quando PC Deck è collegato alla scheda.
"""

VERSION_FILE = """VSVersionInfo(
  ffi=FixedFileInfo(filevers=(0, 0, 0, 0), prodvers=(0, 0, 0, 0)),
  kids=[
    StringFileInfo([StringTable("041004B0", [
      StringStruct("FileDescription", "PC Deck"),
      StringStruct("ProductName", "PC Deck"),
      StringStruct("ProductVersion", "{version}")])]),
    VarFileInfo([VarStruct("Translation", [0x0410, 1200])])
  ]
)
"""


def git_version() -> str:
    try:
        return subprocess.check_output(
            ["git", "describe", "--tags", "--always", "--dirty"], cwd=ROOT, text=True
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return "dev"


def build_executable() -> None:
    WORK.mkdir(exist_ok=True)
    version_file = WORK / "version.txt"
    version_file.write_text(VERSION_FILE.format(version=git_version()), encoding="utf-8")
    PyInstaller.__main__.run(
        [
            str(ROOT / "pcdeck_app.py"),
            "--onefile",
            "--windowed",
            "--noconfirm",
            "--clean",
            "--log-level=WARN",
            f"--name={EXECUTABLE.stem}",
            f"--paths={ROOT}",
            f"--icon={ROOT / 'pcdeck/icons/on.ico'}",
            f"--version-file={version_file}",
            f"--add-data={ROOT / 'pcdeck/icons'};pcdeck/icons",
            f"--add-data={ROOT / 'config.example.toml'};.",
            "--exclude-module=tkinter",
            "--exclude-module=unittest",
            # Crittografia di rete, mai usata: da sola occupa un quarto dell'installer.
            "--exclude-module=ssl",
            "--exclude-module=_ssl",
            "--exclude-module=_hashlib",
            f"--distpath={DIST}",
            f"--workpath={WORK}",
            f"--specpath={WORK}",
        ]
    )


def build_iso() -> None:
    iso = pycdlib.PyCdlib()
    iso.new(interchange_level=3, joliet=3, vol_ident=VOLUME)
    # Nomi brevi per ISO 9660, nomi completi per Joliet, che è ciò che usa Windows.
    for short, name, content in (
        ("SETUP.EXE", EXECUTABLE.name, EXECUTABLE.read_bytes()),
        ("AUTORUN.INF", "autorun.inf", AUTORUN.replace("\n", "\r\n").encode("ascii")),
        ("README.TXT", "Leggimi.txt", README.replace("\n", "\r\n").encode("utf-8-sig")),
    ):
        iso.add_fp(io.BytesIO(content), len(content), f"/{short};1", joliet_path=f"/{name}")
    iso.write(str(ISO))
    iso.close()
    size = ISO.stat().st_size
    if size > ISO_MAX_BYTES:
        raise SystemExit(f"{ISO.name} occupa {size} byte, il massimo è {ISO_MAX_BYTES}")
    print(f"{ISO.name}: {size} byte, {size * 100 // ISO_MAX_BYTES}% dello spazio")


if __name__ == "__main__":
    build_executable()
    build_iso()
