"""Aggiunge `pio run -t merge`: un solo file da scrivere all'indirizzo 0x0.

Unisce bootloader, tabella delle partizioni, selettore OTA e firmware, così per
installarlo non serve PlatformIO. Scriverlo azzera le impostazioni salvate.
"""

Import("env")  # noqa: F821  (fornito da PlatformIO)

OUTPUT = "$BUILD_DIR/firmware-merged.bin"


def merge(target, source, env):
    images = [part for image in env["FLASH_EXTRA_IMAGES"] for part in image]
    images += ["$ESP32_APP_OFFSET", "$BUILD_DIR/${PROGNAME}.bin"]
    command = ["$UPLOADER", "--chip", "esp32s3", "merge-bin", "-o", OUTPUT, *images]
    return env.Execute(" ".join(f'"{env.subst(part)}"' for part in command))


env.AddCustomTarget(  # noqa: F821
    "merge",
    "$BUILD_DIR/${PROGNAME}.bin",
    merge,
    title="Merge firmware",
    description="Crea un unico file con tutto il firmware",
)
