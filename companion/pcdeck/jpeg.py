"""Immagini JPG per la scheda, preparate da Windows."""


def fit(width: int, height: int, box: tuple[int, int]) -> tuple[int, int]:
    """Dimensioni più grandi che stanno in `box` senza deformare l'immagine."""
    scale = min(box[0] / width, box[1] / height, 1)
    return max(1, round(width * scale)), max(1, round(height * scale))


def cover(width: int, height: int, side: int) -> tuple[int, int]:
    """Dimensioni più piccole che coprono un quadrato di lato `side`."""
    scale = side / min(width, height)
    return max(side, round(width * scale)), max(side, round(height * scale))


def encode(bitmap, size: tuple[int, int], quality: float = 0.9, square: int = 0) -> bytes:
    """Converte in JPG delle dimensioni `size`, di cui tiene il quadrato centrale se richiesto."""
    from winrt.windows.foundation import PropertyType, PropertyValue
    from winrt.windows.graphics.imaging import (
        BitmapAlphaMode,
        BitmapBounds,
        BitmapEncoder,
        BitmapInterpolationMode,
        BitmapPixelFormat,
        BitmapPropertySet,
        BitmapTypedValue,
        SoftwareBitmap,
    )
    from winrt.windows.storage.streams import InMemoryRandomAccessStream

    stream = InMemoryRandomAccessStream()
    options = BitmapPropertySet()
    options["ImageQuality"] = BitmapTypedValue(
        PropertyValue.create_single(quality), PropertyType.SINGLE
    )
    encoder = BitmapEncoder.create_async(BitmapEncoder.jpeg_encoder_id, stream, options).get()
    encoder.set_software_bitmap(
        SoftwareBitmap.convert(bitmap, BitmapPixelFormat.BGRA8, BitmapAlphaMode.IGNORE)
    )
    transform = encoder.bitmap_transform
    transform.scaled_width, transform.scaled_height = size
    transform.interpolation_mode = BitmapInterpolationMode.FANT
    if square:
        left, top = ((side - square) // 2 for side in size)
        transform.bounds = BitmapBounds(left, top, square, square)
    encoder.flush_async().get()
    stream.seek(0)
    return read(stream)


def read(stream) -> bytes:
    """Contenuto di un flusso di Windows, dalla posizione attuale."""
    from winrt.windows.storage.streams import Buffer, InputStreamOptions

    buffer = Buffer(stream.size)
    stream.read_async(buffer, stream.size, InputStreamOptions.NONE).get()
    return bytes(memoryview(buffer))
