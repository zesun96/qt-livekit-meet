"""Run the opt-in room test with an isolated local LiveKit server (no media)."""
import argparse
import os
from pathlib import Path
import secrets
import socket
import subprocess
import tempfile
import time


def free_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def main():
    project = Path(__file__).resolve().parents[1]
    workspace = project.parent
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--build-dir", type=Path, default=project / "out/build/windows-livekit")
    parser.add_argument("--config", default="Release")
    parser.add_argument("--server", type=Path, default=workspace / "others/livekit-server/bin/livekit-server.exe")
    parser.add_argument("--cli", type=Path, default=workspace / "others/lk_2.18.2_windows_amd64/lk.exe")
    args = parser.parse_args()
    env = os.environ.copy()
    port, tcp_port, udp_port = free_port(), free_port(), free_port()
    env["LIVEKIT_API_KEY"] = "qt-meet-test"
    env["LIVEKIT_API_SECRET"] = secrets.token_hex(32)
    env["LIVEKIT_CONFIG"] = f"""port: {port}
bind_addresses: [127.0.0.1]
rtc:
  tcp_port: {tcp_port}
  udp_port: {udp_port}
  use_external_ip: false
  node_ip: 127.0.0.1
keys:
  qt-meet-test: {env['LIVEKIT_API_SECRET']}
logging:
  level: error
"""
    room = "qt-meet-" + secrets.token_hex(6)
    env["MEET_TEST_URL"] = f"ws://127.0.0.1:{port}/"  # Also exercises endpoint normalization.
    for suffix in ("A", "B"):
        result = subprocess.run([str(args.cli), "token", "create", "--join", "--room", room,
                                 "--identity", "qt-" + suffix, "--name", "Token " + suffix,
                                 "--valid-for", "5m", "--token-only"],
                                env=env, capture_output=True, text=True, check=True)
        env["MEET_TEST_TOKEN_" + suffix] = result.stdout.strip()
    # Keep server output private: on failure it may contain request details.
    with tempfile.TemporaryFile() as log:
        server = subprocess.Popen([str(args.server)], env=env, stdout=log, stderr=log,
                                  creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
        try:
            deadline = time.monotonic() + 15
            while True:
                if server.poll() is not None:
                    raise RuntimeError("Local test server exited before becoming ready")
                try:
                    with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                        break
                except OSError:
                    if time.monotonic() >= deadline:
                        raise RuntimeError("Local test server readiness timed out")
                    time.sleep(0.1)
            result = subprocess.run(["ctest", "--test-dir", str(args.build_dir), "-C", args.config,
                                     "-R", "^meet_room_integration$", "--no-tests=error", "--output-on-failure"],
                                    env=env, timeout=130)
            return result.returncode
        finally:
            server.terminate()
            try:
                server.wait(timeout=10)
            except subprocess.TimeoutExpired:
                server.kill()
                server.wait()


if __name__ == "__main__":
    raise SystemExit(main())
