#!/usr/bin/env bash
# Build the two runtime modules against Fedora's Qt 6 and KDE Frameworks 6.
set -euo pipefail
cd "$(dirname "$0")"
case "$(uname -m)" in
    x86_64) ;;
    *) echo 'This release targets x86_64.' >&2; exit 1 ;;
esac
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
include=${INCLUDE_ROOT:-/usr/include}
qt="$include/qt6"
kf="$include/KF6"
flags=(-O2 -Wall -Wextra -fPIC -fvisibility=hidden -shared -Wl,-z,now,-z,relro
       -ffile-prefix-map="$PWD"=. -ffile-prefix-map="$include"=/usr/include)
includes=(-isystem "${QT_MKSPECS:-/usr/lib64/qt6/mkspecs/linux-g++}")
for dir in "$qt" "$qt"/{QtCore,QtGui,QtWidgets,QtPdf,QtPdfWidgets} "$kf"/{KIO,KIOCore,KIOFileWidgets,KCoreAddons}; do
    includes+=(-isystem "$dir")
done
"${CXX:-g++}" -std=c++20 "${flags[@]}" "${includes[@]}" sources/dolphin-layout.cpp \
    -l:libKF6KIOCore.so.6 -l:libKF6KIOFileWidgets.so.6 -l:libQt6PdfWidgets.so.6 \
    -l:libQt6Pdf.so.6 -l:libQt6Widgets.so.6 -l:libQt6Gui.so.6 -l:libQt6Core.so.6 -ldl \
    -o "$stage/layout.so"
"${CC:-gcc}" -std=c11 "${flags[@]}" sources/dolphin-folder-icons.c -pthread -ldl -o "$stage/folder-icons.so"
strip --strip-unneeded "$stage"/*.so
python3 - "$stage" <<'PY'
import hashlib
import json
from pathlib import Path
import re
import sys

# Keep the fingerprint order identical to the runtime launcher's stat call.
launcher = Path("sauvegarde/dolphin").read_text()
libraries = re.findall(r'"\$lib/(lib[\w]+\.so\.6)"', launcher)
assert libraries and "libdolphinprivate.so.6" in libraries
paths = [Path("/usr/bin/dolphin"), *(Path("/usr/lib64") / name for name in libraries)]
manifest = {}
for path in paths:
    with path.open("rb") as stream:
        manifest[str(path)] = hashlib.file_digest(stream, "sha256").hexdigest()
(Path(sys.argv[1]) / "compatibilite.json").write_text(json.dumps(manifest, indent=2) + "\n")
PY
install -m 0644 "$stage"/*.so sauvegarde/module/
install -m 0644 "$stage/compatibilite.json" sauvegarde/
