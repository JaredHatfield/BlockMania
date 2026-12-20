"""Generate a safe, bounded title label and retain the exact Git ref in ROM."""
import os
from pathlib import Path
import subprocess


def git(*args):
    try:
        return subprocess.check_output(
            ["git", *args], stderr=subprocess.DEVNULL, text=True
        ).strip()
    except (OSError, subprocess.CalledProcessError):
        return ""


ref = (os.getenv("PANEL_VERSION") or git("branch", "--show-current")
       or git("describe", "--tags", "--exact-match") or git("rev-parse", "--short", "HEAD")
       or "dev")
allowed = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-/"
title = "".join(ch if ch in allowed else "-" for ch in ref.upper())
if len(title) > 26:
    title = title[:23] + "..."
# Byte literals keep arbitrary branch names out of the C and shell syntax.
data = ", ".join(map(str, ("BlockMania " + ref).encode("utf-8")))
header = (f'static const char version_label[] = "{title}";\n'
          f'static const unsigned char build_id[] __attribute__((used, section(".version"))) = {{{data}, 0}};\n')
path = Path("build/version.h")
if not path.exists() or path.read_text() != header:
    path.write_text(header)
