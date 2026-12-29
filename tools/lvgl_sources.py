"""Esclude da LVGL i sorgenti per altre piattaforme e per funzioni non attive.

Sarebbero comunque file vuoti, perché disattivati in lv_conf.h, ma compilarli
allunga di molto la prima build. Se si attiva una di queste funzioni in
lv_conf.h va tolta la voce corrispondente da qui.
"""

Import("env")  # noqa: F821  (fornito da PlatformIO)

EXCLUDED = (
    "drivers",
    "draw/dma2d",
    "draw/espressif",
    "draw/eve",
    "draw/nanovg",
    "draw/nema_gfx",
    "draw/nxp",
    "draw/opengles",
    "draw/renesas",
    "draw/sdl",
    "draw/sifli",
    "draw/vg_lite",
    "libs/gltf",
    "libs/thorvg",
    "libs/vg_lite_driver",
)

for folder in EXCLUDED:
    env.AddBuildMiddleware(lambda node: None, f"*/lvgl/src/{folder}/*")  # noqa: F821
