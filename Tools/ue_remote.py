"""
Runs Python inside the open Unreal Editor (Python plugin "Remote Execution", local machine only).

    python ue_remote.py "print(unreal.SystemLibrary.get_engine_version())"
    python ue_remote.py --file some_script.py

Run it with the engine's own Python:
    "C:/Program Files/Epic Games/UE_5.6/Engine/Binaries/ThirdParty/Python3/Win64/python.exe" Tools/ue_remote.py ...
Prints the editor's output; exits 1 if no editor answers or the command fails.
"""
import sys, time, os

sys.path.insert(0, r"C:/Program Files/Epic Games/UE_5.6/Engine/Plugins/Experimental/PythonScriptPlugin/Content/Python")
import remote_execution as rex  # noqa: E402


def main():
    args = sys.argv[1:]
    if not args:
        print(__doc__)
        return 1
    if args[0] == "--file":
        code = os.path.abspath(args[1])
        mode = rex.MODE_EXEC_FILE
    else:
        code = " ".join(args)
        # one-liners are evaluated (their value is printed); anything longer runs as a script
        mode = rex.MODE_EXEC_FILE if "\n" in code.strip() else rex.MODE_EXEC_STATEMENT
    cfg = rex.RemoteExecutionConfig()
    cfg.multicast_bind_address = "127.0.0.1"
    r = rex.RemoteExecution(cfg)
    r.start()
    try:
        node = None
        for _ in range(50):                      # wait up to 5 s for the editor to announce itself
            nodes = r.remote_nodes
            if nodes:
                node = nodes[0]
                break
            time.sleep(0.1)
        if not node:
            print("No Unreal Editor answered. Is it open with Remote Execution on?")
            return 1
        r.open_command_connection(node)
        res = r.run_command(code, unattended=True, exec_mode=mode)
        for line in res.get("output", []):
            print(line.get("output", "").rstrip())
        if not res.get("success"):
            print("FAILED:", res.get("result"))
            return 1
        if res.get("result") not in (None, "None", ""):
            print(res.get("result"))
        return 0
    finally:
        r.stop()


if __name__ == "__main__":
    sys.exit(main())
