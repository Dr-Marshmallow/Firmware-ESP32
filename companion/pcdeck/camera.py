"""Webcam del PC, usata dalla sezione Fotocamera della scheda.

Resta accesa solo mentre la scheda la chiede: se smette di chiederla, per esempio perché viene
scollegata, si spegne da sola.
"""

import logging
import threading
import time
from collections.abc import Callable
from dataclasses import dataclass
from datetime import datetime

log = logging.getLogger("pcdeck")

KEEP_SECONDS = 3.0  # Da quanto tempo, al massimo, la scheda deve averla chiesta.
FRAME_SECONDS = 2.0  # Oltre, senza immagini, la webcam non funziona.
OPEN_SECONDS = 10.0
# Il massimo che la scheda mostra alla risoluzione originale.
MAX_WIDTH, MAX_HEIGHT = 1920, 1080
MIN_RATE = 15
# Foto leggere: la scheda le riceve e le apre prima, e ingrandite quattro volte restano nitide.
PHOTO_BOX = (1280, 720)
PHOTO_QUALITY = 0.8  # Da 0 a 1; quella predefinita di Windows è 0.9.
UNAVAILABLE = "Webcam non disponibile"


@dataclass(frozen=True)
class Image:
    """Immagine JPG: una foto, se ha un nome, oppure un fotogramma dell'anteprima."""

    data: bytes
    name: str = ""


def fit(width: int, height: int, box: tuple[int, int]) -> tuple[int, int]:
    """Dimensioni più grandi che stanno in `box` senza deformare l'immagine."""
    scale = min(box[0] / width, box[1] / height, 1)
    return max(1, round(width * scale)), max(1, round(height * scale))


class Webcam:
    """Prima webcam a colori di Windows, aperta finché non si chiama close()."""

    def __init__(self):
        from winrt.windows.media.capture import (
            MediaCapture,
            MediaCaptureInitializationSettings,
            MediaCaptureMemoryPreference,
            StreamingCaptureMode,
        )
        from winrt.windows.media.capture.frames import (
            MediaFrameReaderAcquisitionMode,
            MediaFrameReaderStartStatus,
            MediaFrameSourceGroup,
            MediaFrameSourceKind,
        )

        def is_color(info) -> bool:
            return info.source_kind == MediaFrameSourceKind.COLOR  # Non quella a infrarossi.

        groups = MediaFrameSourceGroup.find_all_async().get()
        group = next((g for g in groups if any(map(is_color, g.source_infos))), None)
        if group is None:
            raise OSError("nessuna webcam")
        settings = MediaCaptureInitializationSettings()
        settings.source_group = group
        settings.streaming_capture_mode = StreamingCaptureMode.VIDEO
        settings.memory_preference = MediaCaptureMemoryPreference.CPU
        self._capture = MediaCapture()
        self._reader = None
        try:
            self._capture.initialize_async(settings).get()
            source = next(s for s in self._capture.frame_sources.values() if is_color(s.info))
            if chosen := best_format(source.supported_formats):
                source.set_format_async(chosen).get()
            self._reader = self._capture.create_frame_reader_async(source, "NV12").get()
            self._reader.acquisition_mode = MediaFrameReaderAcquisitionMode.REALTIME
            status = self._reader.start_async().get()
            if status != MediaFrameReaderStartStatus.SUCCESS:
                raise OSError(f"la webcam non parte: {status}")
        except BaseException:
            self.close()
            raise

    def read(self):
        """Ultimo fotogramma non ancora letto, o None."""
        frame = self._reader.try_acquire_latest_frame()
        if frame is None:
            return None
        video = frame.video_media_frame
        return video.software_bitmap if video else None

    @staticmethod
    def encode(bitmap, box: tuple[int, int], quality: float = 0.9) -> bytes:
        """Converte un fotogramma in JPG, rimpicciolito per stare in `box`."""
        from winrt.windows.foundation import PropertyType, PropertyValue
        from winrt.windows.graphics.imaging import (
            BitmapAlphaMode,
            BitmapEncoder,
            BitmapInterpolationMode,
            BitmapPixelFormat,
            BitmapPropertySet,
            BitmapTypedValue,
            SoftwareBitmap,
        )
        from winrt.windows.storage.streams import (
            Buffer,
            InMemoryRandomAccessStream,
            InputStreamOptions,
        )

        stream = InMemoryRandomAccessStream()
        options = BitmapPropertySet()
        options["ImageQuality"] = BitmapTypedValue(
            PropertyValue.create_single(quality), PropertyType.SINGLE
        )
        encoder = BitmapEncoder.create_async(BitmapEncoder.jpeg_encoder_id, stream, options).get()
        encoder.set_software_bitmap(
            SoftwareBitmap.convert(bitmap, BitmapPixelFormat.BGRA8, BitmapAlphaMode.IGNORE)
        )
        width, height = fit(bitmap.pixel_width, bitmap.pixel_height, box)
        encoder.bitmap_transform.scaled_width = width
        encoder.bitmap_transform.scaled_height = height
        encoder.bitmap_transform.interpolation_mode = BitmapInterpolationMode.FANT
        encoder.flush_async().get()
        stream.seek(0)
        buffer = Buffer(stream.size)
        stream.read_async(buffer, stream.size, InputStreamOptions.NONE).get()
        return bytes(memoryview(buffer))

    def close(self) -> None:
        if self._reader:
            self._reader.close()
        self._capture.close()


