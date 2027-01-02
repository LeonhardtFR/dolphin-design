"""Small, validated edits to the same profile as Dolphin's Design dialog.

Do not expose folder paths, saved profiles or unknown keys to the manager.
The caller holds the installer lock and journals all affected paths.
"""
import hashlib
import json
import os
import re
from pathlib import Path

from . import library
from .library import t


LIMIT = 1024 * 1024
REQUIRED = ("tabs", "recents", "search", "pdf", "images", "folderColors",
            "swipe", "durations", "animations")
ON = REQUIRED + ("selectionBubble", "clipboardFeedback", "removalFeedback", "quickActionColors",
                 "tabPeek", "navigationHistory", "trashSummary", "transferGraph",
                 "transferPinned", "folderPreviews", "fxHover", "fxFolder", "fxMenu",
                 "fxTabs", "fxSection", "fxUsb", "fxTheme", "fxPanel", "fxBasket", "groupDownloads", "richTips", "organizer")
OFF = ("localDiagnostics", "singleClick", "largeText", "updateBadge", "unifiedHeader", "classicMenus", "transferAutoFold")
CHOICES = {
    "basketMode": ("always", "auto", "off"),
    "performanceMode": ("auto", "fluid", "economy"),
    "density": ("auto", "compact", "comfortable"),
    "motionSpeed": ("normal", "fast", "soft", "slow"),
    "iconStyle": ("fluent", "minimal", "classic"),
    "gridIconSize": (0, 32, 48, 64, 80, 96, 112, 128),
    "fileSizeFormat": ("auto", "kilobytes"),
    "transferPosition": ("bottom", "top", "hidden"),
    "toolStyle": ("auto", "icons", "full"),
}
TOOLS = ("new", "cut", "copy", "paste", "rename", "trash", "sort", "view", "design",
         "preview", "terminal", "split", "hidden")
DEFAULTS = {**dict.fromkeys(ON, True), **dict.fromkeys(OFF, False),
            **{key: values[0] for key, values in CHOICES.items()},
            "basketShortcut": "Shift+Space",
            "padding": 0, "iconCacheMB": 64, "radius": 8, "transferTransparency": 5, "accent": "", "startupLocation": "computer",
            "tools": list(TOOLS[:10])}


def invalid():
    return ValueError(t("Unsupported design preferences. The original file was kept.",
                        "Réglages incompatibles. Le fichier d’origine est conservé."))


# Keep the portable Qt shortcut format aligned with dolphin-basket-shortcut.h.
BASKET_KEY = re.compile(r"(?:Shift\+Space|Pause|F(?:1[3-9]|2[0-4])|(?:Ctrl\+(?:Alt\+)?|Alt\+)(?:Shift\+)?"
                        r"(?:[A-Z]|Space|F(?:[1-9]|1[0-9]|2[0-4])))")
RESERVED = {"Ctrl+A", "Ctrl+C", "Ctrl+V", "Ctrl+X", "Ctrl+Z", "Ctrl+Y", "Ctrl+Shift+Z", "Ctrl+Shift+V",
            "Ctrl+F", "Ctrl+T", "Ctrl+N", "Ctrl+W", "Ctrl+Q", "Ctrl+S", "Ctrl+L", "Ctrl+R", "Ctrl+H",
            "Ctrl+Space", "Ctrl+Shift+N", "Ctrl+Shift+T", "Ctrl+Shift+W", "Alt+F4", "Alt+Space", "Ctrl+Alt+Space"}


def validate(key, value):
    if key not in DEFAULTS or type(value) is not type(DEFAULTS[key]):
        raise invalid()
    if key == "basketShortcut" and (not BASKET_KEY.fullmatch(value) or value in RESERVED):
        raise invalid()
    if key in CHOICES and value not in CHOICES[key]:
        raise invalid()
    if key in ("radius", "padding", "transferTransparency") and not 0 <= value <= (16 if key == "radius" else 12):
        raise invalid()
    if key == "iconCacheMB" and not 16 <= value <= 128:
        raise invalid()
    if key == "accent" and value and not re.fullmatch(r"#[a-fA-F0-9]{6}", value):
        raise invalid()
    if key == "startupLocation" and value not in ("computer", "home", "dolphin"):
        if not value.startswith("/") or "\0" in value or len(value.encode()) > 4096:
            raise invalid()
    if key == "tools" and (len(value) > len(TOOLS) or any(v not in TOOLS for v in value)
                           or len(set(value)) != len(value)):
        raise invalid()


def parse(raw):
    def unique(pairs):
        result = {}
        for key, value in pairs:
            if key in result:
                raise invalid()
            result[key] = value
        return result

    try:
        obj = json.loads(raw.decode("utf-8"), object_pairs_hook=unique)
        if not isinstance(obj, dict):
            raise invalid()
        json.dumps(obj, ensure_ascii=False, allow_nan=False).encode()
    except (ValueError, RecursionError):
        raise invalid() from None
    return obj


def read(app):
    path = library.locations(app)["design"]
    if path.is_symlink():
        raise invalid()
    if not path.exists():
        return {}, "absent"
    if not path.is_file() or path.stat().st_size > LIMIT:
        raise invalid()
    with path.open("rb") as stream:
        raw = stream.read(LIMIT + 1)
    if len(raw) > LIMIT:
        raise invalid()
    obj = parse(raw)
    if obj:
        if (obj.get("format") != "dolphin-design-2"
                or any(k not in obj for k in (*REQUIRED, "density", "padding", "accent"))
                or ("scheme" in obj and obj["scheme"] not in app.THEMES.values())):
            raise invalid()
        for key in obj.keys() & DEFAULTS.keys():
            validate(key, obj[key])
    return obj, hashlib.sha256(raw).hexdigest()


def describe(app):
    try:
        obj, revision = read(app)
    except (ValueError, OSError):
        # An unreadable design file should not prevent diagnostics or recovery.
        return {"designError": str(invalid())}
    public = {key: obj.get(key, default) for key, default in DEFAULTS.items()}
    if public["startupLocation"].startswith("/"):
        public["startupLocation"] = "folder"
    return dict(design=public, designRevision=revision)


def request(stream):
    raw = stream.read(16385)
    if len(raw) > 16384:
        raise invalid()
    doc = parse(raw)
    if (set(doc) != {"revision", "changes"} or not isinstance(doc["revision"], str)
            or not isinstance(doc["changes"], dict) or not doc["changes"]):
        raise invalid()
    for key, value in doc["changes"].items():
        validate(key, value)
        if key == "startupLocation" and value.startswith("/"):
            if not Path(value).is_dir() or not os.access(value, os.X_OK | os.R_OK):
                raise ValueError(t("Choose a readable folder.", "Choisis un dossier accessible."))
    return doc


def apply(app, doc):
    path = library.locations(app)["design"]
    lock = path.with_name(path.name + ".lock")
    saved, revision = read(app)
    if revision != doc["revision"] or os.path.lexists(lock) or app.preflight.active_dolphin(app.CONFIG):
        raise RuntimeError(t("Dolphin is open or settings changed. Close Dolphin and reload before applying.",
                             "Dolphin est ouvert ou les réglages ont changé. Ferme Dolphin et recharge les réglages."))
    if not saved:
        saved = dict(DEFAULTS, format="dolphin-design-2")
    saved.update(doc["changes"])
    if len((json.dumps(saved, ensure_ascii=False, indent=2) + "\n").encode()) > LIMIT:
        raise invalid()
    path.parent.mkdir(parents=True, exist_ok=True)
    library.atomic(app, path, saved)
    if read(app)[0] != saved:
        raise invalid()
