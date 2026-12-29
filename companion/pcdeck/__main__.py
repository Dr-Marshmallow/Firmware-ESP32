"""Avvio: python -m pcdeck"""

import argparse
import logging
import logging.handlers
import sys

from .config import ROOT, ConfigFile


def main() -> None:
    parser = argparse.ArgumentParser(prog="pcdeck", description="Collega il PC a PC Deck.")
    parser.add_argument("--verbose", action="store_true", help="mostra i messaggi di diagnosi")
    args = parser.parse_args()

    handlers: list[logging.Handler] = [
        logging.handlers.RotatingFileHandler(
            ROOT / "pcdeck.log", maxBytes=200_000, backupCount=1, encoding="utf-8"
        )
    ]
    if sys.stderr is not None:  # Con pythonw non c'è una console.
        handlers.append(logging.StreamHandler())
    logging.basicConfig(
        level=logging.DEBUG if args.verbose else logging.INFO,
        format="%(asctime)s %(levelname)s %(message)s",
        handlers=handlers,
    )
    logging.getLogger("comtypes").setLevel(logging.WARNING)

    from .service import Service

    try:
        Service.for_this_pc(ConfigFile()).run()
    except KeyboardInterrupt:
        pass
    except Exception:
        logging.getLogger("pcdeck").exception("Errore imprevisto")
        raise


if __name__ == "__main__":
    main()
