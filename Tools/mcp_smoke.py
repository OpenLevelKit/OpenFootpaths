"""Exercise native UE 5.9 MCP on a new disposable TrailLab editor process."""
import atexit
import json
import socket
import subprocess
import sys
import time
import urllib.request
from pathlib import Path

VERSION = json.loads(Path("Plugins/OpenFootpaths/OpenFootpaths.uplugin").read_text())["VersionName"]

if len(sys.argv) != 3 or Path(sys.argv[2]).resolve() != Path("TrailLab.uproject").resolve():
    raise SystemExit("Use Tools/test_mcp.ps1")
editor, project = sys.argv[1:]
with socket.socket() as sock:
    sock.bind(("127.0.0.1", 0))
    port = sock.getsockname()[1]

log = Path("build/mcp.log")
log.parent.mkdir(exist_ok=True)
with log.open("wb") as output:
    process = subprocess.Popen(
        [editor, project, "-NoP4", "-unattended", "-NoCrashDialog", "-RenderOffscreen", "-nosound",
         "-NoLiveCoding", "-ModelContextProtocolStartServer", "-stdout", "-FullStdOutLogOutput",
         f"-ModelContextProtocolPort={port}"],
        stdout=output, stderr=subprocess.STDOUT,
    )

@atexit.register
def cleanup():
    if process.poll() is None:
        process.terminate()
        process.wait(timeout=15)

deadline = time.monotonic() + 240
while time.monotonic() < deadline and process.poll() is None:
    trace = log.read_text(errors="replace")
    if f"Starting MCP server on port {port}" in trace and "Completed OnFilesLoaded.Broadcast" in trace:
        break
    time.sleep(0.2)
else:
    raise RuntimeError("Editor startup failed, see build/mcp.log")

endpoint = f"http://127.0.0.1:{port}/mcp"
headers = {"Content-Type":"application/json", "Accept":"application/json, text/event-stream"}
sequence = 0
def request(method,params):
    global sequence
    sequence += 1
    body = dict(jsonrpc="2.0",method=method,params=params)
    if not method.startswith("notifications/"):
        body["id"]=sequence
    req = urllib.request.Request(endpoint,json.dumps(body).encode(),headers)
    local = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    with local.open(req,timeout=90) as reply:
        if reply.headers.get("Mcp-Session-Id"):
            headers["Mcp-Session-Id"]=reply.headers["Mcp-Session-Id"]
        if "id" not in body: return
        raw = reply.read().decode()
        if raw.startswith("event:") or raw.startswith("data:"):
            raw = next(line[5:] for line in raw.splitlines() if line.startswith("data:"))
        data = json.loads(raw)
        if "error" in data: raise RuntimeError(data["error"])
        return data["result"]

init = request("initialize",dict(protocolVersion="2025-06-18",capabilities={},clientInfo=dict(name="TrailLab",version=VERSION)))
headers["MCP-Protocol-Version"]=init["protocolVersion"]
request("notifications/initialized",{})

# Only edit a session tied to the disposable child. Keep the same session for
# the entire run, including shutdown, regardless of how long the calls take.
session = headers["Mcp-Session-Id"]
for _ in range(50):
    if process.poll() is not None:
        raise RuntimeError("Disposable editor exited during MCP startup")
    if f"Session initialized: {session}" in log.read_text(errors="replace"):
        break
    time.sleep(.1)
else:
    raise RuntimeError("Cannot confirm the MCP session in the disposable editor log")

def call(name, **kwargs):
    if process.poll() is not None or headers.get("Mcp-Session-Id")!=session:
        raise RuntimeError("Lost the disposable editor session")
    for _ in range(25):
        reply = request("tools/call",dict(name=name,arguments=kwargs))
        # The server explicitly declined the call before executing it.
        if not (reply.get("isError") and "running a slow task" in str(reply) and
                "This call made no changes" in str(reply)):
            return reply
        time.sleep(.2)
    raise RuntimeError("Editor still busy")

def invoke(name, *, editor_app=False, **kwargs):
    toolset = "EditorToolset.EditorAppToolset" if editor_app else "OpenFootpathsEditor.OpenFootpathsToolset"
    reply = call("call_tool", toolset_name=toolset, tool_name=name, arguments=kwargs)
    if reply.get("isError"):
        raise RuntimeError(reply)
    return reply.get("structuredContent", {}).get("returnValue")


def check(value, label):
    if not value:
        raise RuntimeError(f"Failed {label}. Inspect the local disposable session.")


def point(x=0, y=0):
    return dict(x=20000+x, y=y, z=16)


# Use a separate test field alongside any runtime examples spawned in Play.
before = invoke("ListFootpaths")
created = invoke("CreateFootpathField", center=point())
check(created["id"] and len(invoke("ListFootpaths")) == len(before)+1, "create")
invoke("StartPIE", editor_app=True)
check(invoke("IsPIERunning", editor_app=True), "start play")
fields = [f for f in invoke("ListFootpaths") if f["center"]["x"] == 20000]
check(len(fields) == 1, "PIE field")
actor = fields[0]["id"]
a, b = point(-800), point(800)
invoke("ExcludeFootpathDisk", id=actor, position=point(), radiusCm=120)
for count, y in [(16, 320), (3, -320)]:
    r = invoke("ReplayFootpath", id=actor, groundPoints=[a, point(0, y), b], radiusCm=60, passes=count)
    check(not r.get("error"), "record walk")
s = invoke("SampleFootpath", id=actor, position=point())["sample"]
check(s["bExcluded"] and s["trips"] == 0, "blocked center")
args = dict(id=actor, start=a, end=b, minimumTrips=1)
preview = invoke("PreviewFootpath", **args)
check(any(p["y"] > 240 for p in preview["points"]), "busy fork")
captured = invoke("CaptureFootpath", **args)
ticket = captured["captureId"]
check(ticket and invoke("KeepFootpath", captureId=ticket).get("error"), "no writes to PIE level")
invoke("RegrowFootpaths", id=actor, seconds=30000)
check(invoke("PreviewFootpath", **args).get("error"), "recovery")
invoke("StopPIE", editor_app=True)
check(not invoke("IsPIERunning", editor_app=True), "stop play")
check(invoke("GetFootpathCapture")["captureId"] == ticket, "bring capture back to editor")
new = invoke("RefineFootpath", captureId=ticket, start=a, end=point(0, -320), minimumTrips=1)
check(any(p["y"] < -240 for p in new["points"]), "select second fork after play")
check(invoke("KeepFootpath", captureId=ticket).get("error"), "stale preview refused")
kept = invoke("KeepFootpath", captureId=new["captureId"])
check(kept["splineActor"] and not kept.get("error"), "keep spline")
check(invoke("GetFootpathCapture").get("error"), "consume capture")
invoke("ReplayFootpath", id=created["id"], groundPoints=[a, b], radiusCm=60, passes=10)
test = invoke("CaptureFootpath", id=created["id"], start=a, end=b, minimumTrips=1)
check(not invoke("DiscardFootpath", captureId=test["captureId"]).get("error"), "discard")
check(invoke("GetFootpathCapture").get("error"), "no remaining review")

invoke("ExitEditor", editor_app=True, bDiscardUnsavedChanges=True)
if process.wait(timeout=90):
    raise RuntimeError("Editor exited with errors, see build/mcp.log")
print("Verified 12 native tools, Play/Stop, recovery, stale IDs, discard and spline creation.")
