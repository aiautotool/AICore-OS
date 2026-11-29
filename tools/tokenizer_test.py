#!/usr/bin/env python3
"""Compatibility launcher; implementation lives in tests/."""
from pathlib import Path
from runpy import run_path
run_path(str(Path(__file__).resolve().parents[1] / "tests" / "tokenizer_test.py"), run_name="__main__")
