#!/usr/bin/env bash
# Run a command in Linux: directly on Linux, through WSL from Git Bash on Windows.
if [ "$(uname -s)" = "Linux" ]; then exec "$@"; fi
exec wsl.exe -d Ubuntu --cd "$(pwd -W)" -- "$@"
