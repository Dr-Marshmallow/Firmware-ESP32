"""Compila la pagina per provare il firmware nel browser, in web/dist.

Uso: python web/build.py
Richiede Emscripten (emcc nel PATH, o la cartella di emsdk in EMSDK) e le librerie scaricate da
PlatformIO con: pio pkg install -e native
"""

import os
import re
import shutil
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web"
BUILD = WEB / "build"
DIST = WEB / "dist"
LIBRARIES = ROOT / ".pio/libdeps/native"
LVGL = LIBRARIES / "lvgl/src"

# Parti di LVGL per altre piattaforme, le stesse di tools/lvgl_sources.py.
EXCLUDED = re.findall(
    r'^    "(.+)",$', (ROOT / "tools/lvgl_sources.py").read_text(encoding="utf8"), re.MULTILINE
)
PAGE = ("index.html", "style.css", "simulator.js")
LICENSES = (
    "LVGL", "ArduinoJson", "JPEGDEC", "PNGdec", "zlib", "Montserrat", "FontAwesome",
    "BricolageGrotesque", "SairaSemiCondensed", "Overpass", "Jersey",
)  # fmt: skip
# Licenze di ciò che Emscripten aggiunge al programma.
TOOLCHAIN_LICENSES = {
    "Emscripten": "LICENSE",
    "musl": "system/lib/libc/musl/COPYRIGHT",
    "libc++": "system/lib/libcxx/LICENSE.TXT",
}


def find_emcc():
    folder = os.environ.get("EMSDK")
    paths = [Path(folder) / "upstream/emscripten"] if folder else []
    for path in paths:
        for name in ("emcc.exe", "emcc.bat", "emcc"):
            if (path / name).exists():
                return path / name
    found = shutil.which("emcc")
    if not found:
        sys.exit("Emscripten non trovato: vedi docs/simulatore.md")
    return Path(found).resolve()


def version():
    command = ["git", "describe", "--tags", "--always"]
    result = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
    return result.stdout.strip() or "dev"


def sources():
    yield WEB / "main.cpp"
    for path in sorted((ROOT / "lib").rglob("*")):
        if path.suffix in (".c", ".cpp"):
            yield path
    for path in sorted(LVGL.rglob("*.c")):
        name = path.relative_to(LVGL).as_posix()
        if not any(name.startswith(folder + "/") for folder in EXCLUDED):
            yield path
    yield LIBRARIES / "JPEGDEC/src/JPEGDEC.cpp"
    yield LIBRARIES / "PNGdec/src/PNGdec.cpp"
    yield from sorted((LIBRARIES / "PNGdec/src").glob("*.c"))


def up_to_date(output):
    """Vero se l'oggetto è più recente di tutti i file da cui dipende."""
    rules = output.with_suffix(".d")
    if not output.exists() or not rules.exists():
        return False
    text = rules.read_text(encoding="utf8").replace("\\\n", " ").split(": ", 1)[1]
    names = re.findall(r"(?:\\ |\S)+", text)
    built = output.stat().st_mtime
    for name in names:
        path = Path(name.replace("\\ ", " "))
        if not path.exists() or path.stat().st_mtime > built:
            return False
    return True


def main():
    if not LVGL.exists():
        sys.exit("Librerie mancanti: esegui prima 'pio pkg install -e native'")
    emcc = find_emcc()
    folders = [ROOT / "include", LIBRARIES / "lvgl", LIBRARIES / "ArduinoJson/src"]
    folders += [LIBRARIES / "JPEGDEC/src", LIBRARIES / "PNGdec/src"]
    folders += sorted((ROOT / "lib").glob("*/src"))
    flags = ["-O2", "-DLV_CONF_INCLUDE_SIMPLE", "-D__LINUX__", "-DPNG_MAX_BUFFERED_PIXELS=32832"]
    flags += [f"-I{folder}" for folder in folders]

    def compile_file(source):
        output = (BUILD / source.relative_to(ROOT).as_posix().replace("/", "_")).with_suffix(
            source.suffix + ".o"
        )
        command = [emcc, "-c", source, "-o", output, "-MMD", "-MF", output.with_suffix(".d")]
        command += flags
        if source.suffix == ".cpp":
            command.append("-std=gnu++17")
        if source.name == "main.cpp":
            command.append(f'-DFW_VERSION="{version()}"')
        elif up_to_date(output):
            return output
        if LIBRARIES in source.parents:
            command.append("-w")
        else:
            command += ["-Wall", "-Wextra"]
        subprocess.run(command, check=True)
        return output

    BUILD.mkdir(exist_ok=True)
    with ThreadPoolExecutor(os.cpu_count()) as pool:
        objects = list(pool.map(compile_file, sources()))

    shutil.rmtree(DIST, ignore_errors=True)
    DIST.mkdir(exist_ok=True)
    # I percorsi passano da un file: su Windows la riga di comando sarebbe troppo lunga.
    names = BUILD / "objects.rsp"
    names.write_text("\n".join(f'"{path.as_posix()}"' for path in objects), encoding="utf8")
    command = [emcc, f"@{names}", "-O2", "-o", DIST / "firmware.js"]
    command += ["-sDEFAULT_TO_CXX", "-sALLOW_MEMORY_GROWTH", "-sENVIRONMENT=web"]
    command += ["-sSTACK_SIZE=262144"]
    command += ["-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAP16,stringToNewUTF8"]
    command += ["-sEXPORTED_FUNCTIONS=_main,_free"]
    command += ["--embed-file", f"{ROOT / 'test/data/sd'}@/sdcard"]
    subprocess.run(command, check=True)

    for name in PAGE:
        shutil.copy(WEB / name, DIST)
    texts = [(name, ROOT / f"licenses/{name}.txt") for name in LICENSES]
    texts += [(name, emcc.parent / path) for name, path in TOOLCHAIN_LICENSES.items()]
    texts.insert(0, ("Firmware", ROOT / "LICENSE"))
    with open(DIST / "licenze.txt", "w", encoding="utf8", newline="\n") as output:
        for name, path in texts:
            output.write(f"===== {name} =====\n\n{path.read_text(encoding='utf8')}\n\n")
    print(f"Pagina pronta in {DIST}")


if __name__ == "__main__":
    main()
