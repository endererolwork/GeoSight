# Copyright (c) 2026 Ender Erol. MIT License.
"""Runs create_elmadag_level.py in a headless editor and quits it afterwards.

    UnrealEditor-Cmd.exe GeoSight.uproject -ExecutePythonScript="<repo>/Tools/Editor/build_level_headless.py"
        -unattended -nullrhi -nosplash -nopause

The `py` console command cannot be followed by `Quit` in -ExecCmds (it takes
the rest of the line), so this wrapper quits the editor itself.
"""

import os
import runpy
import traceback

import unreal

LEVEL_SCRIPT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "create_elmadag_level.py")

try:
    runpy.run_path(LEVEL_SCRIPT, run_name="__main__")
    unreal.log("[GeoSight] Headless level build finished.")
except Exception:
    unreal.log_error("[GeoSight] Headless level build failed:\n" + traceback.format_exc())
finally:
    unreal.SystemLibrary.quit_editor()
