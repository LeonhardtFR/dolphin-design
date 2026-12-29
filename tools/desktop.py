# Entry point embedded as the Exec argument of the stand-alone KDE installer.
# The path comes from KDE, never from a shell or the current directory.
import base64
import hashlib
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from urllib.parse import unquote, urlsplit


def main():
    if os.geteuid() == 0:
        raise ValueError('Run without sudo.')
    location = sys.argv[1]
    if location.startswith('file:'):
        url = urlsplit(location)
        if url.netloc not in ('', 'localhost'):
            raise ValueError('Expected a local file.')
        location = unquote(url.path)
    file = Path(location)
    if not file.is_absolute() or not file.is_file():
        raise ValueError('Open the downloaded file locally.')
    prefix = b'X-DolphinDesign-Bundle='
    with file.open('rb') as stream:
        data, = [line[len(prefix):].strip() for line in stream if line.startswith(prefix)]
    payload = base64.b64decode(data, validate=True)
    if hashlib.sha256(payload).hexdigest() != 'BUNDLE_SHA256':
        raise ValueError('Invalid installer checksum.')
    with tempfile.TemporaryDirectory(prefix='dolphin-design-') as folder:
        app = Path(folder) / 'Dolphin-Design.run'
        app.write_bytes(payload)
        return subprocess.call([sys.executable, '-I', str(app)])


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, IndexError) as error:
        print(error, file=sys.stderr)
        fr = (os.getenv('LANGUAGE') or os.getenv('LANG', '')).startswith('fr')
        message = ('Ouvre le fichier .desktop complet depuis un dossier local, sans sudo. Si le fichier est incomplet, retélécharge-le.'
                   if fr else 'Open the complete .desktop file from a local folder without sudo. Download it again if incomplete.')
        if shutil.which('kdialog'):
            subprocess.run(['kdialog', '--title', 'Dolphin Design', '--error', message])
        elif shutil.which('notify-send'):
            subprocess.run(['notify-send', 'Dolphin Design', message])
        sys.exit(1)
