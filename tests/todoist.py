#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""A Todoist that only lives in memory, to try the app without an account.
usage: todoist.py PORT    GET / shows what it has; GET /down, /up and /revoke change how it answers
Then: VITRO_TASKS_SERVER=http://127.0.0.1:PORT/ VITRO_TASKS_TOKEN=test vitro-tasks"""
import datetime, http.server, json, sys, urllib.parse

items, projects, done, mode = {}, {"P0": {"id": "P0", "name": "Inbox", "inbox_project": True}}, {}, {"now": "up"}
version = {"now": 0}


def changed(what):
    version["now"] += 1
    what["_v"] = version["now"]


def new(where, prefix, args):
    one = {"id": f"{prefix}{version['now'] + 1}", "checked": False, "is_deleted": False, **args}
    where[one["id"]] = one
    changed(one)
    return one["id"]


day = lambda n: (datetime.date.today() + datetime.timedelta(n)).isoformat()
work = new(projects, "P", {"name": "Work", "color": "blue", "child_order": 1})
new(items, "T", {"content": "Answer the client", "project_id": work, "priority": 4, "due": {"date": day(0)}})
new(items, "T", {"content": "Water the plants", "project_id": "P0", "priority": 1, "due": {"date": day(0) + "T18:00:00", "string": "every day at 18:00", "lang": "en", "is_recurring": True}})


def run(command, ids):
    kind, args = command["type"], dict(command["args"])
    for key in ("id", "parent_id", "project_id"):
        if key in args:
            args[key] = ids.get(args[key], args[key])
    where = projects if kind.startswith("project") else items
    if kind.endswith("_add"):
        if where is items:
            args.setdefault("project_id", items[args["parent_id"]]["project_id"] if "parent_id" in args else "P0")
        ids[command["temp_id"]] = new(where, "P" if where is projects else "T", args)
        return "ok"
    one = where.get(args.pop("id"))
    if not one or one["is_deleted"]:
        return {"error": "Item not found", "error_code": 22, "http_code": 404}
    if kind == "item_close" and (one.get("due") or {}).get("is_recurring"):
        one["due"] = {**one["due"], "date": day(1) + one["due"]["date"][10:]}
    elif kind in ("item_close", "item_uncomplete"):
        one["checked"] = kind == "item_close"
    elif kind.endswith("_delete"):
        one["is_deleted"] = True
    else:
        one.update(args)
    changed(one)
    return "ok"


class Handler(http.server.BaseHTTPRequestHandler):
    def reply(self, code, what):
        body = json.dumps(what, ensure_ascii=False, indent=1).encode()
        self.send_response(code)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path != "/":
            mode["now"] = self.path[1:]
        self.reply(200, {"mode": mode["now"], "projects": list(projects.values()), "items": list(items.values())})

    def do_POST(self):
        form = dict(urllib.parse.parse_qsl(self.rfile.read(int(self.headers["Content-Length"])).decode()))
        if mode["now"] == "revoke" or self.headers["Authorization"] != "Bearer test":
            return self.reply(401, {"error": "Unauthorized"})
        if mode["now"] == "down":
            return self.reply(503, {"error": "down"})
        ids, status, full = {}, {}, form["sync_token"] == "*"
        since = 0 if full else int(form["sync_token"])
        for command in json.loads(form.get("commands", "[]")):
            if command["uuid"] not in done:
                done[command["uuid"]] = (run(command, ids), {k: v for k, v in ids.items() if k == command.get("temp_id")})
            status[command["uuid"]], known = done[command["uuid"]]
            ids.update(known)
        pick = lambda where: [o for o in where.values() if o.get("_v", 0) > since and not (full and (o["is_deleted"] or o["checked"]))] if since else [o for o in where.values() if not o.get("is_deleted") and not o.get("checked")]
        self.reply(200, {"sync_token": str(version["now"]), "full_sync": full, "user": {"id": "U1"}, "projects": pick(projects), "items": pick(items), "sync_status": status, "temp_id_mapping": ids})

    def log_message(self, *_):
        pass


http.server.HTTPServer(("127.0.0.1", int(sys.argv[1])), Handler).serve_forever()