def best_format(formats):
    """Formato con più pixel tra quelli fluidi che la scheda può mostrare per intero."""

    def size(item) -> int:
        return item.video_format.width * item.video_format.height

    usable = [
        item
        for item in formats
        if item.video_format.width <= MAX_WIDTH
        and item.video_format.height <= MAX_HEIGHT
        and item.frame_rate.numerator >= MIN_RATE * item.frame_rate.denominator
    ]
    return max(usable, key=size, default=None)


class Camera:
    """Tiene accesa la webcam in un proprio thread e prepara una immagine alla volta."""

    def __init__(self, open_webcam: Callable[[], Webcam] = Webcam):
        self._open = open_webcam
        self._change = threading.Condition()
        self._thread: threading.Thread | None = None
        self._box = (1, 1)
        self._wanted_until = 0.0
        self._shoot = False
        self._preview: Image | None = None
        self._photo: Image | None = None
        self._error: str | None = None

    def preview(self, width: int, height: int) -> None:
        """Chiede l'anteprima, che va richiesta di nuovo prima di KEEP_SECONDS."""
        with self._change:
            self._box = (width, height)
            self._wanted_until = time.monotonic() + KEEP_SECONDS
            if self._thread is None:
                self._thread = threading.Thread(target=self._run, daemon=True)
                self._thread.start()

    def shoot(self) -> None:
        """Scatta una foto, se la webcam è accesa."""
        with self._change:
            self._shoot = self._thread is not None

    def stop(self) -> None:
        with self._change:
            self._wanted_until = 0.0
            self._shoot = False
            self._preview = self._photo = self._error = None
            self._change.notify_all()

    def take(self) -> Image | None:
        """Prossima immagine da inviare: prima la foto, poi l'anteprima più recente."""
        with self._change:
            image = self._photo or self._preview
            if self._photo:
                self._photo = None
            else:
                self._preview = None
            self._change.notify_all()
            return image

    def take_error(self) -> str | None:
        """Nuovo esito dell'apertura: un errore, oppure "" se la webcam funziona."""
        with self._change:
            error, self._error = self._error, None
            return error

    def _wanted(self) -> bool:
        return time.monotonic() < self._wanted_until

    def _run(self) -> None:
        webcam = None
        try:
            webcam = self._open()
            self._capture(webcam)
        except Exception as error:  # WinRT solleva tipi diversi a seconda del driver.
            log.warning("Webcam: %s", error)
            with self._change:
                self._error = UNAVAILABLE
                # La prossima richiesta riprova, ma non subito.
                self._change.wait_for(lambda: not self._wanted(), timeout=KEEP_SECONDS)
        finally:
            if webcam:
                webcam.close()
            with self._change:
                self._thread = None
                self._shoot = False

    def _capture(self, webcam: Webcam) -> None:
        working = False
        last_frame = time.monotonic()
        while True:
            with self._change:
                # Un'anteprima non ancora ritirata basta: inutile prepararne altre.
                self._change.wait_for(
                    lambda: not self._wanted() or self._shoot or self._preview is None,
                    timeout=0.1,
                )
                if not self._wanted():
                    return
                shoot, box = self._shoot, self._box
                if not shoot and self._preview is not None:
                    last_frame = time.monotonic()
                    continue
            bitmap = webcam.read()
            if bitmap is None:
                if time.monotonic() - last_frame > (FRAME_SECONDS if working else OPEN_SECONDS):
                    raise OSError("non arrivano immagini")
                time.sleep(0.01)
                continue
            last_frame = time.monotonic()
            image = (
                Image(
                    webcam.encode(bitmap, PHOTO_BOX, PHOTO_QUALITY),
                    datetime.now().strftime("%Y-%m-%d %H.%M.%S"),
                )
                if shoot
                else Image(webcam.encode(bitmap, box))
            )
            with self._change:
                if not self._wanted():
                    return
                if not working:
                    working, self._error = True, ""
                if shoot:
                    self._photo, self._shoot = image, False
                else:
                    self._preview = image
