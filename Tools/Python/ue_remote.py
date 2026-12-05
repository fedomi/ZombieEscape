"""
Runs Python inside a running Unreal Editor through Python Remote Execution (UE 5.3, no MCP needed).

Requires: Project Settings > Plugins > Python > Enable Remote Execution.

Usage (from a normal Python 3 outside the editor):
    python ue_remote.py "<python code>"          run a snippet
    python ue_remote.py --file script.py          run a script file inside the editor
Prints the editor's output and exits with 1 if the command failed.
"""

import os
import sys
import time

ENGINE_PYTHON = r"D:\Program Files\Epic Games\UE_5.3\Engine\Plugins\Experimental\PythonScriptPlugin\Content\Python"
sys.path.insert(0, ENGINE_PYTHON)
import remote_execution  # noqa: E402  (engine-provided client)

PROJECT_NAME = "ZombieEscape"


def find_node(remote, timeout=5.0):
    deadline = time.time() + timeout
    while time.time() < deadline:
        for node in remote.remote_nodes:
            if node.get("project_name") == PROJECT_NAME:
                return node
        time.sleep(0.25)
    return None


def run(code, exec_mode=remote_execution.MODE_EXEC_FILE):
    remote = remote_execution.RemoteExecution()
    remote.start()
    try:
        node = find_node(remote)
        if node is None:
            print("No running '%s' editor found (is Remote Execution enabled?). Nodes seen: %s"
                  % (PROJECT_NAME, remote.remote_nodes))
            return False
        remote.open_command_connection(node["node_id"])
        result = remote.run_command(code, unattended=True, exec_mode=exec_mode)
        for entry in result.get("output", []):
            print(entry.get("output", "").rstrip())
        if not result.get("success", False):
            print("COMMAND FAILED: %s" % result.get("result"))
        return result.get("success", False)
    finally:
        remote.stop()


if __name__ == "__main__":
    if len(sys.argv) >= 3 and sys.argv[1] == "--file":
        path = os.path.abspath(sys.argv[2])
        ok = run(path, remote_execution.MODE_EXEC_FILE)
    elif len(sys.argv) >= 2:
        ok = run(sys.argv[1], remote_execution.MODE_EXEC_FILE)
    else:
        print(__doc__)
        ok = False
    sys.exit(0 if ok else 1)
