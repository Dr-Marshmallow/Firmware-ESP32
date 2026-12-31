"""Uso della GPU, dai contatori di Windows che usa anche Gestione attività."""

import ctypes
from ctypes import wintypes

_COUNTER = r"\GPU Engine(*)\Utilization Percentage"
_FORMAT = 0x00000200 | 0x00008000  # PDH_FMT_DOUBLE | PDH_FMT_NOCAP100
_MORE_DATA = 0x800007D2


class _Value(ctypes.Structure):
    _fields_ = [("status", wintypes.DWORD), ("value", ctypes.c_double)]


class _Item(ctypes.Structure):
    _fields_ = [("name", wintypes.LPWSTR), ("data", _Value)]


class GpuLoad:
    """Funziona con ogni marca di GPU e senza diritti di amministratore."""

    def __init__(self):
        self._pdh = ctypes.WinDLL("pdh.dll")
        for name in (
            "PdhOpenQueryW",
            "PdhAddEnglishCounterW",
            "PdhCollectQueryData",
            "PdhGetFormattedCounterArrayW",
        ):
            getattr(self._pdh, name).restype = wintypes.DWORD
        self._query, self._counter = wintypes.HANDLE(), wintypes.HANDLE()
        _check(self._pdh.PdhOpenQueryW(None, None, ctypes.byref(self._query)))
        _check(
            self._pdh.PdhAddEnglishCounterW(
                self._query, _COUNTER, None, ctypes.byref(self._counter)
            )
        )
        # Ogni valore è la media dalla lettura precedente: la prima serve da riferimento.
        _check(self._pdh.PdhCollectQueryData(self._query))

    def read(self) -> int | None:
        _check(self._pdh.PdhCollectQueryData(self._query))
        size, count = wintypes.DWORD(), wintypes.DWORD()
        arguments = (self._counter, _FORMAT, ctypes.byref(size), ctypes.byref(count))
        status = self._pdh.PdhGetFormattedCounterArrayW(*arguments, None)
        if status != _MORE_DATA:
            _check(status)
            return None
        buffer = ctypes.create_string_buffer(size.value)
        _check(self._pdh.PdhGetFormattedCounterArrayW(*arguments, buffer))
        items = (_Item * count.value).from_buffer(buffer)
        # Uno stato maggiore di 1 indica un processo appena aperto o chiuso.
        return busiest_engine((i.name, i.data.value) for i in items if i.data.status <= 1)


def busiest_engine(samples) -> int | None:
    """Somma i processi di ogni motore (3D, video...) e restituisce il più occupato.

    I nomi hanno la forma pid_1234_luid_0x0_0x103CD_phys_0_eng_0_engtype_3D.
    """
    engines: dict[str, float] = {}
    for name, value in samples:
        engine = name.partition("_luid_")[2]
        engines[engine] = engines.get(engine, 0.0) + value
    return min(100, round(max(engines.values()))) if engines else None


def open_load() -> GpuLoad | None:
    try:
        return GpuLoad()
    except (OSError, AttributeError):
        return None


def _check(status: int) -> None:
    if status:
        raise OSError(f"contatori della GPU non disponibili (0x{status:08X})")
