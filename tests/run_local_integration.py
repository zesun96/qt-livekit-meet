"""Run room and synthetic-video tests with an isolated local server (no hardware)."""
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
    physical = parser.add_mutually_exclusive_group()
    physical.add_argument("--hardware", action="store_true", help="Opt in to physical microphone, camera and silent speaker tests; run outside the sandbox")
    physical.add_argument("--camera-hotplug", action="store_true", help="Prompt for a physical camera unplug and reconnect")
    physical.add_argument("--camera-only", action="store_true", help="Test physical camera mode changes without audio")
    physical.add_argument("--screen", action="store_true", help="Capture and share a dedicated test window on the local desktop")
    parser.add_argument("--input-device", default="")
    parser.add_argument("--output-device", default="")
    parser.add_argument("--camera-device", default="")
    parser.add_argument("--server", type=Path, default=workspace / "others/livekit-server/bin/livekit-server.exe")
    parser.add_argument("--cli", type=Path, default=workspace / "others/lk_2.18.2_windows_amd64/lk.exe")
    args = parser.parse_args()
    env = os.environ.copy()
    if args.camera_hotplug:
        args.camera_only = True
        env["MEET_TEST_CAMERA_HOTPLUG"] = "1"
    if args.camera_only:
        env["MEET_TEST_CAMERA_ONLY"] = "1"
    if args.hardware or args.camera_only:
        env["MEET_TEST_HARDWARE"] = "1"
        env["MEET_TEST_INPUT_DEVICE"] = args.input_device
        env["MEET_TEST_OUTPUT_DEVICE"] = args.output_device
        env["MEET_TEST_CAMERA_DEVICE"] = args.camera_device
    if args.screen:
        env["MEET_TEST_SCREEN_CAPTURE"] = "1"
        env["QT_QUICK_BACKEND"] = "software"
        env.pop("QT_QPA_PLATFORM", None)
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
    for suffix in ("A", "B", "C"):
        command = [str(args.cli), "token", "create", "--join", "--room", room,
                                 "--identity", "qt-" + suffix, "--name", "Token " + suffix,
                                 "--valid-for", "5m", "--token-only"]
        if suffix == "C":
            command += ["--grant", '{"canPublishData":false,"canPublish":false}']
        result = subprocess.run(command,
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
            pattern = "^meet_hardware_integration$" if (args.hardware or args.camera_only) else "^meet_screen_integration$" if args.screen else "^meet_(room|media|chat)_integration$"
            result = subprocess.run(["ctest", "--test-dir", str(args.build_dir), "-C", args.config,
                                     "-R", pattern, "--no-tests=error", "--output-on-failure",
                                     *(["--verbose"] if args.camera_hotplug else [])],
                                    env=env, timeout=250)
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
