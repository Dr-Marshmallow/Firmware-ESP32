"""Aggiunge `pio run -t upload_installer`: scrive nella scheda l'unità di installazione.

L'immagine viene creata da companion/build.py. Cambia di rado ed è grande, quindi
non viene riscritta a ogni caricamento del firmware.
"""

from pathlib import Path

from platformio.device.list.util import list_serial_ports

Import("env")  # noqa: F821  (fornito da PlatformIO)

IMAGE = Path(env.subst("$PROJECT_DIR")) / "companion/dist/installer.iso"  # noqa: F821


def partition_offset():
    table = Path(env.subst("$PROJECT_DIR")) / "partitions.csv"  # noqa: F821
    for line in table.read_text("utf-8").splitlines():
        fields = [field.strip() for field in line.split(",")]
        if fields[0] == "installer":
            return fields[3]
    raise SystemExit("Manca la partizione 'installer' in partitions.csv")


def upload(target, source, env):
    if not IMAGE.exists():
        print(f"Manca {IMAGE}: crealo con companion/build.py")
        return 1
    env.AutodetectUploadPort()
    ports = list_serial_ports()
    # Come per il firmware: la richiesta a 1200 baud fa passare la scheda al caricamento.
    env.TouchSerialPort("$UPLOAD_PORT", 1200)
    port = env.WaitForNewSerialPort(ports)
    return env.Execute(
        f'"$UPLOADER" --chip esp32s3 --port "{port}" --baud $UPLOAD_SPEED '
        f'write-flash {partition_offset()} "{IMAGE}"'
    )


env["INSTALLER_IMAGE"] = (partition_offset(), str(IMAGE))  # noqa: F821

env.AddCustomTarget(  # noqa: F821
    "upload_installer",
    None,
    upload,
    title="Upload installer",
    description="Scrive nella scheda l'installer di PC Deck",
)
