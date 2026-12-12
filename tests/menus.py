# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Andrew Pliatsikas <futurebytestore@gmail.com>
# Swan 3D and Wayfire port contributions, 2026-12-12
from pathlib import Path
from xml.etree import ElementTree as ET
import sys

path = Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/"metadata/animate.xml"
plugin = ET.parse(path).find("plugin[@name='animate']")
for action in ("open", "close", "minimize"):
    option = plugin.find(f"option[@name='{action}_animation']")
    choices = [(d.findtext("value"), d.findtext("_name")) for d in option.findall("desc")]
    assert len(set(key for key, name in choices)) == len(choices)
    assert ("airplane3d", "Airplane 3D") in choices
    assert ("swan3d", "Swan 3D") in choices
    assert option.findtext("default") in dict(choices)
    print(action, [name for key,name in choices])
