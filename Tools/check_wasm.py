"""Check TrailLab gameplay, renderer selection and serving integrity in a WebGPU browser."""
import argparse
from collections import deque
from contextlib import contextmanager
from pathlib import Path
import re
import runpy
import subprocess
import sys
from threading import Thread
import time
from urllib.parse import urlencode, urlsplit

import struct


class Failed(Exception):
    pass


def require(test, message):
    if not test:
        raise Failed(message)


def change(a, b, rect):
    from PIL import ImageChops, ImageStat

    delta = ImageChops.difference(a.crop(rect), b.crop(rect))
    return sum(ImageStat.Stat(delta).mean) / 3


def line_pixels(image, rect):
    return sum(g > 180 and g - r > 54 and b - r > 25 and g > b
               for r, g, b in struct.iter_unpack("BBB", image.crop(rect).tobytes()))


@contextmanager
def address(args):
    if args.url:
        url = urlsplit(args.url)
        require((url.scheme == "https" or (url.scheme == "http" and url.hostname == "127.0.0.1"))
                and url.hostname and not (url.username or url.password or url.query or url.fragment)
                and url.path.endswith("/"), "Expected an HTTPS or loopback folder URL")
        yield args.url
        return
    require(args.engine and (args.stage / "index.html").is_file(), "Supply --engine and a packaged --stage")
    server = args.engine / "Engine/Platforms/Wasm/Build/Tools/web/serve.py"
    # Keep the server alive only for the test and let the OS choose the port.
    command = [sys.executable, str(server), "--root", str(args.stage), "--immutable",
               "--bind", "127.0.0.1", "--port", "0"]
    with subprocess.Popen(command, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL) as child:
        drain = None
        try:
            match = re.match(rb"serve: (http://127\.0\.0\.1:\d+/) ", child.stdout.readline())
            require(match, "Engine loopback server did not start")
            # Discard request logs while the server runs so the pipe never fills.
            drain = Thread(target=deque, args=(child.stdout, 0))
            drain.start()
            yield match[1].decode("ascii")
        finally:
            if child.poll() is None:
                child.terminate()
            if drain:
                drain.join(timeout=5)


def check_host(engine, base):
    """Run Epic's checks with a descriptive HTTP user agent, including all container hashes."""
    path = engine / "Engine/Platforms/Wasm/Build/Tools/deploy/webdoctor.py"
    require(path.is_file(), "UE 5.9 Wasm host checker not found")
    tool = runpy.run_path(str(path))
    # Cloudflare can return 1010 for the generic Python-urllib agent. This
    # opener belongs to webdoctor. Keep its address, TLS and redirect checks.
    agent = "OpenLevelKit-TrailLab (+https://github.com/OpenLevelKit/OpenFootpaths)"
    tool["OPENER"].addheaders = [("User-Agent", agent)]
    report = tool["doctor"](base, hash_containers=True)
    failed = [row["check"] for row in report["checks"] if not row["pass"]]
    for name in failed:
        print("Failed host check:", name)
    require(report["pass"] and report["checks"] and not failed, "WebAssembly host verification failed")
    print(f"Passed {len(report['checks'])} Unreal host checks")


VIEWS = {"meadow": ["-TrailMeadow"], "fork": [], "recovery": ["-TrailRecovery"]}
TOP = (395, 193, 1525, 481)
BOTTOM = (420, 595, 1500, 860)
GROUND = (60, 100, 1860, 910)
PANEL = (15, 967, 1900, 1060)


