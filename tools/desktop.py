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
    # Decode the short comment records in order, with bounded memory.
    prefix = b'# DD-Bundle:'
    digest = hashlib.sha256()
    with tempfile.TemporaryDirectory(prefix='dolphin-design-') as folder:
        app = Path(folder) / 'Dolphin-Design.run'
        with file.open('rb') as stream, app.open('xb') as out:
            while line := stream.readline(4097):
                if len(line) > 4096:
                    raise ValueError('Invalid launcher line.')
                if line.startswith(prefix):
                    block = base64.b64decode(line[len(prefix):].rstrip(), validate=True)
                    if not block:
                        raise ValueError('Empty bundle record.')
                    digest.update(block)
                    out.write(block)
        if digest.hexdigest() != 'BUNDLE_SHA256':
            raise ValueError('Invalid installer checksum.')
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
