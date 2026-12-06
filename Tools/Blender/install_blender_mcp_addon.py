"""
Installs and enables the Blender MCP add-on (https://github.com/ahujasid/blender-mcp, addon.py) and saves the
preferences, so Blender starts its MCP socket server (localhost:9876) from the N panel > BlenderMCP tab.

Run with Blender in the background, passing the downloaded addon.py:
    blender.exe --background --python Tools/Blender/install_blender_mcp_addon.py -- <path to addon.py>
"""

import os
import shutil
import sys
import tempfile

import addon_utils
import bpy

MODULE_NAME = "blender_mcp"


def main():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if not args or not os.path.isfile(args[0]):
        raise SystemExit("Pass the path to the add-on's addon.py after --")

    # The module name comes from the file name: install it as blender_mcp.py.
    staged = os.path.join(tempfile.mkdtemp(), MODULE_NAME + ".py")
    shutil.copyfile(args[0], staged)
    bpy.ops.preferences.addon_install(filepath=staged, overwrite=True)
    addon_utils.enable(MODULE_NAME, default_set=True, persistent=True)
    bpy.ops.wm.save_userpref()

    loaded, enabled = addon_utils.check(MODULE_NAME)
    print("[BlenderMCP] add-on enabled: %s" % (loaded and enabled))


if __name__ == "__main__":
    main()
