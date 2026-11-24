#!/usr/bin/env bash
set -euo pipefail

if [[ $# -gt 1 || ( $# -eq 1 && "${1:-}" != "--test-only" ) ]]; then
    printf 'Usage: %s [--test-only]\n' "$0" >&2
    exit 2
fi

project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
vm_user="vovapraded"
vm_ip="2a02:6b8:c42:23a7:0:6066:7e74:0"

# Transfer only source files and tests; build artifacts stay on each machine.
COPYFILE_DISABLE=1 tar --no-xattrs \
    --exclude='*/.DS_Store' --exclude='*/__pycache__' --exclude='*.pyc' \
    -czf - -C "$project_dir" src test CMakeLists.txt |
    ssh -6 -l "$vm_user" "$vm_ip" '
        set -eu
        project_dir="$HOME/itmo/os/vtsh"
        mkdir -p "$project_dir"
        tar -xzf - -C "$project_dir"
        cd "$project_dir"
        # Remove copies from the previous flat src/ layout.
        rm -f src/command.c src/command.h src/builtins.h \
            src/builtin_cd.c src/builtin_exit.c
        cmake -S . -B build
        cmake --build build
        python3 -m unittest discover -s test -v
    '

if [[ "${1:-}" != "--test-only" ]]; then
    ssh -6 -t -l "$vm_user" "$vm_ip" \
        'cd "$HOME/itmo/os/vtsh" && exec ./build/bin/vtsh'
fi
