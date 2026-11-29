#!/usr/bin/env python3
"""Explicit, fast-forward-only development channel update before a fresh rebuild."""
import subprocess
import sys
from mac_control import ROOT, locked

CHANNEL = 'dev-latest'
TARGET = 'refs/remotes/origin/' + CHANNEL


def git(root, *args, check=True):
    return subprocess.run(['git', *args], cwd=root, text=True, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, check=check)


def update(root=ROOT):
    branch = git(root, 'branch', '--show-current').stdout.strip()
    if branch != CHANNEL:
        raise RuntimeError('Switch once to dev-latest before updating; use local rebuild for other branches.')
    if git(root, 'status', '--porcelain', '--untracked-files=normal').stdout.strip():
        raise RuntimeError('Working tree is dirty. Commit or stash changes yourself, or use local rebuild.')
    before = git(root, 'rev-parse', 'HEAD').stdout.strip()
    print('Fetching origin/dev-latest (fast-forward only)...', flush=True)
    git(root, 'fetch', '--no-tags', 'origin', f'refs/heads/{CHANNEL}:{TARGET}')
    target = git(root, 'rev-parse', TARGET).stdout.strip()
    if git(root, 'merge-base', '--is-ancestor', before, target, check=False).returncode != 0:
        raise RuntimeError('Local branch is ahead or diverged; refusing to overwrite commits.')
    if git(root, 'status', '--porcelain', '--untracked-files=normal').stdout.strip() or git(root, 'rev-parse', 'HEAD').stdout.strip() != before:
        raise RuntimeError('Checkout changed during fetch; retry after reviewing local changes.')
    git(root, 'merge', '--ff-only', target)
    print(f'Source: {before[:12]} -> {target[:12]}', flush=True)
    return target


def main():
    try:
        with locked():
            update()
        # Fresh process loads the updated launcher/controller rather than stale imports.
        return subprocess.call([sys.executable, str(ROOT/'tools/mac_control.py'), 'rebuild', *sys.argv[1:]], cwd=ROOT)
    except subprocess.CalledProcessError as e:
        print('Update failed:', (e.stderr or str(e)).strip(), file=sys.stderr)
    except (OSError, RuntimeError, ValueError) as e:
        print('Update failed:', e, file=sys.stderr)
    return 1


if __name__ == '__main__':
    sys.exit(main())
