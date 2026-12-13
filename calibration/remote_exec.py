from __future__ import annotations

import argparse
import getpass
import os
import shlex
import sys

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


def run(client: paramiko.SSHClient, command: str, timeout: int = 600):
    wrapped = f"{SSH} {shlex.quote(command)}"
    _, stdout, stderr = client.exec_command(wrapped, timeout=timeout)
    out = stdout.read().decode("utf-8", "replace")
    err = stderr.read().decode("utf-8", "replace")
    status = stdout.channel.recv_exit_status()
    return status, out, err


def main() -> int:
    parser = argparse.ArgumentParser(description="Execute a shell command on the Ascend 910B host.")
    parser.add_argument("--timeout", type=int, default=600)
    parser.add_argument("--command", required=True)
    args = parser.parse_args()

    password = os.environ.get("ASCEND_RUNNER_PASSWORD")
    if not password:
        print("ASCEND_RUNNER_PASSWORD is not set", file=sys.stderr)
        print("Set it in the user environment before running this probe.", file=sys.stderr)
        return 2
    command = args.command
    client = connect(password)
    try:
        status, out, err = run(client, command, args.timeout)
        if out:
            print(out, end="" if out.endswith("\n") else "\n")
        if err:
            print(err, end="" if err.endswith("\n") else "\n", file=sys.stderr)
        return status
    finally:
        client.close()


if __name__ == "__main__":
    raise SystemExit(main())