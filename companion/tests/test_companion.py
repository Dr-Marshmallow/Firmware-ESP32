import base64
import ctypes
import hashlib
import json
import os
import subprocess
import tempfile
import time
import unittest
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
from pathlib import Path
from types import SimpleNamespace
from unittest import mock
from xml.etree import ElementTree

import serial

from pcdeck import (
    actions,
    claude_alerts,
    claude_usage,
    config,
    controls,
    editor,
    foreground,
    gpu,
    installer,
    jpeg,
    keyboard,
    launcher,
    media,
    protocol,
    temperature,
    tray,
)
from pcdeck.camera import (
    PHOTO_BOX,
    PHOTO_QUALITY,
    Camera,
    Image,
    Webcam,
    best_format,
)
from pcdeck.service import Control, Service
from pcdeck.text import readable
from pcdeck.transfer import WINDOW, Transfer

NOW = datetime(2026, 12, 29, 15, 24)

# Testo reale di /usage, Claude Code 2.1.323.
USAGE = """You are currently using your subscription to power your Claude Code usage

Current session: 6% used \u00b7 resets Dec 29, 7:50pm (Europe/Rome)
Current week (all models): 3% used \u00b7 resets Jan 3, 2027, 10am (Europe/Rome)

What's contributing to your usage?
"""


class ForegroundTest(unittest.TestCase):
    OLD, USED, NEW = 1, 2, 3

    def setUp(self):
        self.front = self.USED
        self.windows = [self.USED, self.OLD]
        user32 = self.replace("_user32")
        user32.GetForegroundWindow.side_effect = lambda: self.front
        user32.SetForegroundWindow.side_effect = lambda window: setattr(self, "front", window)
        self.raised = user32.SetForegroundWindow
        self.replace("_app_windows").side_effect = lambda: list(self.windows)
        self.sleep = self.replace("time").sleep
        foreground.time.monotonic.side_effect = iter(range(100)).__next__

    def replace(self, name):
        patch = mock.patch.object(foreground, name)
        self.addCleanup(patch.stop)
        return patch.start()

    def launch(self, opening):
        """Avvia un programma che fa `opening` mentre se ne aspetta la finestra."""
        self.sleep.side_effect = lambda _: opening()
        foreground.Foreground().raise_new_window().join(timeout=5)

    def test_raises_a_window_opened_behind(self):
        self.launch(lambda: self.windows.append(self.NEW))
        self.raised.assert_called_once_with(self.NEW)

    def test_respects_a_window_already_in_front(self):
        self.launch(lambda: setattr(self, "front", self.OLD))
        self.raised.assert_not_called()

    def test_gives_up_without_a_new_window(self):
        self.launch(lambda: None)
        self.raised.assert_not_called()


class ClaudeUsageTest(unittest.TestCase):
    def test_reads_both_windows(self):
        windows = claude_usage.parse_usage(USAGE, NOW)
        self.assertEqual(windows["session"].percent, 6)
        self.assertEqual(windows["session"].resets_at, datetime(2026, 12, 29, 19, 50))
        self.assertEqual(windows["week"].percent, 3)
        self.assertEqual(windows["week"].resets_at, datetime(2027, 1, 3, 10, 0))

    def test_reset_formats(self):
        cases = {
            "resets 7:50pm (Europe/Rome)": datetime(2026, 12, 29, 19, 50),
            "resets 9am": datetime(2026, 12, 30, 9, 0),
            "resets 12am": datetime(2026, 12, 30, 0, 0),
            "resets Dec 31 at 12pm (Europe/Rome)": datetime(2026, 12, 31, 12, 0),
            "resets domani": None,
            "resets Foo 3, 10am": None,
            "": None,
        }
        for text, expected in cases.items():
            with self.subTest(text):
                self.assertEqual(claude_usage.parse_reset(text, NOW), expected)

    def test_describes_reset(self):
        cases = {
            datetime(2026, 12, 29, 19, 50): "19:50, tra 4h 26m",
            datetime(2026, 12, 29, 15, 30): "15:30, tra 6m",
            datetime(2027, 1, 3, 10, 0): "dom 10:00, tra 4g 18h",
            None: "",
        }
        for moment, expected in cases.items():
            self.assertEqual(claude_usage.describe_reset(moment, NOW), expected)

    def test_unknown_text_is_an_error(self):
        with self.assertRaises(claude_usage.UsageError):
            claude_usage.parse_usage("Qualcosa di diverso", NOW)

    def test_failed_refresh_keeps_last_values(self):
        read = mock.Mock(side_effect=[USAGE, claude_usage.UsageError("Claude Code non risponde")])
        monitor = claude_usage.UsageMonitor(read=read)
        monitor.refresh()
        monitor.refresh()
        message = monitor.message(NOW)
        self.assertEqual(message["error"], "Claude Code non risponde")
        self.assertEqual(message["session"]["pct"], 6)

    def test_message_reports_errors_and_expired_windows(self):
        def fail():
            raise claude_usage.UsageError("Accesso a Claude scaduto")

        monitor = claude_usage.UsageMonitor(read=fail)
        monitor.refresh()
        self.assertEqual(monitor.message(NOW), {"t": "claude", "error": "Accesso a Claude scaduto"})

        # Con l'anno esplicito il risultato non dipende dal giorno in cui gira il test.
        usage = USAGE.replace("Dec 29,", "Dec 29, 2026,")
        monitor = claude_usage.UsageMonitor(read=lambda: usage)
        monitor.refresh()
        message = monitor.message(datetime(2026, 12, 29, 20, 0))
        self.assertEqual(message["session"], {"pct": 0, "reset": ""})
        self.assertEqual(message["week"]["pct"], 3)


