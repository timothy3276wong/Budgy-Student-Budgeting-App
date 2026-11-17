#!/usr/bin/env python3
"""Run the built Qt integration test against a disposable local C++ backend."""
import argparse
import os
import secrets
from pathlib import Path
import socket
import subprocess
import tempfile
import time
import urllib.error
import urllib.request


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--backend-build', type=Path, default=root / 'build/backend')
    parser.add_argument('--qt-test', type=Path, default=root / 'build/qt-tests/BudgySprintSmoke')
    args = parser.parse_args()
    server = (args.backend_build / 'budgy_management').resolve()
    initializer = (args.backend_build / 'budgy_db_init').resolve()
    qt_test = args.qt_test.resolve()
    for binary in (server, initializer, qt_test):
        if not binary.is_file():
            parser.error(f'Build this target first: {binary}')
    with tempfile.TemporaryDirectory(prefix='budgy-qt-local-') as directory:
        database = Path(directory) / 'test.db'
        subprocess.run([str(initializer), str(database), str(root / 'backend/sql')], check=True)
        # Bootstrap migration with a disposable admin; test users stay ordinary users.
        subprocess.run([
            str(server), '--provision', str(Path(directory) / 'accounts'), 'local_test_admin',
        ], input=secrets.token_urlsafe(32) + '\n', text=True, check=True,
            stdout=subprocess.DEVNULL, stderr=subprocess.PIPE)
        with socket.socket() as sock:
            sock.bind(('127.0.0.1', 0))
            port = sock.getsockname()[1]
        endpoint = f'http://127.0.0.1:{port}/'
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        with (Path(directory) / 'server.log').open('w+') as log:
            process = subprocess.Popen([
                str(server), str(database), str(Path(directory) / 'accounts'),
                str(root / 'backend/web'), str(port),
            ], stdout=log, stderr=log)
            try:
                deadline = time.monotonic() + 15
                while True:
                    if process.poll() is not None:
                        raise RuntimeError('Local backend exited before becoming ready')
                    try:
                        with opener.open(endpoint + 'api/health', timeout=1) as response:
                            if response.status == 200:
                                break
                    except (OSError, urllib.error.URLError):
                        pass
                    if time.monotonic() >= deadline:
                        raise RuntimeError('Local backend did not become ready')
                    time.sleep(0.05)
                environment = dict(os.environ, BUDGY_API_BASE_URL=endpoint)
                environment.setdefault('QT_QPA_PLATFORM', 'offscreen')
                print('Testing disposable local backend:', endpoint, flush=True)
                subprocess.run([str(qt_test)], env=environment, check=True, timeout=180)
            except Exception:
                log.flush()
                log.seek(0)
                print(log.read())
                raise
            finally:
                process.terminate()
                try:
                    process.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    process.kill()
                    process.wait()
    print('PASS: Qt integration completed; temporary database removed. No cloud writes.')


if __name__ == '__main__':
    main()
