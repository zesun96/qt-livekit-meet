"""Run the non-hardware Qt integrations with an ephemeral loopback server."""
import base64
import hashlib
import hmac
import json
import os
import secrets
import subprocess
import sys
import time
import urllib.request


def encode(data):
    if not isinstance(data, bytes):
        data = json.dumps(data, separators=(",", ":")).encode()
    return base64.urlsafe_b64encode(data).rstrip(b"=")


def token(key, secret, name, room):
    grant = dict(room=room, roomJoin=True, canPublish=name != "C",
                 canPublishData=name != "C", canSubscribe=True)
    payload = dict(iss=key, sub="meet-" + name, name="Token " + name,
                   exp=int(time.time()) + 300, video=grant)
    body = encode({"alg": "HS256", "typ": "JWT"}) + b"." + encode(payload)
    return (body + b"." + encode(hmac.digest(secret.encode(), body, hashlib.sha256))).decode()


def main(build):
    key, secret = "test-" + secrets.token_hex(6), secrets.token_hex(32)
    url = "http://127.0.0.1:7880"
    server = subprocess.Popen(
        ["livekit-server", "--bind", "127.0.0.1", "--node-ip", "127.0.0.1",
         "--config-body", "rtc:\n  enable_loopback_candidate: true\n"],
        env=dict(os.environ, LIVEKIT_KEYS=f"{key}: {secret}"),
        stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    try:
        for _ in range(100):
            if server.poll() is not None:
                raise RuntimeError("LiveKit server exited during startup")
            try:
                with urllib.request.urlopen(url, timeout=1) as response:
                    if response.status == 200:
                        break
            except OSError:
                time.sleep(0.1)
        else:
            raise TimeoutError("LiveKit did not become ready")

        failed = []
        for test in ("room", "chat", "media"):
            room = "apple-" + secrets.token_hex(6)
            env = dict(os.environ, MEET_TEST_URL=url)
            for name in "ABC":
                env["MEET_TEST_TOKEN_" + name] = token(key, secret, name, room)
            result = subprocess.run(["ctest", "--test-dir", build, "--no-tests=error",
                                     "-R", f"^meet_{test}_integration$", "--output-on-failure"],
                                    env=env, timeout=135)
            if result.returncode:
                failed.append(test)
        if failed:
            raise RuntimeError("Failed integrations: " + ", ".join(failed))
    finally:
        server.terminate()
        try:
            server.wait(timeout=5)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait()


if __name__ == "__main__":
    main(sys.argv[1])
