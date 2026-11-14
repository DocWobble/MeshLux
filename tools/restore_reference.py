#!/usr/bin/env python3
"""Restore the checksum-pinned private original input, never executing it."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import tarfile
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def digest(path):
    result = hashlib.sha256()
    with path.open('rb') as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b''):
            result.update(chunk)
    return result.hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--archive', type=Path, help='Use an already downloaded archive')
    parser.add_argument('--destination', type=Path, default=ROOT / 'evidence')
    args = parser.parse_args()
    manifest = json.loads((ROOT / 'reference/original-manifest.json').read_text())
    asset = next(x for x in manifest['assets'] if x['asset'] == 'meshlux-original-installed-v3.5.tar.gz')
    destination = args.destination.resolve()
    if (destination / 'installed').exists():
        parser.error('destination already contains installed/; refusing to replace it')
    destination.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='meshlux-restore-') as download:
        archive = args.archive
        if archive is None:
            subprocess.run(['gh', 'release', 'download', manifest['release_tag'],
                            '--repo', manifest['repository'], '--pattern', asset['asset'],
                            '--dir', download], check=True)
            archive = Path(download) / asset['asset']
        if archive.stat().st_size != asset['bytes'] or digest(archive) != asset['sha256']:
            raise ValueError('original archive checksum/size mismatch')
        with tempfile.TemporaryDirectory(prefix='.restore-', dir=destination) as staging:
            staging = Path(staging)
            with tarfile.open(archive, 'r:gz') as contents:
                contents.extractall(staging, filter='data')
            executable = staging / 'installed/meshmixer.exe'
            if digest(executable) != manifest['installed_executable_sha256']:
                raise ValueError('installed executable checksum mismatch')
            (staging / 'installed').rename(destination / 'installed')
    print('Restored verified reference files to', destination / 'installed')


if __name__ == '__main__':
    main()