def exercise(page, base, scene, tier, shots):
    from io import BytesIO
    from PIL import Image, ImageStat

    flags = VIEWS[scene]
    failures, tiers = [], set()

    def log(message):
        if match := re.search(r"WebGPU tier: (\w+)", message.text):
            tiers.add(match[1])
        if message.type == "error" or re.search(
                r"PAGE STOP|WebGPU (?:validation )?error|Fatal error:|Using a stub .* shader", message.text, re.I):
            failures.append("Browser or WebGPU error")

    page.on("console", log)
    page.on("pageerror", lambda _: failures.append("Page error"))
    page.on("response", lambda r: failures.append(f"HTTP {r.status}") if r.status >= 400 else None)
    page.add_init_script("""
        window.labEvents = {}
        for (const name of ['ue-ready', 'ue-first-canvas-frame']) {
          addEventListener(name, () => { window.labEvents[name] = performance.now() })
        }
    """)
    query = {"tier": tier, "scene": scene, "tab": "browser"}
    if scene == "fork":
        query["args"] = "-TrailRecovery"  # Attempt to change the scene through the disabled argument channel.
    page.goto(base + "?" + urlencode(query), wait_until="domcontentloaded", timeout=60000)
    require(page.evaluate("crossOriginIsolated && !!navigator.gpu"), "Missing isolation or WebGPU")
    page.wait_for_function("Object.keys(window.labEvents).length === 2", timeout=180000)
    page.locator("#cover").wait_for(state="hidden", timeout=30000)
    require(page.evaluate("window.ueExtraArgs") == flags, "Incorrect launcher flags")
    require(page.locator('meta[name="ue-query-args"]').get_attribute("content") == "off", "Unsafe arguments")
    require(tiers == {tier}, "Wrong tier or silent fallback")

    def frame():
        if failures:
            raise Failed(failures[0])
        image = Image.open(BytesIO(page.screenshot(timeout=15000))).convert("RGB")
        require(image.size == (page.viewport_size["width"], page.viewport_size["height"]), "Unexpected canvas size")
        return image

    def snapshot(label):
        image = frame()
        if shots:
            shots.mkdir(parents=True, exist_ok=True)
            image.save(shots / f"{label}-{tier}.png")
        return image

    def key(name):
        page.keyboard.press(name, delay=155)
        page.wait_for_timeout(380)

    def button(x):
        scale = page.viewport_size["width"] / 1600
        page.mouse.click(round(x * scale), round(page.viewport_size["height"] - 73 * scale), delay=175)
        page.wait_for_timeout(420)

    def stroke(points):
        page.mouse.move(*points[0])
        page.mouse.down()
        page.wait_for_timeout(170)
        for point in points[1:]:
            page.mouse.move(*point)
            page.wait_for_timeout(105)
        page.mouse.up()
        page.wait_for_timeout(420)

    # Screen-space tests use the actual rendered ground and the in-game controls.
    end = time.monotonic() + 25
    while min(ImageStat.Stat(frame().crop(GROUND)).stddev) < 8 and time.monotonic() < end:
        page.wait_for_timeout(250)
    page.wait_for_timeout(550)
    first = snapshot(scene)
    require(min(ImageStat.Stat(first.crop(GROUND)).stddev) > 8, "Missing meadow")
    if scene == "meadow":
        button(436)  # Pause recovery before measuring a stroke.
        require(change(first, frame(), PANEL) > 1, "Pointer failed to activate the toolbar")
        arc = [(230, 538), (440, 690), (665, 645), (875, 742), (1070, 785),
               (1220, 734), (1420, 748), (1575, 634), (1690, 538)]
        stroke(arc)
        worn = snapshot("drawn")
        require(change(first, worn, BOTTOM) > 4, "No dirt from mouse drawing")
        require(change(first, worn, TOP) < 2, "Drag affected the opposite fork")
        key("Space")
        preview = snapshot("drawn-route")
        require(line_pixels(preview, BOTTOM) > 550, "Drawn path was disconnected")
        key("Space")
        key("s")
        button(1389)  # Undo returns to the blank starting state.
        require(change(first, snapshot("undo"), GROUND) < 2, "Undo left a track")
        key("l")
        require(change(worn, frame(), GROUND) < 2, "Session restore did not reproduce a stroke")
        button(1507)
        require(change(first, frame(), GROUND) < 2, "Clear left a trail")
        button(283)  # Next brush is wide.
        stroke([(250, 275), (760, 275)])
        stroke([(1150, 275), (1680, 275)])
        halves = snapshot("separate")
        require(change(first, halves, (325, 245, 655, 310)) > 8, "Fast drag missed")
        require(change(first, halves, (875, 218, 1035, 310)) < 2, "Separate drags joined")
        key("r")
        page.wait_for_timeout(10500)
        healed = snapshot("healed")
        require(change(halves, healed, TOP) > 3 and change(first, healed, TOP) < change(first, halves, TOP) * .67,
                "Drawn dirt did not recover on the automatic clock")

        # A vertical FOV can move both endpoint labels outside a 4:3 window.
        # Resize in place, then use the new projected positions and real toolbar.
        key("c")
        page.set_viewport_size({"width": 1024, "height": 768})
        page.wait_for_timeout(1200)
        narrow = snapshot("narrow")
        for x in (122, 902):
            require(line_pixels(narrow, (x - 14, 369, x + 14, 399)) >= 5, "Missing 4:3 endpoint")
        scale = 1024 / 1920
        stroke([(round(x * scale), round(384 + (y - 540) * scale)) for x, y in arc])
        button(1018)
        area = (224, 413, 800, 555)
        require(line_pixels(snapshot("narrow-route"), area) > 200, "Route after resize")
        button(1510)
        require(change(narrow, frame(), area) < 2, "Clear after resize")
    elif scene == "fork":
        key("Space")
        north = snapshot("north")
        require(line_pixels(north, TOP) > 650, "Upper fork not selected")
        key("c")
        key("2")
        require(line_pixels(snapshot("south"), BOTTOM) > 600, "Lower fork not selected")
        for _ in range(4):
            key("g")
        require(line_pixels(frame(), BOTTOM) < 120, "Route survived below the threshold")
        key("1")
        require(line_pixels(frame(), TOP) > 650, "Upper route did not return")
        key("h")
        require(change(frame(), first, PANEL) > 10, "Toolbar did not hide")
    else:
        page.wait_for_timeout(13300)
        late = snapshot("grown")
        require(change(first, late, TOP) > 3 and change(first, late, BOTTOM) < 2,
                "Recovery did not change the worn fork")
    require(not failures, "Browser or WebGPU error")
    print(f"PASS {tier} {scene} with interactive controls", flush=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    source = parser.add_mutually_exclusive_group(required=True)
    source.add_argument("--stage", type=Path)
    source.add_argument("--url")
    parser.add_argument("--engine", type=Path)
    parser.add_argument("--host-only", action="store_true", help="Run UE Web Doctor and verify container hashes")
    parser.add_argument("--browser", choices=("chrome", "msedge"), default="chrome")
    parser.add_argument("--tier", nargs="+", choices=("forward", "deferred"), default=["forward", "deferred"])
    parser.add_argument("--scene", nargs="+", choices=VIEWS, default=list(VIEWS))
    parser.add_argument("--shots", type=Path)
    args = parser.parse_args()
    with address(args) as base:
        if args.host_only:
            require(args.engine and args.url, "Supply --engine and --url")
            check_host(args.engine, base)
            return 0
        from playwright.sync_api import sync_playwright
        failed = 0
        with sync_playwright() as api:
            browser = api.chromium.launch(channel=args.browser)
            for tier in args.tier:
                context = browser.new_context(viewport={"width": 1920, "height": 1080})
                for scene in args.scene:
                    page = context.new_page()
                    try:
                        exercise(page, base, scene, tier, args.shots)
                    except Exception as error:
                        failed += 1
                        reason = str(error) if isinstance(error, Failed) else type(error).__name__
                        print(f"FAIL {tier} {scene} / {reason}", flush=True)
                    finally:
                        page.close()
                context.close()
            browser.close()
        return int(bool(failed))


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as error:
        sys.exit(str(error) if isinstance(error, Failed) else type(error).__name__)
