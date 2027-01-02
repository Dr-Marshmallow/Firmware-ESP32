"""Brano in riproduzione sul PC, da qualsiasi programma che lo comunichi a Windows."""

import logging
import threading
from collections.abc import Callable
from dataclasses import dataclass

from . import jpeg
from .camera import Image
from .text import readable

log = logging.getLogger("pcdeck")

POLL_SECONDS = 1.0
COVER_SIDE = 40  # Pixel sulla scheda.
# La copertina può arrivare dopo il titolo, e all'inizio essere ancora quella precedente.
COVER_POLLS = 6
TEXT_LIMIT = 80


@dataclass(frozen=True)
class Track:
    playing: bool
    title: str = ""
    artist: str = ""


class Player:
    """Programma che Windows considera quello in riproduzione."""

    def __init__(self):
        from winrt.windows.media.control import (
            GlobalSystemMediaTransportControlsSessionManager as Manager,
        )
        from winrt.windows.media.control import (
            GlobalSystemMediaTransportControlsSessionPlaybackStatus as Status,
        )

        self._playing = Status.PLAYING
        self._manager = Manager.request_async().get()
        self._thumbnail = None

    def read(self) -> Track | None:
        session = self._manager.get_current_session()
        if session is None:
            return None
        properties = session.try_get_media_properties_async().get()
        self._thumbnail = properties.thumbnail
        playing = session.get_playback_info().playback_status == self._playing
        return Track(playing, properties.title, properties.artist or properties.album_artist)

    def read_cover(self) -> bytes | None:
        """Copertina originale del brano appena letto."""
        if self._thumbnail is None:
            return None
        return jpeg.read(self._thumbnail.open_read_async().get())


def shrink(picture: bytes) -> bytes:
    """Copertina quadrata, delle dimensioni con cui appare sulla scheda."""
    from winrt.windows.graphics.imaging import BitmapDecoder
    from winrt.windows.storage.streams import InMemoryRandomAccessStream

    stream = InMemoryRandomAccessStream()
    stream.write_async(picture).get()
    stream.seek(0)
    bitmap = BitmapDecoder.create_async(stream).get().get_software_bitmap_async().get()
    size = jpeg.cover(bitmap.pixel_width, bitmap.pixel_height, COVER_SIDE)
    return jpeg.encode(bitmap, size, square=COVER_SIDE)


class MediaMonitor:
    """Legge il brano in un proprio thread, solo mentre la scheda è collegata."""

    def __init__(self, open_player: Callable[[], Player] = Player, shrink=shrink):
        self._open = open_player
        self._shrink = shrink
        self._player: Player | None = None
        self._lock = threading.Lock()
        self._active = threading.Event()
        self._track: Track | None = None
        self._cover: Image | None = None
        self._picture: bytes | None = None
        self._polls = 0  # Letture della copertina fatte per questo brano.

    def start(self) -> None:
        threading.Thread(target=self._run, daemon=True).start()

    def set_active(self, active: bool) -> None:
        if active:
            self._active.set()
        else:
            self._active.clear()

    def message(self) -> dict:
        """Messaggio "track" per la scheda."""
        with self._lock:
            track = self._track
        if track is None:
            return {"t": "track"}
        return {
            "t": "track",
            "playing": track.playing,
            "title": readable(track.title, TEXT_LIMIT),
            "artist": readable(track.artist, TEXT_LIMIT),
        }

    def cover(self) -> Image | None:
        with self._lock:
            return self._cover

    def refresh(self) -> None:
        """Rilegge brano e copertina. Un programma che si chiude mentre lo si legge dà errore."""
        try:
            if self._player is None:
                self._player = self._open()
            track = self._player.read()
        except Exception as error:  # WinRT solleva tipi diversi.
            log.debug("Brano non disponibile: %s", error)
            self._player = track = None
        if track is not None and not track.title and not track.artist:
            track = None
        with self._lock:
            previous, self._track = self._track, track
            same = (
                previous
                and track
                and (previous.title, previous.artist)
                == (
                    track.title,
                    track.artist,
                )
            )
            if not same:
                self._cover = self._picture = None
                self._polls = 0
        if track is not None and self._polls < COVER_POLLS:
            self._polls += 1
            self._refresh_cover()

    def _refresh_cover(self) -> None:
        try:
            picture = self._player.read_cover()
            if not picture or picture == self._picture:
                return
            cover = Image(self._shrink(picture), cover=True)
        except Exception as error:
            log.debug("Copertina non disponibile: %s", error)
            return
        self._picture = picture
        with self._lock:
            self._cover = cover

    def _run(self) -> None:
        pause = threading.Event()
        while True:
            self._active.wait()
            self.refresh()
            pause.wait(POLL_SECONDS)
