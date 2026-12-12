#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
# Swan 3D and Wayfire port contributions, 2026-12-12
"""Create a private native Wayfire profile without rewriting the shared file."""
import os
import re
import sys
from pathlib import Path

def configure(text, native, user, swan=False):
    sections = {"": []}
    section = ""
    blocked = {"super-compiz", "super-flame", "nano-verlet"}
    for line in text.splitlines():
        match = re.fullmatch(r"\s*\[([^]]+)\]\s*(?:#.*)?", line)
        if match:
            section = match[1].strip()
            if section not in blocked:
                sections.setdefault(section, [])
        elif section not in blocked:
            # Avoid carrying launcher commands for a different compositor into
            # the new session, including any user-defined autostarts.
            if section in {"command","autostart"} and re.search(
                    r"(?i)(?:/opt/wayfire|wayfire-compiz|super[-_]compiz|mini_compiz)", line):
                continue
            sections[section].append(line)
    def set_key(name, key, value):
        lines = sections.setdefault(name, [])
        lines[:] = [line for line in lines if not re.match(
            r"^\s*" + re.escape(key) + r"\s*=", line)]
        while lines and not lines[-1].strip():
            lines.pop()
        lines.append(f"{key} = {value}")
    desired = "command move resize place animate decoration wm-actions switcher autostart"
    for line in sections.get("core", []):
        if re.match(r"^\s*plugins\s*=",line):
            desired = line.split("=",1)[1].split("#",1)[0]
    permitted = []
    for name in desired.split():
        if name in blocked or name == "airplane3d" or not re.fullmatch(r"[a-zA-Z0-9_-]+",name):
            continue
        filename = "lib" + name + ".so"
        if (native / filename).is_file() or (user / filename).is_file():
            if name not in permitted:
                permitted.append(name)
    if "animate" not in permitted:
        permitted.append("animate")
    permitted.insert(permitted.index("animate")+1, "airplane3d")
    set_key("core", "plugins", " ".join(permitted))
    for action in ("open", "close", "minimize"):
        set_key("animate", action + "_animation", "swan3d" if swan else "airplane3d")
    if not text.strip():
        set_key("command", "binding_terminal", "<super> KEY_ENTER")
        set_key("command", "command_terminal", "/usr/bin/foot")
    if "airplane3d" not in sections:
        set_key("airplane3d","duration","1500ms linear")
        set_key("airplane3d","path_length","1.0")
        set_key("airplane3d","fly_to_taskbar","true")
    result = []
    for name,lines in sections.items():
        if name: result.append(f"[{name}]")
        result.extend(lines)
        if result and result[-1].strip(): result.append("")
    return "\n".join(result).rstrip()+"\n"

if __name__ == "__main__":
    src, dst, plugins, user_plugins = map(Path,sys.argv[1:])
    if dst.exists():
        sys.exit(0)
    data = configure(src.read_text() if src.is_file() else "",plugins,user_plugins, dst.name == "wayfire-swan3d.ini")
    dst.parent.mkdir(parents=True,exist_ok=True)
    with dst.open("x") as f:
        f.write(data)
    print("Created separate profile", dst)
