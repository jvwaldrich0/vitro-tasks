#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""The service from outside, on a bus and in a folder of its own.
usage: service.py path/to/vitro-tasksd"""
import atexit, json, os, pathlib, shutil, signal, subprocess, sys, tempfile, time

daemon, app = sys.argv[1], "io.github.jvwaldrich0.VitroTasks"
if "VITRO_TASKS_HOME" not in os.environ:
    # nothing of the person's session goes in: its bus would start what is installed, on their own tasks
    home = tempfile.mkdtemp(prefix="vitro-tasks-")
    clean = {"PATH": os.environ["PATH"], "LANG": "C.UTF-8", "HOME": home, "XDG_DATA_HOME": home + "/data", "XDG_CONFIG_HOME": home + "/config", "XDG_DATA_DIRS": home, "XDG_RUNTIME_DIR": home,
             "QT_FORCE_STDERR_LOGGING": "1", "VITRO_TASKS_SERVER": "http://127.0.0.1:1/", "VITRO_TASKS_HOME": home}
    code = subprocess.run(["dbus-run-session", "--", sys.executable, *sys.argv], env=clean).returncode
    shutil.rmtree(home)
    sys.exit(code)
home, env = pathlib.Path(os.environ["VITRO_TASKS_HOME"]), dict(os.environ)
kept = home / "data/vitro-tasks/tasks.json"


def call(method, *args):
    out = subprocess.run(["dbus-send", "--session", "--print-reply=literal", f"--dest={app}", "/Tasks", f"{app}.{method}", *args], env=env, capture_output=True, text=True, check=True).stdout.strip()
    return json.loads(out) if out[:1] in ("{", "[") else out


def start():
    one = subprocess.Popen([daemon], env=env)
    atexit.register(one.kill)
    for _ in range(100):
        if subprocess.run(["dbus-send", "--session", "--print-reply", "--dest=org.freedesktop.DBus", "/", "org.freedesktop.DBus.GetNameOwner", f"string:{app}"], env=env, capture_output=True).returncode == 0:
            return one
        time.sleep(0.05)
    sys.exit("the service didn't start")


def kill(one):
    one.send_signal(signal.SIGKILL)
    one.wait()


def assistant(*messages):
    lines = "".join(json.dumps({"jsonrpc": "2.0", **m}) + "\n" for m in messages)
    out = subprocess.run([daemon, "--mcp"], input=lines, env=env, capture_output=True, text=True, timeout=30).stdout
    return [json.loads(line) for line in out.splitlines()]


one = start()
# what was answered survives the worst end, every time
for i in range(8):
    task = call("Add", f"string:Task {i}")
    kill(one)
    assert task in [t["id"] for t in json.loads(kept.read_text())["tasks"]], i
    one = start()
assert len(call("Today")) == 8
assert kept.stat().st_mode & 0o77 == 0, "others can read it"

# there is only one
second = subprocess.run([daemon], env=env, capture_output=True, text=True, timeout=20)
assert second.returncode == 1 and "already running" in second.stderr, second

# out to a file, and back
call("SetDone", f"string:{task}", "boolean:true")
work = call("AddList", "string:Work", "string:blue")
call("Create", "string:" + json.dumps({"text": "Dentist", "project": work, "notes": "Bring the exam", "date": "2030-01-02", "time": "14:00"}))
file = call("Export")
assert len(file["tasks"]) == 9 and "queue" not in file
call("Create", "string:" + json.dumps({"text": "Only here"}))
assert call("Import", "string:" + json.dumps(file), "boolean:false") == {"tasks": 0, "lists": 0}
assert len(call("State")["tasks"]) == 10
assert call("Import", "string:" + json.dumps(file), "boolean:true") == {"tasks": 9, "lists": 1}
assert sorted(t["id"] for t in call("State")["tasks"]) == sorted(t["id"] for t in file["tasks"])
assert "problem" in call("Import", "string:{}", "boolean:true") and len(call("State")["tasks"]) == 9
before = list((kept.parent / "backups").glob("before-import-*.json"))
assert len(before) == 1 and len(json.loads(before[0].read_text())["tasks"]) == 10

# the copy of the day, and what it is for
kill(one)
one = start()
copies = list((kept.parent / "backups").glob("????-??-??.json"))
assert len(copies) == 1, copies
kill(one)
kept.write_text('{"tasks": [{"id"')
one = start()
assert len(call("State")["tasks"]) == len(json.loads(copies[0].read_text())["tasks"]) > 0
assert len(list(kept.parent.glob("tasks.json.broken-*"))) == 1
call("Import", "string:" + json.dumps(file), "boolean:true")

assert call("Status")["state"] == "off"

# the assistant
said = assistant({"id": 1, "method": "initialize", "params": {"protocolVersion": "2025-06-18"}}, {"method": "notifications/initialized"}, {"id": 2, "method": "tools/list"},
                 {"id": 3, "method": "tools/call", "params": {"name": "list_tasks", "arguments": {"list": "work"}}}, {"id": 4, "method": "tools/call", "params": {"name": "list_lists"}})
assert [m["id"] for m in said] == [1, 2, 3, 4] and said[0]["result"]["protocolVersion"] == "2025-06-18"
assert all(t["annotations"]["readOnlyHint"] for t in said[1]["result"]["tools"])
found = json.loads(said[2]["result"]["content"][0]["text"])
assert found["total"] == 1 and found["tasks"][0]["text"] == "Dentist", found
kill(one)
gone = assistant({"id": 1, "method": "tools/call", "params": {"name": "list_lists"}})
assert gone[0]["result"]["isError"], gone
print("ok")