class ConfigTest(unittest.TestCase):
    def test_example_is_valid(self):
        parsed = config.parse(config.EXAMPLE_PATH.read_text(encoding="utf-8"))
        self.assertGreater(len(parsed.apps), 0)

    def test_rejects_invalid_files(self):
        cases = [
            "port = 5",
            "apps = 3",
            "[[apps]]\ntarget = 'a'",
            "[[apps]]\nname = 'a'",
            f"[[apps]]\nname = '{'x' * 25}'\ntarget = 'a'",
            "[[apps]]\nname = 'a'\ntarget = 'a'\nargs = 'b'",
            "[[apps]]\nname = 'a'\ntarget = 'a'\n" * 13,
            "[[apps]]\nname = 'a'\ntarget = 'a'\nkeys = 'ctrl+c'",
            "[[apps]]\nname = 'a'\nkeys = 'ctrl+boh'",
            "[[apps]]\nname = 'a'\nkeys = 3",
            "[[apps]]\nname = 'a'\nkeys = ''",
            "[[apps]]\nname = 'a'\naction = 'format'",
            "non valido",
        ]
        for text in cases:
            with self.subTest(text[:40]), self.assertRaises(config.ConfigError):
                config.parse(text)

    def test_saving_loses_nothing_and_keeps_a_copy_of_a_handwritten_file(self):
        text = """# Commento mio
port = "COM5"
[[apps]]
name = "Città \\"A\\""
target = 'C:\\Programmi\\a b.exe'
args = ["--x", "due parole", 'C:\\y\\']
[[apps]]
name = "Annulla"
keys = "ctrl+z"
[[apps]]
name = "Blocca"
action = "lock"
"""
        with tempfile.TemporaryDirectory() as folder:
            path, backup = Path(folder) / "config.toml", Path(folder) / config.BACKUP_NAME
            path.write_text(text, encoding="utf-8")
            before = config.load(path)
            self.assertEqual([app.kind for app in before.apps], ["p", "k", "a"])
            config.save(before, path)
            self.assertEqual(config.load(path), before)
            self.assertEqual(backup.read_text(encoding="utf-8"), text)
            # La volta dopo il file è già di PC Deck: la copia non si perde.
            config.save(config.Config(apps=before.apps[:1]), path)
            self.assertEqual(backup.read_text(encoding="utf-8"), text)
            self.assertEqual(len(config.load(path).apps), 1)
            example = config.load(config.EXAMPLE_PATH)
            config.save(example, path)
            self.assertEqual(config.load(path), example)

    def test_updates_only_an_untouched_example(self):
        with tempfile.TemporaryDirectory() as folder:
            path, example = Path(folder) / "config.toml", Path(folder) / "example.toml"
            example.write_text("port = 'nuovo'", encoding="utf-8")
            path.write_bytes(b"port = ''\r\n")
            digest = hashlib.sha256(b"port = ''\n").hexdigest()
            with mock.patch("pcdeck.config.OLD_EXAMPLES", {digest}):
                config.ConfigFile(path, example)
                self.assertEqual(path.read_text(encoding="utf-8"), "port = 'nuovo'")
                path.write_text("port = 'COM5'", encoding="utf-8")
                config.ConfigFile(path, example)
                self.assertEqual(path.read_text(encoding="utf-8"), "port = 'COM5'")

    def test_reloads_and_keeps_last_valid_version(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "config.toml"
            file = config.ConfigFile(path)
            self.assertTrue(file.reload_if_changed())
            self.assertFalse(file.reload_if_changed())
            previous = file.config
            path.write_text("non valido", encoding="utf-8")
            with self.assertRaises(config.ConfigError):
                file.reload_if_changed()
            self.assertFalse(file.reload_if_changed())
            self.assertIs(file.config, previous)


class ProtocolTest(unittest.TestCase):
    def test_ignores_logs_and_garbage(self):
        for line in (b"[main] avvio", b"{rotto", b"[1]", b'{"v":1}', b'{"t":3}', b"", b"{\xff}"):
            self.assertIsNone(protocol.decode(line))

    def test_latest_keeps_order_and_last_slider_value(self):
        lines = [
            b'{"t":"volume","v":1}',
            b'{"t":"launch","v":0}',
            b'{"t":"volume","v":2}\r',
            b'{"t":"launch","v":0}',
        ]
        self.assertEqual(
            [(m["t"], m["v"]) for m in protocol.latest(lines)],
            [("launch", 0), ("volume", 2), ("launch", 0)],
        )

    def test_largest_apps_message_fits_in_a_line(self):
        names = ["è" * config.MAX_NAME_LENGTH] * config.MAX_APPS
        self.assertLessEqual(len(protocol.encode({"t": "apps", "names": names})), 1023)


class TextTest(unittest.TestCase):
    def test_keeps_only_what_the_board_can_write(self):
        cases = {
            "Perché no?": "Perché no?",
            "Don’t – “Stop”…": 'Don\'t - "Stop"...',
            "Dvořák \U0001f3b5 live": "Dvorák live",
            "Кино": "",
            "東京": "",
            "a\nb\x00c": "a b c",
        }
        for text, expected in cases.items():
            self.assertEqual(readable(text, 80), expected)
        self.assertEqual(readable("x" * 90, 20), "x" * 17 + "...")


class KeyboardTest(unittest.TestCase):
    def test_combinations(self):
        self.assertEqual(keyboard.parse("S + Shift+Ctrl"), [0x11, 0x10, 0x53])
        self.assertEqual(keyboard.parse("win"), [0x5B])
        self.assertEqual(keyboard.parse("F12"), [0x7B])
        self.assertEqual(keyboard.parse("alt+5"), [0x12, 0x35])
        for text in ("", "ctrl", "ctrl+", "a+b", "ctrl+ctrl+a", "win+l", "ctrl+alt+canc", "ctrl+§"):
            with self.subTest(text), self.assertRaises(keyboard.KeysError):
                keyboard.parse(text)

    def test_every_key_is_released_even_when_windows_refuses(self):
        down_up = [(0x11, 0), (0x53, 0), (0x53, 2), (0x11, 2)]
        with mock.patch("pcdeck.keyboard._send", return_value=4) as send:
            keyboard.press("ctrl+s")
            send.assert_called_once_with(down_up)
        with mock.patch("pcdeck.keyboard._send", return_value=1) as send:
            self.assertRaises(OSError, keyboard.press, "ctrl+s")
            self.assertEqual(send.call_args.args[0], down_up[2:])

    def test_event_has_the_size_windows_expects(self):
        self.assertEqual(ctypes.sizeof(keyboard._Input), 40)

    def test_ready_actions(self):
        with (
            mock.patch("pcdeck.actions.keyboard.press") as press,
            mock.patch("ctypes.windll") as windll,
        ):
            launcher.launch(config.AppEntry("a", action="lock"))
            windll.user32.LockWorkStation.assert_called_once_with()
            press.assert_not_called()
            launcher.launch(config.AppEntry("a", action="screenshot"))
            launcher.launch(config.AppEntry("a", action="desktop"))
            launcher.launch(config.AppEntry("a", keys="ctrl+z"))
            self.assertEqual(
                [call.args[0] for call in press.call_args_list],
                ["win+maiusc+s", "win+d", "ctrl+z"],
            )
            windll.user32.LockWorkStation.return_value = 0
            self.assertRaises(OSError, actions.run, "lock")


class EditorTest(unittest.TestCase):
    def test_list_changes(self):
        first, second = config.AppEntry("A", "a.exe"), config.AppEntry("B", "b.exe", ("x",))
        apps = editor.AppList((first, second))
        self.assertEqual(apps.move(0, -1), 0)
        self.assertEqual(apps.move(0, 1), 1)
        self.assertEqual(apps.apps, [second, first])
        index = apps.add()
        self.assertEqual(apps.first_error()[0], index)
        apps.set_kind(index, 2)
        self.assertEqual(apps.apps[index], config.AppEntry("Blocca il PC", action="lock"))
        apps.set_action(index, 1)
        self.assertEqual(apps.apps[index].name, "Cattura schermo")
        apps.set_kind(0, 0)  # Già di questo tipo: non perde nulla.
        self.assertEqual(apps.apps[0], second)
        apps.set_kind(0, 1)
        self.assertEqual((apps.apps[0].name, apps.apps[0].kind), ("B", "k"))
        self.assertIsNone(apps.first_error())
        self.assertEqual([apps.remove(2), apps.remove(0), apps.remove(0)], [1, 0, -1])

    def test_arguments_survive_the_text_field(self):
        for arguments in ([], ["--x", "due parole"], ['con "virgolette"', "C:\\fine\\"], [""]):
            text = subprocess.list2cmdline(arguments)
            self.assertEqual(editor.split_arguments(text), arguments)


class ClaudeAlertsTest(unittest.TestCase):
    """Usa sempre una cartella temporanea: le impostazioni vere non si toccano."""

    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.path = Path(folder.name) / "claude" / "settings.json"
        for patch in (
            mock.patch.dict(os.environ, {"CLAUDE_CONFIG_DIR": str(self.path.parent)}),
            mock.patch("pcdeck.claude_alerts._UNDO_PATH", Path(folder.name) / "undo.json"),
        ):
            patch.start()
            self.addCleanup(patch.stop)

    def write(self, data: bytes):
        self.path.parent.mkdir(exist_ok=True)
        self.path.write_bytes(data)

    def test_file_is_identical_after_turning_off(self):
        other = b'{"hooks":{"Stop":[{"hooks":[{"type":"command","command":"x"}]}]},"a":"\xc3\xa8"}'
        for original in (None, b"{}", b'{\r\n\t"model" : "x"}', other):
            with self.subTest(original):
                self.path.unlink(missing_ok=True)
                if original is not None:
                    self.write(original)
                self.assertFalse(claude_alerts.enabled())
                claude_alerts.enable()
                self.assertTrue(claude_alerts.enabled())
                hooks = json.loads(self.path.read_text(encoding="utf-8"))["hooks"]
                self.assertIn(claude_alerts.FLAG, hooks["Notification"][0]["hooks"][0]["args"])
                self.assertIn(claude_alerts.FLAG, hooks["Stop"][-1]["hooks"][0]["args"])
                claude_alerts.disable()
                self.assertFalse(claude_alerts.enabled())
                after = self.path.read_bytes() if self.path.exists() else None
                self.assertEqual(after, original)

    def test_later_changes_are_kept(self):
        self.write(b'{"model": "x"}')
        claude_alerts.enable()
        claude_alerts.enable()  # Due volte non aggiunge due comandi.
        settings = json.loads(self.path.read_text(encoding="utf-8"))
        self.assertEqual(len(settings["hooks"]["Stop"]), 1)
        settings["model"] = "y"
        settings["hooks"]["Stop"].append({"hooks": [{"type": "command", "command": "mio"}]})
        self.write(json.dumps(settings).encode())
        claude_alerts.disable()
        self.assertEqual(
            json.loads(self.path.read_text(encoding="utf-8")),
            {"model": "y", "hooks": {"Stop": [{"hooks": [{"type": "command", "command": "mio"}]}]}},
        )

    def test_update_changes_only_old_commands(self):
        original = b'{ "model": "x" }'
        self.write(original)
        claude_alerts.update()
        self.assertEqual(self.path.read_bytes(), original)
        claude_alerts.enable()
        enabled = self.path.read_bytes()
        claude_alerts.update()
        self.assertEqual(self.path.read_bytes(), enabled)
        with mock.patch("pcdeck.claude_alerts._NOTIFICATIONS", {"altro": "done"}):
            claude_alerts.update()
            self.assertNotEqual(self.path.read_bytes(), enabled)
        claude_alerts.update()
        self.assertEqual(self.path.read_bytes(), enabled)
        claude_alerts.disable()
        self.assertEqual(self.path.read_bytes(), original)

    def test_broken_settings_are_not_touched(self):
        for text in (b"{rotto", b"[]", b'{"hooks": []}', b'{"hooks": {"Stop": [3]}}', b"\xff"):
            with self.subTest(text):
                self.write(text)
                self.assertRaises(claude_alerts.SettingsError, claude_alerts.enable)
                self.assertFalse(claude_alerts.enabled())
                self.assertEqual(self.path.read_bytes(), text)

    def test_events(self):
        folder = "C:\\Users\\Anna\\Firmware ESP32"

        def alert(name, **fields):
            event = {"hook_event_name": name, "cwd": folder, "message": "segreto"} | fields
            return claude_alerts.alert(event)

        for kind, expected in (
            ("idle_prompt", "question"),
            ("agent_completed", "done"),
        ):
            self.assertEqual(
                alert("Notification", notification_type=kind),
                {"t": "alert", "v": expected, "folder": "Firmware ESP32"},
            )
        self.assertEqual(alert("PermissionRequest", tool_name="Write")["v"], "permission")
        self.assertEqual(alert("PermissionRequest", tool_name="AskUserQuestion")["v"], "question")
        self.assertEqual(alert("Stop", last_assistant_message="segreto")["v"], "done")
        self.assertIsNone(alert("Stop", stop_hook_active=True))
        self.assertIsNone(alert("Stop", background_tasks=[{}]))
        self.assertIsNone(alert("Notification", notification_type="auth_success"))
        self.assertIsNone(alert("Altro"))

    def test_running_program_checks_what_it_receives(self):
        good = {"t": "alert", "v": "done", "folder": "x" * 99, "altro": 1}
        self.assertEqual(
            claude_alerts.received(json.dumps(good).encode()),
            {"t": "alert", "v": "done", "folder": "x" * 37 + "..."},
        )
        for data in (b"", b"\xff", b"[]", b"3", b'{"t":"launch","v":0}', b'{"t":"alert","v":[]}'):
            self.assertIsNone(claude_alerts.received(data))

    def test_data_reaches_the_running_program(self):
        name = f"PCDeckTest{os.getpid()}"
        received = []
        with mock.patch("pcdeck.tray.WINDOW_CLASS", name):
            window = tray.Tray(
                lambda: "", lambda: False, lambda: [], lambda data: received.append(data)
            )
            self.addCleanup(window.close)
            with ThreadPoolExecutor(1) as thread:
                sent = thread.submit(tray.send_to_running, b"prova")
                message = ctypes.wintypes.MSG()
                while not sent.done():
                    window._user32.PeekMessageW(ctypes.byref(message), None, 0, 0, 1)
                self.assertTrue(sent.result())
            window._user32.DestroyWindow(window._window)
        self.assertEqual(received, [b"prova"])
        with mock.patch("pcdeck.tray.WINDOW_CLASS", name + "x"):
            self.assertFalse(tray.send_to_running(b"prova"))


class MediaTest(unittest.TestCase):
    class FakePlayer:
        def __init__(self):
            self.track = media.Track(True, "Uno", "Anna")
            self.picture = None

        def read(self):
            return self.track

        def read_cover(self):
            return self.picture

    def setUp(self):
        self.player = self.FakePlayer()
        self.monitor = media.MediaMonitor(lambda: self.player, shrink=lambda data: b"jpg" + data)

    def test_track_and_late_cover(self):
        self.assertEqual(self.monitor.message(), {"t": "track"})
        self.monitor.refresh()
        self.assertEqual(
            self.monitor.message(),
            {"t": "track", "playing": True, "title": "Uno", "artist": "Anna"},
        )
        self.assertIsNone(self.monitor.cover())
        self.player.picture = b"1"
        self.monitor.refresh()
        cover = self.monitor.cover()
        self.assertEqual((cover.data, cover.cover), (b"jpg1", True))
        self.player.track = media.Track(False, "Uno", "Anna")  # In pausa: stessa copertina.
        self.monitor.refresh()
        self.assertIs(self.monitor.cover(), cover)
        self.assertFalse(self.monitor.message()["playing"])
        self.player.track, self.player.picture = media.Track(True, "Кино"), None
        self.monitor.refresh()
        self.assertIsNone(self.monitor.cover())
        self.assertEqual(self.monitor.message()["title"], "")
        self.player.track = None
        self.monitor.refresh()
        self.assertEqual(self.monitor.message(), {"t": "track"})

    def test_survives_a_program_that_closes(self):
        self.monitor.refresh()
        self.player.read = mock.Mock(side_effect=OSError())
        self.monitor.refresh()
        self.assertEqual(self.monitor.message(), {"t": "track"})

    def test_cover_is_square(self):
        from winrt.windows.graphics.imaging import BitmapPixelFormat, SoftwareBitmap

        self.assertEqual(jpeg.cover(1280, 720, 40), (71, 40))
        self.assertEqual(jpeg.cover(30, 60, 40), (40, 80))

        def prepare():
            picture = jpeg.encode(SoftwareBitmap(BitmapPixelFormat.BGRA8, 320, 180), (320, 180))
            return media.shrink(picture)

        with ThreadPoolExecutor(1) as thread:
            data = thread.submit(prepare).result()
        start = data.index(b"\xff\xc0")
        self.assertEqual(data[start + 5 : start + 9], bytes((0, 40, 0, 40)))


class TemperatureTest(unittest.TestCase):
    def test_finds_cpu_in_libre_hardware_monitor_tree(self):
        gpu = {"Type": "Temperature", "Value": "70,0 °C"}
        cpu = {"Type": "Temperature", "Value": "46,6 °C"}
        tree = {
            "Children": [
                {"ImageURL": "images_icon/nvidia.png", "Children": [gpu]},
                {"ImageURL": "images_icon/cpu.png", "Children": [{"Children": [cpu]}]},
            ]
        }
        self.assertEqual(temperature.find_cpu_temperature(tree), 47)
        self.assertIsNone(temperature.find_cpu_temperature({"Children": []}))


class GpuTest(unittest.TestCase):
    def test_uses_the_busiest_engine_like_task_manager(self):
        engine = "luid_0x00000000_0x000103CD_phys_0_eng_{}"
        samples = [
            ("pid_1_" + engine.format("0_engtype_3D"), 20.0),
            ("pid_2_" + engine.format("0_engtype_3D"), 10.4),
            ("pid_1_" + engine.format("13_engtype_Video Codec 0"), 25.0),
        ]
        self.assertEqual(gpu.busiest_engine(samples), 30)
        self.assertEqual(gpu.busiest_engine([("pid_1_luid_a", 130.0)]), 100)
        self.assertIsNone(gpu.busiest_engine([]))


class MouseTest(unittest.TestCase):
    def test_events_sent_to_windows(self):
        with mock.patch("ctypes.windll") as windll:
            mouse = controls.Mouse()
            mouse.scroll(-40)
            mouse.press("left", True)
            mouse.press("left", True)  # Ripetuto finché è premuto.
            self.assertTrue(mouse.held)
            mouse.release()
            mouse.release()
            self.assertFalse(mouse.held)
            mouse.click("right")
        calls = [call.args for call in windll.user32.mouse_event.call_args_list]
        self.assertEqual(
            calls,
            [(0x800, 0, 0, -40, 0)] + [(flag, 0, 0, 0, 0) for flag in (0x02, 0x04, 0x08, 0x10)],
        )

    def test_movement_is_exact_and_scaled(self):
        with mock.patch("ctypes.windll") as windll:
            user32 = windll.user32
            user32.GetDpiForSystem.return_value = 144
            user32.GetSystemMetrics.side_effect = lambda i: {76: 0, 77: 0, 78: 1920, 79: 1200}[i]

            def cursor(pointer):
                pointer._obj.x, pointer._obj.y = 100, 200
                return True

            user32.GetCursorPos.side_effect = cursor
            mouse = controls.Mouse()
            columns = []
            for _ in range(2):  # Uno e mezzo per volta: il mezzo si recupera.
                mouse.move(1, 0)
                _flags, x, y, _data, _extra = user32.mouse_event.call_args.args
                columns.append(x * 1920 // 65536)
                self.assertEqual(y * 1200 // 65536, 200)
        self.assertEqual(columns, [101, 102])
        self.assertEqual(controls.normalize(-5, 1920), controls.normalize(0, 1920))
        self.assertLess(controls.normalize(9999, 1920), 65536)


class CameraTest(unittest.TestCase):
    """Webcam simulata: ogni fotogramma è un numero, e il JPG ne scrive nome e dimensioni."""

    class FakeWebcam:
        def __init__(self):
            self.frames = 0
            self.closed = False

        def read(self):
            self.frames += 1
            return self.frames

        def encode(self, bitmap, box, quality=None):
            return f"{bitmap} {box}".encode()

        def close(self):
            self.closed = True

    def wait_for(self, condition):
        end = time.monotonic() + 5
        while not (value := condition()):
            self.assertLess(time.monotonic(), end, "troppo tempo")
            time.sleep(0.005)
        return value

    def test_preview_then_photo_then_off(self):
        webcam = self.FakeWebcam()
        camera = Camera(lambda: webcam)
        camera.shoot()  # Senza anteprima la webcam è spenta e non scatta.
        self.assertIsNone(camera.take())
        camera.preview(240, 135)
        preview = self.wait_for(camera.take)
        self.assertEqual((preview.name, preview.data), ("", b"1 (240, 135)"))
        self.assertEqual(camera.take_error(), "")
        self.assertIsNone(camera.take_error())
        camera.shoot()
        photo = self.wait_for(lambda: (image := camera.take()) and image.name and image)
        self.assertRegex(photo.name, r"^\d{4}-\d\d-\d\d \d\d\.\d\d\.\d\d$")
        self.assertIn(b"(1280, 720)", photo.data)
        camera.stop()
        self.wait_for(lambda: webcam.closed)
        self.assertIsNone(camera.take())

    def test_turns_off_when_the_board_is_silent(self):
        webcam = self.FakeWebcam()
        with mock.patch("pcdeck.camera.KEEP_SECONDS", 0.05):
            Camera(lambda: webcam).preview(240, 135)
            self.wait_for(lambda: webcam.closed)

    def test_encodes_a_smaller_photo(self):
        from winrt.windows.graphics.imaging import BitmapPixelFormat, SoftwareBitmap

        bitmap = SoftwareBitmap(BitmapPixelFormat.NV12, 1920, 1080)
        # Come nel programma, in un thread che COM non ha già impostato per l'interfaccia.
        with ThreadPoolExecutor(1) as thread:
            data = thread.submit(Webcam.encode, bitmap, PHOTO_BOX, PHOTO_QUALITY).result()
            full = thread.submit(Webcam.encode, bitmap, (1920, 1080)).result()
        self.assertEqual(data[:2], b"\xff\xd8")
        start = data.index(b"\xff\xc0")  # Intestazione con altezza e larghezza.
        self.assertEqual(data[start + 5 : start + 9], bytes((2, 208, 5, 0)))
        self.assertLess(len(data), len(full))

    def test_reports_a_missing_webcam(self):
        camera = Camera(mock.Mock(side_effect=OSError("nessuna webcam")))
        with self.assertLogs("pcdeck", "WARNING"):
            camera.preview(240, 135)
            self.assertEqual(self.wait_for(camera.take_error), "Webcam non disponibile")
        camera.stop()

    def test_sizes(self):
        self.assertEqual(jpeg.fit(1920, 1080, (240, 200)), (240, 135))
        self.assertEqual(jpeg.fit(640, 480, (240, 120)), (160, 120))
        self.assertEqual(jpeg.fit(100, 50, (240, 200)), (100, 50))

        def video(width, height, rate):
            return SimpleNamespace(
                video_format=SimpleNamespace(width=width, height=height),
                frame_rate=SimpleNamespace(numerator=rate, denominator=1),
            )

        best = video(1920, 1080, 30)
        formats = [video(640, 480, 30), best, video(2592, 1944, 30), video(1920, 1080, 5)]
        self.assertIs(best_format(formats), best)
        self.assertIsNone(best_format([]))


class TransferTest(unittest.TestCase):
    def receive(self, messages, data):
        for message in messages:
            self.assertLessEqual(len(protocol.encode(message)), protocol.MAX_LINE + 1)
            if message["t"] == "data":
                self.assertEqual(message["at"], len(data))
                data += base64.b64decode(message["v"])

    def test_image_arrives_whole_and_never_floods_the_board(self):
        original, received = os.urandom(50_000), bytearray()
        transfer = Transfer()
        messages = transfer.start(Image(original, "2027-01-01 10.00.00"))
        self.assertEqual(
            messages[0], {"t": "image", "id": 1, "size": 50_000, "photo": "2027-01-01 10.00.00"}
        )
        while transfer.busy:
            before = len(received)
            self.receive(messages, received)
            self.assertLessEqual(len(received) - before, WINDOW)
            self.assertEqual(transfer.confirm(99, len(received)), [])  # Di un'altra immagine.
            messages = transfer.confirm(1, len(received))
        self.assertEqual(bytes(received), original)

    def test_lost_messages_are_sent_again_then_abandoned(self):
        transfer = Transfer()
        first = transfer.start(Image(b"x" * 1000))
        self.assertEqual(transfer.check(), [])
        now = time.monotonic()
        with mock.patch("pcdeck.transfer.time.monotonic", return_value=now + 2):
            self.assertEqual(transfer.check(), first)
        with mock.patch("pcdeck.transfer.time.monotonic", return_value=now + 20):
            self.assertEqual(transfer.check(), [])
        self.assertFalse(transfer.busy)


class ServiceTest(unittest.TestCase):
    def setUp(self):
        self.app = config.AppEntry("Prova", "prova.exe")
        self.file = mock.Mock(config=config.Config(apps=(self.app,)))
        self.volume, self.brightness, self.usage = mock.Mock(), mock.Mock(), mock.Mock()
        self.volume.read.return_value = (40, False)
        self.brightness.read.return_value = 70
        self.usage.message.return_value = {"t": "claude", "error": ""}
        self.mouse = mock.Mock(held=False)
        self.camera = mock.Mock()
        self.camera.take.return_value = self.camera.take_error.return_value = None
        self.media = mock.Mock()
        self.media.message.return_value = {"t": "track"}
        self.media.cover.return_value = None
        self.service = Service(
            self.file,
            self.volume,
            self.brightness,
            None,
            None,
            self.usage,
            mouse=self.mouse,
            camera=self.camera,
            media=self.media,
        )

    def test_hello_returns_everything(self):
        replies = self.service.handle({"t": "hello", "v": 1})
        self.assertEqual([r["t"] for r in replies], ["time", "apps", "claude", "track", "state"])
        self.assertEqual(replies[1]["kinds"], "p")

    def test_controls(self):
        self.service.handle({"t": "volume", "v": 150})
        self.volume.set.assert_called_once_with(100)
        self.service.handle({"t": "mute", "v": True})
        self.volume.set_mute.assert_called_once_with(True)
        self.service.handle({"t": "brightness", "v": 30})
        self.brightness.set.assert_called_once_with(30)

    def test_invalid_commands_do_nothing(self):
        with (
            mock.patch("pcdeck.launcher.launch") as launch,
            mock.patch("pcdeck.controls.press_media_key") as press,
        ):
            for message in (
                {"t": "volume", "v": "alto"},
                {"t": "volume"},
                {"t": "mute", "v": 1},
                {"t": "launch", "v": -1},
                {"t": "launch", "v": 1},
                {"t": "launch", "v": "cmd.exe"},
                {"t": "media", "v": "stop"},
                {"t": "media", "v": ["next"]},
                {"t": "sconosciuto"},
            ):
                self.assertEqual(self.service.handle(message), [])
            launch.assert_not_called()
            press.assert_not_called()
        self.volume.set.assert_not_called()
        self.volume.set_mute.assert_not_called()

    def test_media_keys(self):
        with mock.patch("pcdeck.controls.press_media_key") as press:
            for key in ("previous", "playpause", "next"):
                self.assertEqual(self.service.handle({"t": "media", "v": key}), [])
                press.assert_called_with(key)

    def test_mouse(self):
        for message in (
            {"t": "move", "x": 1},
            {"t": "move", "x": "1", "y": 2},
            {"t": "click", "v": "middle"},
            {"t": "click", "v": ["left"]},
            {"t": "button", "v": "left"},
            {"t": "button", "v": "left", "down": 1},
            {"t": "scroll", "v": True},
        ):
            self.assertEqual(self.service.handle(message), [])
        for name in ("move", "press", "click", "scroll"):
            getattr(self.mouse, name).assert_not_called()
        self.service.handle({"t": "move", "x": -3, "y": 99999})
        self.mouse.move.assert_called_once_with(-3, 2000)
        self.service.handle({"t": "scroll", "v": -40})
        self.mouse.scroll.assert_called_once_with(-40)
        self.service.handle({"t": "click", "v": "right"})
        self.mouse.click.assert_called_once_with("right")
        for down in (True, False):
            self.service.handle({"t": "button", "v": "left", "down": down})
            self.mouse.press.assert_called_with("left", down)

    def test_state_is_not_read_while_the_mouse_moves(self):
        self.assertEqual(self.service.state()["vol"], 40)
        self.volume.read.return_value = (50, False)
        self.service.handle({"t": "move", "x": 1, "y": 1})
        self.assertEqual(self.service.state()["vol"], 40)
        with mock.patch("pcdeck.service.MOUSE_SECONDS", 0):
            self.assertEqual(self.service.state()["vol"], 50)

    def test_mouse_button_is_released_when_the_board_disappears(self):
        self.mouse.held = True
        self.service.handle({"t": "button", "v": "left", "down": True})
        self.service.release_mouse(silence=5)
        self.mouse.release.assert_not_called()
        with mock.patch("pcdeck.service.time.monotonic", return_value=time.monotonic() + 5):
            self.service.release_mouse(silence=5)
        self.mouse.release.assert_called_once_with()

        port = mock.Mock(in_waiting=0)
        port.read.side_effect = serial.SerialException("scollegata")
        with self.assertRaises(serial.SerialException):
            self.service.serve(port)
        self.assertEqual(self.mouse.release.call_count, 2)

    def test_camera(self):
        for message in (
            {"t": "camera", "v": True},
            {"t": "camera", "v": True, "w": 0, "h": 10},
            {"t": "camera", "v": True, "w": "240", "h": 10},
        ):
            self.assertEqual(self.service.handle(message), [])
        self.camera.preview.assert_not_called()
        self.service.handle({"t": "camera", "v": True, "w": 240, "h": 9999})
        self.camera.preview.assert_called_once_with(240, 320)
        self.service.handle({"t": "shoot"})
        self.camera.shoot.assert_called_once_with()

        self.camera.take_error.return_value = ""
        self.camera.take.return_value = Image(b"jpg")
        messages = self.service.images()
        self.assertEqual([m["t"] for m in messages], ["camera", "image", "data"])
        self.camera.take_error.return_value = None
        self.assertEqual(self.service.images(), [])  # La precedente non è ancora arrivata.
        self.service.handle({"t": "got", "id": 1, "v": 3})
        self.assertEqual(len(self.service.images()), 2)
        self.service.handle({"t": "camera", "v": False})
        self.camera.stop.assert_called_once_with()

    def test_cover_waits_for_the_camera(self):
        cover = Image(b"cop", cover=True)
        self.media.cover.return_value = cover
        self.service.everything()
        first = self.service.images()
        self.assertEqual(first[0], {"t": "image", "id": 1, "size": 3, "cover": True})
        # Si apre Fotocamera prima che sia arrivata: le immagini spettano alla webcam.
        self.service.handle({"t": "camera", "v": True, "w": 240, "h": 180})
        self.assertEqual(self.service.images(), [])
        self.service.handle({"t": "got", "id": 1, "v": 3})
        self.service.handle({"t": "camera", "v": False})
        self.assertEqual(self.service.images()[0]["cover"], True)
        self.service.handle({"t": "got", "id": 2, "v": 3})
        self.assertEqual(self.service.images(), [])  # Arrivata: non si ripete.
        self.service.handle({"t": "hello", "v": 1})  # La scheda è ripartita.
        self.assertEqual(len(self.service.images()), 2)

    def test_new_title_arrives_before_its_cover(self):
        self.service.everything()
        self.media.message.return_value = {"t": "track", "title": "Due"}
        self.media.cover.return_value = Image(b"cop", cover=True)
        sent = self.service.images()
        self.assertEqual([m["t"] for m in sent[:2]], ["track", "image"])
        self.assertEqual(sent[0]["title"], "Due")

    def test_alerts_are_lost_when_the_board_is_away(self):
        control = Control()
        control.alert({"t": "alert"})
        self.assertEqual(control.take_alerts(), [])
        control.set_port("COM9")
        control.alert({"t": "alert"})
        self.assertEqual(control.take_alerts(), [{"t": "alert"}])
        self.assertEqual(control.take_alerts(), [])

    def test_time_is_sent_again_when_the_clock_changes(self):
        sent = []
        port = mock.Mock(in_waiting=0)
        port.write.side_effect = lambda data: sent.append(protocol.decode(data))
        port.read.side_effect = [b"", b"", b"", serial.SerialException("scollegata")]
        self.file.reload_if_changed.return_value = False
        summer = [{"t": "time", "v": value} for value in (1000, 1000, 1000, 1000, 4600, 4600)]
        with (
            mock.patch("pcdeck.service.STATE_SECONDS", 0),
            mock.patch.object(self.service, "time", side_effect=summer),
            self.assertRaises(serial.SerialException),
        ):
            self.service.serve(port)
        self.assertEqual([m["v"] for m in sent if m["t"] == "time"], [1000, 4600])

    def test_launch_uses_only_the_configured_app(self):
        with mock.patch("pcdeck.launcher.launch", return_value=None) as launch:
            self.assertEqual(self.service.handle({"t": "launch", "v": 0}), [])
            launch.assert_called_once_with(self.app)
            launch.return_value = "Microfono attivo"
            self.assertEqual(
                self.service.handle({"t": "launch", "v": 0})[0]["text"], "Microfono attivo"
            )
            launch.side_effect = FileNotFoundError()
            reply = self.service.handle({"t": "launch", "v": 0})
        self.assertEqual(reply, [{"t": "error", "text": "Prova non si avvia"}])

    def test_state_includes_gpu(self):
        thermometer, load = mock.Mock(), mock.Mock()
        thermometer.read.return_value, thermometer.read_gpu.return_value = 47, 46
        load.read.return_value = 18
        service = Service(self.file, self.volume, self.brightness, thermometer, load, self.usage)
        state = service.state()
        self.assertEqual((state["temp"], state["gpu"], state["gputemp"]), (47, 18, 46))
        load.read.side_effect = OSError()
        self.assertIsNone(service.state()["gpu"])

    def test_unavailable_controls_become_null(self):
        self.volume.read.side_effect = RuntimeError()
        self.brightness.read.return_value = None
        state = self.service.state()
        self.assertIsNone(state["vol"])
        self.assertIsNone(state["bri"])
        self.assertIsNone(state["temp"])
        self.assertIsNone(state["gpu"])
        self.assertIsNone(state["gputemp"])
        self.assertIsInstance(state["cpu"], int)

    def test_serve_answers_commands_and_sends_claude_only_when_changed(self):
        class FakePort:
            in_waiting = 0

            def __init__(self):
                self.incoming = [b'[log]\n{"t":"vol', b'ume","v":15}\n', b"", b""]
                self.sent = []

            def read(self, _size):
                if not self.incoming:
                    raise serial.SerialException("scollegata")
                return self.incoming.pop(0)

            def write(self, data):
                self.sent.append(protocol.decode(data)["t"])

        self.file.reload_if_changed.return_value = False
        first, second = {"t": "claude", "error": "a"}, {"t": "claude", "error": "b"}
        self.usage.message.side_effect = [first, first, second, second, second]
        port = FakePort()
        with mock.patch("pcdeck.service.STATE_SECONDS", 0):
            with self.assertRaises(serial.SerialException):
                self.service.serve(port)
        self.volume.set.assert_called_once_with(15)
        self.assertEqual(
            port.sent,
            ["time", "apps", "claude", "track"] + ["state"] * 3 + ["claude", "state", "state"],
        )

    def test_pause_ends_the_link_and_stop_ends_the_program(self):
        control = Control()
        service = Service(self.file, self.volume, self.brightness, None, None, self.usage, control)
        self.file.reload_if_changed.return_value = False
        statuses = []
        port = mock.MagicMock(in_waiting=0)
        port.__enter__.return_value = port

        def read(_size):
            statuses.append(control.status)
            control.pause()
            return b""

        def wait(_seconds):
            statuses.append(control.status)
            control.stop()

        port.read.side_effect = read
        with (
            mock.patch("pcdeck.service.find_port", return_value="COM9"),
            mock.patch("pcdeck.service.open_port", return_value=port),
            mock.patch.object(control, "wait", side_effect=wait),
        ):
            service.run()
        self.assertEqual(statuses, ["collegato a COM9", "disattivato"])
        port.__exit__.assert_called_once()

    def test_control_reports_changes_and_resumes(self):
        on_change = mock.Mock()
        control = Control(on_change)
        self.assertEqual(control.status, "in attesa della scheda")
        control.pause()
        self.assertFalse(control.active)
        control.resume()
        self.assertTrue(control.active)
        self.assertEqual(on_change.call_count, 2)
        control.wait(None)  # Il comando è già arrivato: non si blocca.


class InstallerTest(unittest.TestCase):
    def test_nothing_happens_without_confirmation(self):
        with (
            mock.patch("pcdeck.installer._message", return_value=7) as message,
            mock.patch("pcdeck.installer.install") as install,
        ):
            installer.ask_and_install()
        message.assert_called_once()
        install.assert_not_called()

    def test_update_keeps_autostart_choice(self):
        for installed, enabled, expected in ((False, False, True), (True, False, False)):
            with (
                self.subTest(installed=installed),
                mock.patch("pcdeck.installer.EXECUTABLE") as executable,
                mock.patch("pcdeck.installer._message", return_value=6),
                mock.patch("pcdeck.installer.autostart_enabled", return_value=enabled),
                mock.patch("pcdeck.installer.install") as install,
            ):
                executable.exists.return_value = installed
                installer.ask_and_install()
                self.assertEqual(install.call_args.kwargs["autostart"], expected)

    def set_autostart(self, enabled, task_created=True, run_key=False):
        """Operazioni fatte sull'attività pianificata e sulla chiave Run."""
        calls = mock.Mock()
        calls.create.return_value = task_created
        with (
            mock.patch("pcdeck.installer._create_task", calls.create),
            mock.patch("pcdeck.installer._delete_task", calls.delete),
            mock.patch("pcdeck.installer._run_key_enabled", return_value=run_key),
            mock.patch("pcdeck.installer.winreg") as winreg,
        ):
            winreg.CreateKey.return_value = mock.MagicMock()
            installer.set_autostart(enabled)
        return calls, winreg

    def test_autostart_uses_a_scheduled_task(self):
        calls, winreg = self.set_autostart(True, run_key=True)
        calls.create.assert_called_once_with()
        winreg.SetValueEx.assert_not_called()
        winreg.DeleteValue.assert_called_once()  # Quella delle versioni precedenti.

        calls, winreg = self.set_autostart(False, run_key=True)
        calls.create.assert_not_called()
        calls.delete.assert_called_once_with()
        winreg.DeleteValue.assert_called_once()

    def test_autostart_falls_back_to_the_run_key(self):
        _calls, winreg = self.set_autostart(True, task_created=False, run_key=True)
        winreg.SetValueEx.assert_called_once()
        winreg.DeleteValue.assert_not_called()

    def test_scheduled_task_is_valid_for_windows(self):
        folder = mock.Mock()
        service = mock.Mock(ConnectedDomain="PC", ConnectedUser="Anna & Co")
        with (
            mock.patch("pcdeck.installer._task_scheduler", return_value=(service, folder)),
            mock.patch("pcdeck.installer.EXECUTABLE", "C:\\a & b\\PC Deck.exe"),
        ):
            self.assertTrue(installer._create_task())
        root = ElementTree.fromstring(folder.RegisterTask.call_args.args[1])
        text = {element.tag.split("}")[1]: element.text for element in root.iter()}
        self.assertEqual(text["UserId"], "PC\\Anna & Co")
        self.assertEqual(text["Command"], "C:\\a & b\\PC Deck.exe")
        self.assertEqual(text["ExecutionTimeLimit"], "PT0S")


if __name__ == "__main__":
    unittest.main()
