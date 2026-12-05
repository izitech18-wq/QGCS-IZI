"""Regression for macOS application launch with a global Homebrew library override."""

from __future__ import annotations

import json
import os
import shutil
import subprocess
import sys
from pathlib import Path

import pytest


@pytest.mark.skipif(sys.platform != "darwin", reason="macOS dyld launch environment")
def test_run_removes_library_override_and_preserves_payload_settings(tmp_path):
    just = shutil.which("just")
    if just is None:
        pytest.skip("just is not installed")

    executable = tmp_path / "QGroundControl"
    executable.write_text(
        f"#!{sys.executable}\n"
        "import json, os\n"
        "print(json.dumps({k: os.environ.get(k) for k in "
        "['DYLD_LIBRARY_PATH', 'IZI_PAYLOAD_MODE', 'GST_PLUGIN_PATH', "
        "'IZI_OFFLINE_EO_URL', 'IZI_OFFLINE_IR_URL']}))\n"
    )
    executable.chmod(0o755)
    env = os.environ.copy()
    env.update(
        DYLD_LIBRARY_PATH="/opt/homebrew/lib",
        IZI_PAYLOAD_MODE="gremsy-offline",
        GST_PLUGIN_PATH="/opt/homebrew/opt/gstreamer/lib/gstreamer-1.0",
    )
    env.pop("IZI_OFFLINE_EO_URL", None)
    env.pop("IZI_OFFLINE_IR_URL", None)
    result = subprocess.run(
        [just, "--set", "app_path", str(executable), "run"],
        cwd=Path(__file__).resolve().parents[2],
        env=env,
        capture_output=True,
        text=True,
        check=True,
    )
    assert json.loads(result.stdout) == {
        "DYLD_LIBRARY_PATH": None,
        "IZI_PAYLOAD_MODE": "gremsy-offline",
        "GST_PLUGIN_PATH": env["GST_PLUGIN_PATH"],
        "IZI_OFFLINE_EO_URL": None,
        "IZI_OFFLINE_IR_URL": None,
    }
