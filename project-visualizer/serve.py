"""Serve the project trace viewer on loopback."""
import argparse
import html
import json
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlencode, urlsplit

HERE = Path(__file__).resolve().parent
PROJECT = HERE.parent
ENGINE = PROJECT if (PROJECT / "src/xrGame").is_dir() else PROJECT / "stalker-dlss-fg-bodycam-pip"
REPOS = {"lua": PROJECT / "tetris-inventory-lua", "engine": ENGINE}
ASSETS = {
    "/": ("index.html", "text/html"),
    "/style.css": ("style.css", "text/css"),
    "/app.js": ("app.js", "text/javascript"),
}


def get_traces():
    return json.loads((HERE / "trace.json").read_text(encoding="utf-8"))


def read_source(step):
    repo = REPOS[step["repo"]].resolve()
    path = (repo / step["file"]).resolve()
    if not path.is_relative_to(repo):
        raise ValueError("Source path leaves its repository")
    lines = path.read_text(encoding="utf-8-sig", errors="replace").splitlines()
    matches = [index for index, line in enumerate(lines) if step["anchor"] in line]
    if len(matches) != 1:
        raise ValueError(f"Expected one source anchor, found {len(matches)}")
    return lines, matches[0]


class Handler(BaseHTTPRequestHandler):
    def respond(self, body, kind, status=200):
        payload = body.encode("utf-8")
        self.send_response(status)
        self.send_header("Content-Type", kind + "; charset=utf-8")
        self.send_header("Cache-Control", "no-store")
        self.send_header("Content-Length", str(len(payload)))
        self.end_headers()
        self.wfile.write(payload)

    def do_GET(self):
        url = urlsplit(self.path)
        route = url.path
        if route in ASSETS:
            file, kind = ASSETS[route]
            self.respond((HERE / file).read_text(encoding="utf-8"), kind)
            return
        if route != "/trace" and not route.startswith("/source/"):
            self.respond("Not found", "text/plain", 404)
            return
        traces = get_traces()
        trace_id = parse_qs(url.query).get("trace", [next(iter(traces))])[0]
        if trace_id not in traces:
            self.respond("Trace not found", "text/plain", 404)
            return
        trace = traces[trace_id]
        steps = trace["steps"]
        if route == "/trace":
            for step in steps:
                try:
                    lines, start = read_source(step)
                    step["line"] = start + 1
                    step["excerpt"] = "\n".join(lines[start:start + step["lines"]])
                except (OSError, ValueError) as error:
                    step["error"] = str(error)
            menu = {key: value["title"] for key, value in traces.items()}
            self.respond(json.dumps({**trace, "id": trace_id, "menu": menu}), "application/json")
            return
        if route.startswith("/source/"):
            step = next((s for s in steps if s["id"] == route[8:]), None)
            if step:
                self.show_source(step, trace_id)
                return
        self.respond("Not found", "text/plain", 404)

    def show_source(self, step, trace_id):
        try:
            lines, start = read_source(step)
        except (OSError, ValueError) as error:
            self.respond(str(error), "text/plain", 409)
            return
        title = html.escape(f'{REPOS[step["repo"]]}/{step["file"]}')
        link = html.escape(f"/?{urlencode({'trace': trace_id})}#{step['id']}")
        numbered = []
        for index, line in enumerate(lines, 1):
            active = ' class="current"' if start < index <= start + step["lines"] else ""
            numbered.append(
                f'<span id="L{index}"{active}><a href="#L{index}">{index:5} </a>'
                f'{html.escape(line)}</span>'
            )
        self.respond(
            '<!doctype html><html lang="en"><meta charset="utf-8">'
            '<meta name="viewport" content="width=device-width,initial-scale=1">'
            f'<title>{title}</title><link rel="stylesheet" href="/style.css">'
            f'<body class="source-page"><header><a href="{link}">← Back to trace</a>'
            f'<h1>{title}</h1></header><pre>{"".join(numbered)}</pre></body></html>',
            "text/html",
        )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", type=int, default=8765)
    args = parser.parse_args()
    with ThreadingHTTPServer(("127.0.0.1", args.port), Handler) as server:
        print(f"Project visualizer: http://127.0.0.1:{server.server_port}", flush=True)
        try:
            server.serve_forever()
        except KeyboardInterrupt:
            pass
