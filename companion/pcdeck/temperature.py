"""Temperature di CPU e GPU, dalle fonti che non richiedono diritti di amministratore."""

import ctypes
import json
import urllib.request

_ADL_TEMPERATURE_CPU = 32
_ADL_TEMPERATURE_GPU = (28, 8)  # Grafica integrata, scheda dedicata.
_ADL_MAX_SENSORS = 256
_LHM_URL = "http://127.0.0.1:8085/data.json"


class _Sensor(ctypes.Structure):
    _fields_ = [("supported", ctypes.c_int), ("value", ctypes.c_int)]


class _SensorLog(ctypes.Structure):
    _fields_ = [("size", ctypes.c_int), ("sensors", _Sensor * _ADL_MAX_SENSORS)]


class AmdDriver:
    """Sensori dei processori AMD con grafica integrata, letti dal driver video (ADL)."""

    def __init__(self):
        self._dll = ctypes.WinDLL("atiadlxx.dll")
        allocate_type = ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_int)
        malloc = ctypes.cdll.msvcrt.malloc
        malloc.restype, malloc.argtypes = ctypes.c_void_p, [ctypes.c_size_t]
        self._allocate = allocate_type(malloc)  # ADL la usa in seguito: va conservata.
        self._context = ctypes.c_void_p()
        if self._dll.ADL2_Main_Control_Create(self._allocate, 1, ctypes.byref(self._context)):
            raise OSError("ADL non disponibile")
        count = ctypes.c_int()
        self._dll.ADL2_Adapter_NumberOfAdapters_Get(self._context, ctypes.byref(count))
        for self._adapter in range(count.value):
            if self.read() is not None:
                return
        raise OSError("il driver AMD non espone la temperatura della CPU")

    def read(self) -> int | None:
        return self._sensor(_ADL_TEMPERATURE_CPU)

    def read_gpu(self) -> int | None:
        return self._sensor(*_ADL_TEMPERATURE_GPU)

    def _sensor(self, *indexes: int) -> int | None:
        """Primo sensore disponibile tra quelli indicati."""
        log = _SensorLog(size=ctypes.sizeof(_SensorLog))
        if self._dll.ADL2_New_QueryPMLogData_Get(self._context, self._adapter, ctypes.byref(log)):
            return None
        for sensor in (log.sensors[index] for index in indexes):
            if sensor.supported and sensor.value > 0:
                return sensor.value
        return None


class LibreHardwareMonitor:
    """Server web locale di LibreHardwareMonitor, se l'utente lo ha attivato."""

    def __init__(self):
        if self.read() is None:
            raise OSError("LibreHardwareMonitor non attivo")

    def read(self) -> int | None:
        try:
            with urllib.request.urlopen(_LHM_URL, timeout=0.5) as response:
                return find_cpu_temperature(json.load(response))
        except (OSError, ValueError):
            return None

    def read_gpu(self) -> int | None:
        return None


def find_cpu_temperature(node: dict, in_cpu: bool = False) -> int | None:
    """Cerca la prima temperatura sotto un nodo CPU nell'albero dei sensori."""
    in_cpu = in_cpu or "cpu" in str(node.get("ImageURL", "")).lower()
    if in_cpu and node.get("Type") == "Temperature":
        try:
            return round(float(str(node["Value"]).split()[0].replace(",", ".")))
        except (KeyError, ValueError, IndexError):
            pass
    for child in node.get("Children", []):
        value = find_cpu_temperature(child, in_cpu)
        if value is not None:
            return value
    return None


def open_source():
    """Restituisce la prima fonte funzionante, o None."""
    for source in (AmdDriver, LibreHardwareMonitor):
        try:
            return source()
        except (OSError, AttributeError):
            continue
    return None
