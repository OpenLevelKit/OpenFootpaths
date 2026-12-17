"""Verify the guide against UHT access annotations and export discovery metadata."""

import argparse
import json
from pathlib import Path
import re

root = Path(__file__).resolve().parents[1]
header = root / "Plugins/OpenFootpaths/Source/OpenFootpathsEditor/Private/OpenFootpathsToolset.h"
guide = root / "Docs/Automation.md"
dest = root / "Docs/mcp-tools.json"


def build():
    source = header.read_text(encoding="utf-8")
    definitions = re.findall(r'UFUNCTION\([^\n]*AICallable[^\n]*AIAccessMode="(Read|Write)"[^\n]*\n'
                             r'\s*static\s+[\w<>]+\s+(\w+)\(', source)
    tools = dict(re.findall(r"^\| (\w+) \| (.+?) \|$", guide.read_text(encoding="utf-8"), re.M))
    tools.pop("Tool", None)
    if not definitions or len(definitions) != source.count("AICallable") or len(tools) != len(definitions):
        raise ValueError("Review public tools and the automation guide")
    items = [dict(name=name, access=access, description=tools.pop(name)) for access, name in definitions]
    payload = dict(toolset_name="OpenFootpathsEditor.OpenFootpathsToolset",
                   discovery="Inspect live schemas in Unreal MCP before calling a tool.", tools=items)
    return json.dumps(payload, indent=2, ensure_ascii=False) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--write", action="store_true")
    expected = build()
    if parser.parse_args().write:
        dest.write_text(expected, encoding="utf-8", newline="\n")
    if dest.read_text(encoding="utf-8") != expected:
        raise SystemExit("Review Docs/Automation.md and regenerate with python Tools/tool_index.py --write")
    print("Tool names, access modes and guide match.")
