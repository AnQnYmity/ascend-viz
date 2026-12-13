from __future__ import annotations

import argparse
import base64
import os
import posixpath
import shlex
import sys
from pathlib import Path

import paramiko

HOST = "172.29.7.221"
PORT = 9910
USER = "user"
SSH = "ssh -F ~/.ssh/ascend_config -o ClearAllForwardings=yes ascend-910b"


def connect(password: str) -> paramiko.SSHClient:
    client = paramiko.SSHClient()
    client.set_missing_host_key_policy(paramiko.AutoAddPolicy())
    client.connect(
        HOST,
        port=PORT,
        username=USER,
        password=password,
        timeout=20,
        banner_timeout=20,
        auth_timeout=20,
    )
    return client


def run(client: paramiko.SSHClient, command: str, timeout: int = 300):
    wrapped = f"{SSH} {shlex.quote(command)}"
    _, stdout, stderr = client.exec_command(wrapped, timeout=timeout)
    out = stdout.read().decode("utf-8", "replace")
    err = stderr.read().decode("utf-8", "replace")
    status = stdout.channel.recv_exit_status()
    return status, out, err


def main() -> int:
    parser = argparse.ArgumentParser(description="Upload/download one file through the Ascend jump host.")
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--upload", nargs=2, metavar=("LOCAL", "REMOTE"))
    group.add_argument("--download", nargs=2, metavar=("REMOTE", "LOCAL"))
    args = parser.parse_args()

    password = os.environ.get("ASCEND_RUNNER_PASSWORD")
    if not password:
        print("ASCEND_RUNNER_PASSWORD is not set", file=sys.stderr)
        return 2

    client = connect(password)
    try:
        if args.upload:
            local, remote = args.upload
            payload = base64.b64encode(Path(local).read_bytes()).decode("ascii")
            remote_dir = posixpath.dirname(remote)
            command = (
                f"mkdir -p {shlex.quote(remote_dir)} && "
                f"printf %s {shlex.quote(payload)} | base64 -d > {shlex.quote(remote)}"
            )
            status, out, err = run(client, command)
            if out:
                print(out, end="")
            if err:
                print(err, file=sys.stderr, end="")
            return status
        remote, local = args.download
        status, out, err = run(client, f"base64 -w0 {shlex.quote(remote)}")
        if status != 0:
            print(err, file=sys.stderr, end="")
            return status
        Path(local).parent.mkdir(parents=True, exist_ok=True)
        Path(local).write_bytes(base64.b64decode(out))
        print(f"downloaded {remote} -> {local}")
        return 0
    finally:
        client.close()


if __name__ == "__main__":
    raise SystemExit(main())