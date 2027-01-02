"""Invio delle immagini alla scheda, a pezzi e al ritmo con cui le riceve."""

import base64
import time

from .camera import Image

CHUNK = 720  # Byte per messaggio: in base64 la riga resta sotto il limite del protocollo.
WINDOW = 8 * CHUNK  # Byte inviati senza conferma: la scheda ha spazio per questi.
RETRY_SECONDS = 1.0
GIVE_UP_SECONDS = 5.0


class Transfer:
    """Una immagine alla volta. La scheda conferma quanti byte ha ricevuto."""

    def __init__(self):
        self._id = 0
        self._image: Image | None = None
        self.delivered: Image | None = None  # L'ultima arrivata per intero.
        self._sent = self._confirmed = 0
        self._progress = self._retry = 0.0

    @property
    def busy(self) -> bool:
        return self._image is not None

    @property
    def sending_cover(self) -> bool:
        return self._image is not None and self._image.cover

    def start(self, image: Image) -> list[dict]:
        self._id += 1
        self._image = image
        self._confirmed = 0
        self._progress = time.monotonic()
        return self._resend()

    def confirm(self, image_id, received) -> list[dict]:
        """La scheda ha ricevuto i primi `received` byte: ne seguono altri."""
        if not self._image or image_id != self._id or isinstance(received, bool):
            return []
        if not isinstance(received, int) or not self._confirmed < received <= self._sent:
            return []
        self._confirmed = received
        self._progress = self._retry = time.monotonic()
        if received == len(self._image.data):
            self.delivered, self._image = self._image, None
            return []
        return self._next()

    def check(self) -> list[dict]:
        """Riprende dall'ultima conferma se la scheda non risponde, poi rinuncia."""
        now = time.monotonic()
        if not self._image or now - self._retry < RETRY_SECONDS:
            return []
        if now - self._progress >= GIVE_UP_SECONDS:
            self._image = None
            return []
        return self._resend()

    def cancel(self) -> None:
        self._image = None

    def _resend(self) -> list[dict]:
        self._retry = time.monotonic()
        self._sent = self._confirmed
        messages = []
        if self._confirmed == 0:
            header = {"t": "image", "id": self._id, "size": len(self._image.data)}
            if self._image.name:
                header["photo"] = self._image.name
            if self._image.cover:
                header["cover"] = True
            messages.append(header)
        return messages + self._next()

    def _next(self) -> list[dict]:
        messages = []
        end = min(self._confirmed + WINDOW, len(self._image.data))
        while self._sent < end:
            chunk = self._image.data[self._sent : min(self._sent + CHUNK, end)]
            messages.append(
                {
                    "t": "data",
                    "id": self._id,
                    "at": self._sent,
                    "v": base64.b64encode(chunk).decode(),
                }
            )
            self._sent += len(chunk)
        return messages
