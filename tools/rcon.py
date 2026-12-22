#!/usr/bin/env python3
"""Minimal zero-dependency RCON client for a running Combate game instance."""
import argparse
import socket
import sys


def connect(host: str, port: int, sock_path: str):
    if sock_path:
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        s.connect(sock_path)
        return s
    s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    s.connect((host, port))
    return s


def send_cmd(sock: socket.socket, cmd: str) -> str:
    sock.sendall((cmd.strip() + "\n").encode("utf-8"))
    chunks = []
    while True:
        data = sock.recv(4096)
        if not data:
            break
        chunks.append(data)
        if b"\n" in data:
            break
    return b"".join(chunks).decode("utf-8", errors="replace").strip()


def main():
    p = argparse.ArgumentParser(description="Send Minecraft-style /commands to a running Combate instance.")
    p.add_argument("--host", default="127.0.0.1")
    p.add_argument("--port", type=int, default=25575)
    p.add_argument("--socket", default="", help="Unix socket path (overrides --host/--port)")
    p.add_argument("commands", nargs="*", help="Commands to run (omit for interactive REPL)")
    args = p.parse_args()

    try:
        sock = connect(args.host, args.port, args.socket)
    except OSError as exc:
        print(f"Cannot connect to Combate RCON: {exc}", file=sys.stderr)
        sys.exit(1)

    with sock:
        if args.commands:
            for cmd in args.commands:
                print(send_cmd(sock, cmd))
        else:
            print("Connected to Combate RCON. Type /help for commands, Ctrl-D to disconnect.")
            while True:
                try:
                    line = input("rcon> ").strip()
                except EOFError:
                    break
                if not line:
                    continue
                print(send_cmd(sock, line))


if __name__ == "__main__":
    main()
