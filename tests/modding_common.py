"""Shared helpers for the modding-toolkit tests (tools/modding)."""
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, "tools", "modding"))

_game = None
_archive = None


def game_folder():
    """The installed game's folder (from reccmp-user.yml), or None."""
    global _game
    if _game is None:
        try:
            import lr2mod

            _game = lr2mod.default_game()
        except SystemExit:
            _game = ""
        if _game and not os.path.exists(os.path.join(_game, "GAMEDATA.GTC")):
            _game = ""
    return _game or None


def game_archive():
    global _archive
    if _archive is None and game_folder():
        import gtc

        _archive = gtc.Archive(game_folder())
    return _archive
